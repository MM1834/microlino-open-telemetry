(function () {
  window.MOTDataProviders.register('aws-backend', function (options) {
    const config = options.config || {};
    let stopped = false;
    let timer = null;
    let callbacksRef = null;
    let activeVehicleId = config.vehicleId || 'pioneer';
    let liveClient = null;
    let pollInFlight = false;

    const baseUrl = () => String(config.apiBaseUrl || '').replace(/\/$/, '');
    const onboardingBaseUrl = () => String(config.onboardingApiBaseUrl || '').replace(/\/$/, '');
    const notificationBaseUrl = () => String(config.notificationApiBaseUrl || '').replace(/\/$/, '');
    const abrpBridgeBaseUrl = () => String(config.abrpBridgeApiBaseUrl || '').replace(/\/$/, '');
    const interval = () => {
      const value = Number(config.pollingIntervalMs ?? 5000);
      return Number.isFinite(value) && value >= 1000 ? value : 5000;
    };

    async function headers() {
      const result = { Accept: 'application/json' };
      if (typeof config.getAccessToken === 'function') {
        const token = await config.getAccessToken();
        if (token) result.Authorization = `Bearer ${token}`;
      }
      return result;
    }

    const RETRYABLE_HTTP_STATUS = new Set([429, 500, 502, 503, 504]);

    async function fetchWithRetry(url, options = {}, retries = 2) {
      let response;
      for (let attempt = 0; attempt <= retries; attempt += 1) {
        response = await fetch(url, options);
        if (response.ok || !RETRYABLE_HTTP_STATUS.has(response.status) || attempt === retries) {
          return response;
        }
        await new Promise(resolve => window.setTimeout(resolve, 250 * (2 ** attempt)));
      }
      return response;
    }

    async function get(path) {
      const response = await fetchWithRetry(`${baseUrl()}${path}`, {
        headers: await headers(),
        cache: 'no-store'
      });
      if (!response.ok) {
        const error = new Error(`AWS API HTTP ${response.status}`);
        error.status = response.status;
        error.path = path;
        if (response.status === 401) config.onUnauthorized?.(error);
        throw error;
      }
      return response.json();
    }

    async function post(path, body) {
      if (!onboardingBaseUrl()) throw new Error('Onboarding API URL fehlt');
      const response = await fetch(`${onboardingBaseUrl()}${path}`, {
        method: 'POST',
        headers: { ...(await headers()), 'content-type': 'application/json' },
        cache: 'no-store',
        body: JSON.stringify(body)
      });
      if (!response.ok) {
        const conflictMessage = path.endsWith('/claims')
          ? 'Fahrzeug ist bereits zugewiesen oder nicht verfügbar'
          : 'Claim ungültig oder nicht mehr verfügbar';
        const error = new Error(response.status === 409
          ? conflictMessage
          : `Onboarding API HTTP ${response.status}`);
        error.status = response.status;
        if (response.status === 401) config.onUnauthorized?.(error);
        throw error;
      }
      return response.json();
    }

    async function firmwareRequest(path, method = 'GET', body = null) {
      if (!onboardingBaseUrl()) throw new Error('Onboarding API URL fehlt');
      const response = await fetch(`${onboardingBaseUrl()}${path}`, {
        method,
        headers: { ...(await headers()), ...(body ? { 'content-type': 'application/json' } : {}) },
        cache: 'no-store',
        body: body ? JSON.stringify(body) : null
      });
      if (!response.ok) {
        const error = new Error(`Firmware API HTTP ${response.status}`);
        error.status = response.status;
        if (response.status === 401) config.onUnauthorized?.(error);
        throw error;
      }
      return response.json();
    }

    async function notificationRequest(path, method = 'GET', body = null) {
      if (!notificationBaseUrl()) throw new Error('Notification API URL fehlt');
      const options = {
        method,
        headers: { ...(await headers()), ...(body ? { 'content-type': 'application/json' } : {}) },
        cache: 'no-store',
        body: body ? JSON.stringify(body) : null
      };
      const response = method === 'GET'
        ? await fetchWithRetry(`${notificationBaseUrl()}${path}`, options)
        : await fetch(`${notificationBaseUrl()}${path}`, options);
      if (!response.ok) {
        const error = new Error(`Notification API HTTP ${response.status}`);
        error.status = response.status;
        if (response.status === 401) config.onUnauthorized?.(error);
        throw error;
      }
      return response.json();
    }

    async function abrpBridgeRequest(path, method = 'GET', body = null) {
      if (!abrpBridgeBaseUrl()) throw new Error('ABRP Bridge API URL fehlt');
      const options = {
        method,
        headers: { ...(await headers()), ...(body ? { 'content-type': 'application/json' } : {}) },
        cache: 'no-store',
        body: body ? JSON.stringify(body) : null
      };
      const response = method === 'GET'
        ? await fetchWithRetry(`${abrpBridgeBaseUrl()}${path}`, options)
        : await fetch(`${abrpBridgeBaseUrl()}${path}`, options);
      if (!response.ok) {
        const error = new Error(`ABRP Bridge API HTTP ${response.status}`);
        error.status = response.status;
        if (response.status === 401) config.onUnauthorized?.(error);
        throw error;
      }
      return response.json();
    }

    function emit(snapshot, callbacks) {
      const vehicleId = snapshot.vehicleId || activeVehicleId;
      const prefix = String(config.topicPrefix || 'mot').replace(/\/$/, '');
      Object.entries(snapshot.values || {}).forEach(([key, value]) => {
        const payload = typeof value === 'string' ? value : JSON.stringify(value);
        callbacks.onMessage(
          `${prefix}/${vehicleId}/${key}`,
          payload,
          snapshot.metadata?.[key] || null
        );
      });
      callbacks.onSnapshot?.(snapshot);
    }

    async function poll(callbacks) {
      if (stopped || pollInFlight || document.hidden || !activeVehicleId) return;
      pollInFlight = true;
      const requestedVehicleId = activeVehicleId;
      try {
        const snapshot = await get(`/api/vehicles/${encodeURIComponent(requestedVehicleId)}/snapshot`);
        if (stopped || requestedVehicleId !== activeVehicleId) return;
        callbacks.onConnection(true, 'Verbunden mit AWS Vehicle API');
        emit(snapshot, callbacks);
      } catch (error) {
        if (requestedVehicleId === activeVehicleId) {
          callbacks.onConnection(false, error.message || 'AWS API Fehler');
          callbacks.onError(error);
        }
      } finally {
        pollInFlight = false;
      }
    }

    function startLive(callbacks) {
      if (!activeVehicleId || liveClient) return;
      if (!window.MOTLive?.createWebSocketClient) {
        callbacks.onLiveConnection?.({ state: 'disabled', detail: 'WebSocket Client fehlt' });
        return;
      }
      liveClient = window.MOTLive.createWebSocketClient({
        config,
        getAccessToken: config.getAccessToken,
        onState: status => callbacks.onLiveConnection?.(status),
        onMessage: message => {
          if (message?.type === 'telemetry') {
            const vehicleId = String(message.vehicleId || '');
            const topicSuffix = String(message.topicSuffix || '');
            if (!vehicleId || !topicSuffix || vehicleId !== activeVehicleId) return;
            const prefix = String(config.topicPrefix || 'mot').replace(/\/$/, '');
            const payload = typeof message.value === 'string'
              ? message.value
              : JSON.stringify(message.value);
            callbacks.onMessage(
              `${prefix}/${vehicleId}/${topicSuffix}`,
              payload,
              { receivedAt: message.receivedAt }
            );
            return;
          }
          callbacks.onLiveMessage?.(message);
        },
        onError: error => callbacks.onError(error)
      });
      liveClient.start(activeVehicleId);
    }

    async function syncVehicles(callbacks) {
      const result = await get('/api/vehicles');
      const vehicles = Array.isArray(result) ? result : (result.vehicles || []);
      const previousVehicleId = activeVehicleId;
      const exists = vehicles.some(v => v.vehicleId === activeVehicleId);
      if (!exists) activeVehicleId = vehicles[0]?.vehicleId || null;
      callbacks.onVehicles?.(vehicles);

      if (!activeVehicleId) {
        liveClient?.stop();
        liveClient = null;
        callbacks.onLiveConnection?.({
          state: 'disabled',
          detail: 'Keine aktive Fahrzeugzuordnung'
        });
        callbacks.onOnboardingRequired?.(true);
      } else if (!liveClient) {
        callbacks.onOnboardingRequired?.(false);
        startLive(callbacks);
      } else if (activeVehicleId !== previousVehicleId) {
        callbacks.onOnboardingRequired?.(false);
        liveClient.subscribe(activeVehicleId);
      } else {
        callbacks.onOnboardingRequired?.(false);
      }
      return Boolean(activeVehicleId);
    }

    async function refresh(callbacks) {
      if (stopped || document.hidden) return;
      try {
        const hasVehicle = await syncVehicles(callbacks);
        if (hasVehicle) await poll(callbacks);
      } catch (error) {
        callbacks.onConnection(false, error.message || 'AWS API Fehler');
        callbacks.onError(error);
      }
    }

    function handleVisibilityChange() {
      if (!document.hidden && callbacksRef && !stopped) poll(callbacksRef);
    }

    return {
      name: 'aws-backend',

      async start(callbacks) {
        callbacksRef = callbacks;
        stopped = false;
        if (!baseUrl()) {
          callbacks.onConnection(false, 'AWS API URL fehlt');
          return;
        }

        try {
          await refresh(callbacks);
          timer = window.setInterval(() => refresh(callbacks), interval());
          document.addEventListener('visibilitychange', handleVisibilityChange);
        } catch (error) {
          callbacks.onConnection(false, error.message || 'AWS API Fehler');
          callbacks.onError(error);
        }
      },

      async selectVehicle(vehicleId) {
        activeVehicleId = vehicleId;
        liveClient?.subscribe(vehicleId);
        if (callbacksRef) await poll(callbacksRef);
      },

      async getHistory(hours = 24) {
        if (!activeVehicleId) return { points: [], count: 0, hours };
        const allowedHours = [24, 168, 720];
        const selectedHours = allowedHours.includes(Number(hours)) ? Number(hours) : 24;
        return get(
          `/api/vehicles/${encodeURIComponent(activeVehicleId)}/history?hours=${selectedHours}`
        );
      },

      async getRangeForecast() {
        if (!activeVehicleId) return { rangeForecast: null };
        return get(
          `/api/vehicles/${encodeURIComponent(activeVehicleId)}/range-forecast`
        );
      },

      async getCurrentJourney() {
        if (!activeVehicleId) return { active: false, points: [] };
        return get(
          `/api/vehicles/${encodeURIComponent(activeVehicleId)}/current-journey`
        );
      },

      async getEfficiencyComparison() {
        if (!activeVehicleId) return { available: false, reason: 'vehicle_not_found' };
        return notificationRequest(
          `/api/vehicles/${encodeURIComponent(activeVehicleId)}/efficiency-comparison`
        );
      },

      async getVehicles() {
        const result = await get('/api/vehicles');
        return Array.isArray(result) ? result : (result.vehicles || []);
      },

      async getSnapshot() {
        if (!activeVehicleId) return { vehicleId: null, values: {}, metadata: {} };
        return get(`/api/vehicles/${encodeURIComponent(activeVehicleId)}/snapshot`);
      },

      getSelectedVehicleId() { return activeVehicleId; },

      async claimVehicle(claim) {
        if (!callbacksRef) throw new Error('Dashboard ist noch nicht bereit');
        const result = await post('/api/onboarding/claim', { claim });
        await refresh(callbacksRef);
        return result;
      },

      async issueClaim(vehicleId) {
        return post('/api/onboarding/claims', { vehicleId });
      },

      async getFirmwareAccess(target = '') {
        const query = target ? `?target=${encodeURIComponent(target)}` : '';
        return firmwareRequest(`/api/firmware/access${query}`);
      },

      async authorizeFirmwareDownload(target = '') {
        return firmwareRequest('/api/firmware/download', 'POST', target ? { target } : {});
      },

      async reportFirmwareResult(operationId, result, target) {
        return firmwareRequest('/api/firmware/result', 'POST', { operationId, result, target });
      },

      async grantFirmware(username, target, expiresInHours = 240) {
        return firmwareRequest('/api/firmware/grants', 'POST', {
          username, expiresInHours, target
        });
      },

      async revokeFirmware(username, target) {
        return firmwareRequest('/api/firmware/grants/revoke', 'POST', { username, target });
      },

      async getPasswordRecoveryAccess() {
        return firmwareRequest('/api/password-recovery/access');
      },

      async authorizePasswordRecovery() {
        return firmwareRequest('/api/password-recovery/start', 'POST', {});
      },

      async reportPasswordRecoveryResult(operationId, result) {
        return firmwareRequest('/api/password-recovery/result', 'POST', { operationId, result });
      },

      async getUsbDiagnosticsAccess() {
        return firmwareRequest('/api/usb-diagnostics/access');
      },

      async authorizeUsbDiagnostics() {
        return firmwareRequest('/api/usb-diagnostics/start', 'POST', {});
      },

      async reportUsbDiagnosticsResult(operationId, result) {
        return firmwareRequest('/api/usb-diagnostics/result', 'POST', { operationId, result });
      },

      async getNotificationPreferences() {
        if (!activeVehicleId) throw new Error('Kein Fahrzeug ausgewählt');
        return notificationRequest(`/api/vehicles/${encodeURIComponent(activeVehicleId)}/notifications`);
      },

      async saveNotificationPreferences(preferences) {
        if (!activeVehicleId) throw new Error('Kein Fahrzeug ausgewählt');
        return notificationRequest(
          `/api/vehicles/${encodeURIComponent(activeVehicleId)}/notifications`,
          'PUT', preferences
        );
      },

      async getSmsNotificationStatus() {
        if (!activeVehicleId) throw new Error('Kein Fahrzeug ausgewählt');
        return notificationRequest(
          `/api/vehicles/${encodeURIComponent(activeVehicleId)}/notifications/sms`
        );
      },

      async requestSmsVerification(phoneE164) {
        if (!activeVehicleId) throw new Error('Kein Fahrzeug ausgewählt');
        return notificationRequest(
          `/api/vehicles/${encodeURIComponent(activeVehicleId)}/notifications/sms/request`,
          'POST', { phoneE164 }
        );
      },

      async confirmSmsVerification(verificationCode) {
        if (!activeVehicleId) throw new Error('Kein Fahrzeug ausgewählt');
        return notificationRequest(
          `/api/vehicles/${encodeURIComponent(activeVehicleId)}/notifications/sms/confirm`,
          'POST', { verificationCode }
        );
      },

      async getAbrpManualSoc() {
        if (!activeVehicleId) throw new Error('Kein Fahrzeug ausgewählt');
        return abrpBridgeRequest(
          `/api/vehicles/${encodeURIComponent(activeVehicleId)}/abrp-manual-soc`
        );
      },

      async saveAbrpManualSoc(soc) {
        if (!activeVehicleId) throw new Error('Kein Fahrzeug ausgewählt');
        return abrpBridgeRequest(
          `/api/vehicles/${encodeURIComponent(activeVehicleId)}/abrp-manual-soc`,
          'PUT', { soc }
        );
      },

      stop() {
        stopped = true;
        callbacksRef = null;
        liveClient?.stop();
        liveClient = null;
        document.removeEventListener('visibilitychange', handleVisibilityChange);
        if (timer) window.clearInterval(timer);
        timer = null;
      },

      describe() {
        return {
          type: 'aws-backend',
          apiBaseUrl: baseUrl(),
          onboardingApiBaseUrl: onboardingBaseUrl(),
          notificationApiBaseUrl: notificationBaseUrl(),
          abrpBridgeApiBaseUrl: abrpBridgeBaseUrl(),
          websocketUrl: String(config.websocketUrl || ''),
          vehicleId: activeVehicleId,
          pollingIntervalMs: interval(),
          live: liveClient?.describe?.() || null
        };
      }
    };
  }, { capabilities: { live: true, write: false, history: true, authentication: true, multiVehicle: true } });
})();
