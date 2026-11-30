(function () {
  const cfg = window.MOT_CONFIG || {};
  const otaCfg = cfg.remoteOta || {};
  const auth = window.MOTAuth?.create({ config: cfg.auth || {} });
  const $ = id => document.getElementById(id);
  const vehicleStorageKey = 'mot.remoteOta.vehicleId';
  const state = { vehicles: [], release: null, gateOpen: false, busy: false, loading: false };

  function showAccess(mode, message = '') {
    const authorized = mode === 'authorized';
    $('ota-content').hidden = !authorized;
    $('ota-denied').hidden = authorized;
    $('ota-login').hidden = mode !== 'signed-out';
    $('ota-logout').hidden = mode === 'signed-out';
    $('ota-auth-status').textContent = authorized ? 'Angemeldet' : (mode === 'signed-out' ? 'Nicht angemeldet' : 'Nicht verfügbar');
    if (message) $('ota-denied-message').textContent = message;
  }

  function thingFor(vehicleId) {
    return String(otaCfg.targets?.[vehicleId] || '');
  }

  async function request(path, options = {}) {
    const base = String(otaCfg.apiBaseUrl || '').replace(/\/$/, '');
    if (!base) throw new Error('Remote-OTA API URL fehlt');
    const token = await auth.getAccessToken();
    if (!token) throw new Error('Anmeldung erforderlich');
    const response = await fetch(`${base}${path}`, {
      ...options,
      cache: 'no-store',
      headers: { Accept: 'application/json', Authorization: `Bearer ${token}`, ...(options.body ? { 'content-type': 'application/json' } : {}) }
    });
    const payload = await response.json().catch(() => ({}));
    if (!response.ok) {
      if (response.status === 401) showAccess('signed-out', 'Die Sitzung ist abgelaufen. Bitte erneut anmelden.');
      const messages = {
        explicit_confirmation_required: 'Die ausdrückliche Bestätigung fehlt.',
        compatible_release_not_found: 'Die vorbereitete Freigabe ist abgelaufen oder nicht mehr kompatibel.',
        remote_ota_job_creation_disabled: 'Die administrative Freigabe für neue Update-Aufträge ist geschlossen.'
      };
      throw new Error(messages[payload.error] || payload.error || `Remote-OTA API HTTP ${response.status}`);
    }
    return payload;
  }

  const query = vehicleId => `vehicleId=${encodeURIComponent(vehicleId)}&thingName=${encodeURIComponent(thingFor(vehicleId))}`;
  const dateTime = value => value ? new Date(Number(value) * 1000).toLocaleString() : '--';
  const bytes = value => Number.isFinite(Number(value)) ? `${(Number(value) / 1048576).toFixed(2)} MB` : '--';
  const shortHash = value => value ? `${String(value).slice(0, 12)}…${String(value).slice(-8)}` : '--';
  const statusDetails = value => {
    if (!value) return '--';
    if (typeof value === 'string') return value;
    if (typeof value !== 'object') return String(value);
    return value.reason || value.failureReason || value.result
      || Object.entries(value).map(([key, item]) => `${key}: ${item}`).join(' · ') || '--';
  };
  const displayJobState = job => {
    if (job.operation !== 'display-update' || job.status !== 'IN_PROGRESS') return null;
    const reason = job.statusDetails?.reason;
    return reason === 'display_artifact_staged_verified'
      ? 'Schritt 1 abgeschlossen · Schritt 2 am Display starten'
      : 'Schritt 1 von 2 läuft · Firmware wird auf den MOT Adapter geladen';
  };

  function renderRelease(result) {
    state.release = Array.isArray(result.releases) ? result.releases[0] || null : null;
    state.gateOpen = result.jobCreationEnabled === true;
    $('ota-gate-state').dataset.state = state.gateOpen ? 'open' : 'closed';
    $('ota-gate-state').textContent = state.gateOpen ? 'Administrative Freigabe offen' : 'Administrative Freigabe geschlossen';
    $('ota-release-empty').hidden = Boolean(state.release);
    $('ota-release').hidden = !state.release;
    $('ota-confirm').checked = false;
    if (!state.release) return updateStartState();
    $('ota-target').textContent = state.release.target || state.release.operation || '--';
    $('ota-version').textContent = state.release.version || '--';
    $('ota-predecessor').textContent = state.release.predecessor || '--';
    $('ota-size').textContent = bytes(state.release.size);
    $('ota-sha').textContent = shortHash(state.release.sha256);
    $('ota-sha').title = state.release.sha256 || '';
    $('ota-expires').textContent = dateTime(state.release.expiresAt);
    const displayUpdate = state.release.operation === 'display-update';
    $('ota-warning-title').textContent = displayUpdate
      ? 'Schritt 1 von 2: Firmware nur auf den MOT Adapter laden.'
      : 'Während des Updates nicht ausschalten.';
    $('ota-warning-detail').textContent = displayUpdate
      ? 'Das MOT Display wird dadurch noch nicht aktualisiert. Nach dem erfolgreichen Download Schritt 2 direkt am Display starten: Touch oder Taste 10 Sekunden halten. Adapter und Display bis zum Abschluss nicht ausschalten.'
      : 'Der Adapter lädt und installiert das Update selbstständig und startet anschließend neu.';
    $('ota-confirm-text').textContent = displayUpdate
      ? 'Ich möchte jetzt nur Schritt 1 ausführen und die Display-Firmware auf dem MOT Adapter bereitstellen.'
      : 'Ich habe Ziel und Version geprüft und möchte dieses Adapter-Update jetzt starten.';
    $('ota-start').textContent = displayUpdate
      ? 'Schritt 1: Download auf MOT Adapter starten'
      : 'Adapter-Update starten';
    updateStartState();
  }

  function renderJobs(result) {
    const jobs = Array.isArray(result.jobs) ? result.jobs : [];
    $('ota-jobs').replaceChildren();
    jobs.forEach(job => {
      const row = document.createElement('tr');
      const status = document.createElement('span');
      const displayState = displayJobState(job);
      status.className = 'remote-ota-state'; status.dataset.state = job.status || ''; status.textContent = displayState || job.status || '--';
      const result = displayState || statusDetails(job.statusDetails);
      const values = [dateTime(job.createdAt), `${job.target || job.operation || '--'}\n${job.version || '--'}`, status, result];
      values.forEach(value => { const cell = document.createElement('td'); if (value instanceof Node) cell.appendChild(value); else { cell.textContent = value; cell.style.whiteSpace = 'pre-line'; } row.appendChild(cell); });
      $('ota-jobs').appendChild(row);
    });
    $('ota-jobs-empty').hidden = jobs.length > 0;
  }

  function updateStartState() {
    $('ota-start').disabled = state.busy || !state.release || !state.gateOpen || !$('ota-confirm').checked;
  }

  async function load({ silent = false } = {}) {
    if (state.loading) return;
    state.loading = true;
    const vehicleId = $('ota-vehicle').value;
    try {
      if (!vehicleId || !thingFor(vehicleId)) throw new Error('Für dieses Fahrzeug ist kein Remote-OTA Ziel konfiguriert.');
      if (!silent) $('ota-action-status').textContent = 'Freigabe und Verlauf werden geladen…';
      const [releases, jobs] = await Promise.all([
        request(`/api/remote-ota/releases?${query(vehicleId)}`),
        request(`/api/remote-ota/jobs?${query(vehicleId)}`)
      ]);
      if ($('ota-vehicle').value !== vehicleId) return;
      renderRelease(releases); renderJobs(jobs);
      if (!silent) $('ota-action-status').textContent = 'Stand aktualisiert.';
    } finally {
      state.loading = false;
    }
  }

  async function startUpdate() {
    if ($('ota-start').disabled) return;
    state.busy = true; updateStartState();
    $('ota-action-status').textContent = 'Update-Auftrag wird angelegt…';
    try {
      const vehicleId = $('ota-vehicle').value;
      const displayUpdate = state.release.operation === 'display-update';
      const requestId = `portal-${Date.now()}-${crypto.getRandomValues(new Uint32Array(1))[0].toString(16)}`;
      const result = await request('/api/remote-ota/jobs', { method: 'POST', body: JSON.stringify({ vehicleId, thingName: thingFor(vehicleId), releaseId: state.release.releaseId, requestId, confirmed: true }) });
      $('ota-action-status').textContent = `Update-Auftrag ${result.jobId || ''} wurde angenommen.`;
      $('ota-confirm').checked = false;
      await load();
      if (displayUpdate) {
        $('ota-action-status').textContent = `Schritt 1 wurde gestartet (${result.jobId || 'Auftrag angenommen'}). Nach abgeschlossenem Download Schritt 2 lokal am MOT Display starten: Touch oder Taste 10 Sekunden halten.`;
      }
    } catch (error) { $('ota-action-status').textContent = error.message; }
    finally { state.busy = false; updateStartState(); }
  }

  async function bootstrap() {
    if (!otaCfg.enabled) return showAccess('unavailable', 'Remote-OTA ist in dieser Portalumgebung nicht aktiviert.');
    if (!auth?.isConfigured()) return showAccess('signed-out', 'Cognito ist nicht vollständig konfiguriert.');
    await auth.restoreSession();
    if (!auth.isAuthenticated()) return showAccess('signed-out', 'Bitte zuerst anmelden.');
    const provider = window.MOTDataProviders.create('aws-backend', { config: { ...(cfg.awsBackend || {}), vehicleId: cfg.mqtt?.vehicleId || 'pioneer', getAccessToken: auth.getAccessToken } });
    state.vehicles = (await provider.getVehicles()).filter(vehicle => thingFor(vehicle.vehicleId));
    if (!state.vehicles.length) return showAccess('unavailable', 'Für dieses Konto ist kein Remote-OTA-fähiges Fahrzeug freigegeben.');
    state.vehicles.forEach(vehicle => { const option = document.createElement('option'); option.value = vehicle.vehicleId; option.textContent = vehicle.vehicleId; $('ota-vehicle').appendChild(option); });
    const savedVehicleId = localStorage.getItem(vehicleStorageKey);
    const preferredVehicleId = state.vehicles.some(vehicle => vehicle.vehicleId === savedVehicleId)
      ? savedVehicleId
      : (state.vehicles.some(vehicle => vehicle.vehicleId === cfg.mqtt?.vehicleId) ? cfg.mqtt.vehicleId : state.vehicles[0].vehicleId);
    $('ota-vehicle').value = preferredVehicleId;
    showAccess('authorized'); await load();
    window.setInterval(() => {
      if (!document.hidden) load({ silent: true }).catch(error => { $('ota-action-status').textContent = error.message; });
    }, 10000);
  }

  $('ota-login').addEventListener('click', () => auth.login({ remember: false }));
  $('ota-logout').addEventListener('click', () => auth.logout());
  $('ota-refresh').addEventListener('click', () => load().catch(error => { $('ota-action-status').textContent = error.message; }));
  $('ota-vehicle').addEventListener('change', () => {
    localStorage.setItem(vehicleStorageKey, $('ota-vehicle').value);
    load().catch(error => { $('ota-action-status').textContent = error.message; });
  });
  $('ota-confirm').addEventListener('change', updateStartState);
  $('ota-start').addEventListener('click', startUpdate);
  bootstrap().catch(error => showAccess('unavailable', error.message || 'Software-Updates konnten nicht geladen werden.'));
})();
