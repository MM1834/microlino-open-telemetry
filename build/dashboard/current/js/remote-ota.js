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

  const translate = text => window.MOT_I18N?.translate(text) || text;
  const activeLocale = () => window.MOT_I18N?.locale || 'de-CH';

  function renderFirmwareAccess(message = '') {
    const panel = $('firmware-flasher');
    const access = state.firmwareAccess;
    const authorized = access?.authorized === true && access.release;
    if (!panel) return;
    panel.hidden = !authorized;
    if (!authorized) return;

    const release = access.release;
    const targetSelect = $('firmware-target-select');
    targetSelect.disabled = state.firmwareBusy;
    $('firmware-target-choice').querySelector('span').textContent = translate('Firmware auswählen');
    const displayLong = ['lilygo-t-display-s3-long', 'lilygo-t-display-s3-long-pilot-factory']
      .includes(release.target);
    const displayInstall = release.installMode === 'factory-install'
      && (displayLong || ['waveshare-esp32-c6-lcd-128-b', 'waveshare-esp32-s3-touch-lcd-185c-v2']
        .includes(release.target));
    const longUpdate = release.target === 'lilygo-t-display-s3-long-update';
    const displayUpdate = release.installMode === 'application-update'
      && (release.target === 'waveshare-esp32-c6-lcd-128-b-update' || longUpdate);
    const displayTouch185 = release.installMode === 'factory-install'
      && release.target === 'waveshare-esp32-s3-touch-lcd-185c-v2';
    $('firmware-title').textContent = translate(displayInstall ? 'MOT Display einrichten'
      : displayUpdate ? 'MOT Display aktualisieren' : 'Adapter-Firmware');
    $('firmware-subtitle').textContent = translate(displayLong
      ? 'Freigegebene Erstinstallation · MOT Display Long'
      : displayInstall
      ? 'Freigegebene Erstinstallation · Waveshare-Demo wird ersetzt'
      : displayUpdate ? 'Freigegebenes Display-Update · Kopplung bleibt erhalten'
      : 'Freigegebenes Update · Konfiguration bleibt erhalten');
    $('firmware-step-connect').textContent = translate(displayInstall
      ? 'MOT Display ausschließlich über ein USB-C-Datenkabel mit dem Computer verbinden.'
      : displayUpdate ? 'MOT Display über ein USB-C-Datenkabel mit dem Computer verbinden.'
      : 'Adapter vom Fahrzeug trennen und nur über ein USB-C-Datenkabel mit dem Computer verbinden.');
    $('firmware-step-select').textContent = translate(displayLong
      ? 'Nur das LILYGO T-Display-S3 Long anschliessen und als USB-Gerät auswählen.'
      : displayInstall
      ? 'USB-Gerät auswählen. Bis zur abschließenden Bestätigung bleibt die Waveshare-Demo unverändert.'
      : displayUpdate ? 'USB-Gerät auswählen. Das Display bleibt bis zur Bestätigung unverändert.'
      : 'USB-Gerät auswählen. Der Adapter bleibt dabei normal im Netzwerk.');
    $('firmware-step-install').textContent = translate(displayInstall
      ? 'Modell bestätigen und MOT Display installieren. Erst dann werden Bootloader, Partitionstabelle und Anwendung geschrieben.'
      : longUpdate ? 'Update bestätigen. Vor dem Schreiben werden MOT-Version 1.0.6, Partitionstabelle und aktiver App-Slot geprüft.'
      : displayUpdate ? 'Update bestätigen. Vor dem Schreiben werden MOT-Layoutkennung und Partitionstabelle geprüft.'
      : 'Danach bestätigen und Firmware aktualisieren. Erst dann wird der Adapter für Prüfung und Schreiben vorübergehend offline genommen.');
    $('firmware-write-scope').textContent = translate(displayInstall
      ? 'Vollständige Erstinstallation ab 0x0 · Hersteller-Demo wird ersetzt'
      : longUpdate ? 'Nur aktiver Display-App-Slot · Kopplung und Einstellungen bleiben erhalten'
      : displayUpdate ? 'Nur Display-Anwendung ab 0x10000 · Kopplung bleibt erhalten'
      : 'Applikation ab 0x10000 · kein Factory Reset');
    $('firmware-confirm-text').textContent = translate(displayLong
      ? 'Ich habe die Gerätekennzeichnung geprüft. Angeschlossen ist ein LILYGO T-Display-S3 Long (3,4 Zoll, 16 MB). Die Hersteller-Firmware darf durch MOT Display ersetzt werden.'
      : displayTouch185
      ? 'Ich bestätige das Modell Waveshare ESP32-S3-Touch-LCD-1.85C V2 (360x360, 16 MB). Die Hersteller-Firmware darf vollständig durch MOT Display ersetzt werden.'
      : displayInstall
      ? 'Ich bestätige das Modell Waveshare ESP32-C6-LCD-1.28-B (SKU 35451). Die Hersteller-Demo darf vollständig durch MOT Display ersetzt werden.'
      : longUpdate ? 'Ich bestätige das Modell LILYGO T-Display-S3 Long (3,4 Zoll, 16 MB) und lasse die vorhandene MOT-Firmware vor dem Update prüfen.'
      : displayUpdate ? 'Ich bestätige das Modell Waveshare ESP32-C6-LCD-1.28-B (SKU 35451) und lasse das vorhandene MOT-Layout vor dem Update prüfen.'
      : 'Der Adapter ist vom Fahrzeug getrennt und bleibt während des Updates per USB verbunden.');
    $('firmware-flash').textContent = translate(displayInstall
      ? 'MOT Display installieren'
      : displayUpdate ? 'MOT Display aktualisieren'
      : 'Firmware aktualisieren – Konfiguration behalten');
    $('firmware-release-version').textContent = release.version || '--';
    const flashMb = Number(release.flashSizeBytes) / (1024 * 1024);
    $('firmware-release-target').textContent = `${release.target} · ${release.chipFamily} · ${flashMb} MB`;
    $('firmware-release-sha').textContent = release.sha256 || '--';
    $('firmware-access-expiry').textContent = new Date(access.expiresAt * 1000).toLocaleString(activeLocale());
    const supported = Boolean(window.isSecureContext && navigator.serial && window.crypto?.subtle);
    $('firmware-browser-warning').hidden = supported;
    $('firmware-connect').disabled = state.firmwareBusy || !supported || !state.firmwareFlasher;
    $('firmware-confirm').disabled = state.firmwareBusy || !supported || !state.firmwareFlasher?.getDeviceInfo();
    $('firmware-flash').disabled = state.firmwareBusy || !supported
      || !$('firmware-confirm').checked || !state.firmwareFlasher?.getDeviceInfo();
    if (message) $('firmware-status').textContent = message;
  }

  function setFirmwareStatus(message, level = 'info') {
    const status = $('firmware-status');
    if (!status) return;
    status.textContent = translate(message);
    status.dataset.level = level;
  }

  async function loadFirmwareAccess() {
    const accessStatus = $('webflash-access-status');
    accessStatus.hidden = false;
    accessStatus.textContent = 'WebFlash · Freigaben werden geprüft…';
    try {
      const targets = [
        'lilygo-t-display-s3-long-pilot-factory', 'lilygo-t-display-s3-long-update',
        'lilygo-t-display-s3-long', 'waveshare-esp32-s3-touch-lcd-185c-v2',
        'waveshare-esp32-c6-lcd-128-b-update', 'waveshare-esp32-c6-lcd-128-b',
        'nanoesp32c6-n16', 'xiao-esp32c6'
      ];
      const results = await Promise.allSettled(targets.map(target => state.dataProvider.getFirmwareAccess(target)));
      const offers = results.filter(result => result.status === 'fulfilled').map(result => result.value);
      const incomplete = results.some(result => result.status === 'rejected');
      state.firmwareOffers = offers.filter(offer => offer?.authorized && offer.release);
      state.firmwareAccess = state.firmwareOffers[0] ?? null;
      $('firmware-target-select').replaceChildren(...state.firmwareOffers.map(({ release }) =>
        new Option(`${release.boardModel || release.target} · ${release.version}`, release.target)
      ));
      $('firmware-target-choice').hidden = state.firmwareOffers.length < 2;
      if (!state.firmwareAccess?.authorized) {
        accessStatus.textContent = incomplete
          ? 'WebFlash · Freigaben konnten nicht vollständig geprüft werden. Bitte lade die Seite erneut.'
          : 'WebFlash · Für dieses Konto liegt keine gültige USB-Freigabe vor.';
        renderFirmwareAccess();
        return;
      }
      renderFirmwareAccess();
      accessStatus.hidden = !incomplete;
      if (incomplete) accessStatus.textContent = 'WebFlash · Einzelne Freigaben konnten nicht geprüft werden.';
      if ($('firmware-browser-warning').hidden === false) return;
      const module = await import('./firmware/web-flasher.js?v=20261209-long-pilot-factory');
      state.firmwareFlasher = module.createWebFlasher({
        onStatus: setFirmwareStatus,
        onProgress: percent => {
          const progress = $('firmware-progress');
          progress.hidden = false;
          progress.value = percent;
        },
        onLog: line => {
          const output = $('firmware-log');
          output.textContent += `${line}\n`;
          output.scrollTop = output.scrollHeight;
        }
      });
      renderFirmwareAccess();
      accessStatus.hidden = !incomplete;
      if (incomplete) accessStatus.textContent = 'WebFlash · Einzelne Freigaben konnten nicht geprüft werden.';
    } catch (error) {
      console.error('Firmware access failed:', error);
      renderFirmwareAccess();
      accessStatus.hidden = false;
      accessStatus.textContent = 'WebFlash konnte nicht geladen werden. Bitte lade die Seite erneut.';
    }
  }


  async function connectFirmwareAdapter() {
    if (state.firmwareBusy || !state.firmwareFlasher) return;
    state.firmwareBusy = true;
    $('firmware-confirm').checked = false;
    $('firmware-log').textContent = '';
    $('firmware-progress').hidden = true;
    renderFirmwareAccess();
    try {
      const device = await state.firmwareFlasher.connect(state.firmwareAccess.release);
      $('firmware-device').textContent = `${translate('USB ausgewählt')} · ${device.target}`;
    } catch (error) {
      console.error('Firmware USB selection failed:', error);
      $('firmware-device').textContent = translate('USB-Auswahl fehlgeschlagen');
    } finally {
      state.firmwareBusy = false;
      renderFirmwareAccess();
    }
  }

  async function flashFirmware() {
    if (state.firmwareBusy || !state.firmwareFlasher || !$('firmware-confirm').checked) return;
    state.firmwareBusy = true;
    renderFirmwareAccess();
    try {
      await state.firmwareFlasher.flash({
        modelConfirmed: $('firmware-confirm').checked,
        authorizeDownload: () => state.dataProvider.authorizeFirmwareDownload(
          state.firmwareAccess.release.target
        ),
        reportResult: (operationId, result, target) => state.dataProvider.reportFirmwareResult(operationId, result, target)
      });
      const displayInstall = state.firmwareAccess?.release?.installMode === 'factory-install';
      const displayUpdate = ['waveshare-esp32-c6-lcd-128-b-update', 'lilygo-t-display-s3-long-update']
        .includes(state.firmwareAccess?.release?.target);
      $('firmware-device').textContent = translate(displayInstall
        ? 'Installation abgeschlossen · Display neu gestartet'
        : displayUpdate ? 'Update abgeschlossen · Display neu gestartet'
        : 'Update abgeschlossen · Adapter neu gestartet');
      $('firmware-confirm').checked = false;
    } catch (error) {
      console.error('Firmware update failed:', error);
    } finally {
      state.firmwareBusy = false;
      renderFirmwareAccess();
    }
  }

  function updateFirmwareConfirmation() {
    renderFirmwareAccess();
  }

  async function selectFirmwareTarget() {
    if (state.firmwareBusy) return;
    const target = $('firmware-target-select').value;
    const offer = state.firmwareOffers.find(({ release }) => release.target === target);
    if (!offer) return;
    state.firmwareBusy = true;
    $('firmware-confirm').checked = false;
    renderFirmwareAccess();
    try {
      if (state.firmwareFlasher) await state.firmwareFlasher.disconnect();
      state.firmwareAccess = offer;
      $('firmware-device').textContent = '–';
      $('firmware-status').textContent = '';
      $('firmware-log').textContent = '';
      $('firmware-progress').hidden = true;
    } catch (error) {
      $('firmware-target-select').value = state.firmwareAccess.release.target;
      setFirmwareStatus(error.message || 'USB-Verbindung konnte nicht getrennt werden.', 'error');
    } finally {
      state.firmwareBusy = false;
      renderFirmwareAccess();
    }
  }


  $('firmware-connect')?.addEventListener('click', connectFirmwareAdapter);
  $('firmware-confirm')?.addEventListener('change', updateFirmwareConfirmation);
  $('firmware-target-select')?.addEventListener('change', selectFirmwareTarget);
  $('firmware-flash')?.addEventListener('click', flashFirmware);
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
    const accessStatus = $('webflash-access-status');
    accessStatus.textContent = 'WebFlash · Melde dich an, um deine USB-Freigaben zu prüfen.';
    if (!auth?.isConfigured()) return showAccess('signed-out', 'Cognito ist nicht vollständig konfiguriert.');
    await auth.restoreSession();
    if (!auth.isAuthenticated()) return showAccess('signed-out', 'Bitte zuerst anmelden.');
    const provider = window.MOTDataProviders.create('aws-backend', { config: { ...(cfg.awsBackend || {}), vehicleId: cfg.mqtt?.vehicleId || 'pioneer', getAccessToken: auth.getAccessToken } });
    state.dataProvider = provider;
    void loadFirmwareAccess();
    if (!otaCfg.enabled) return showAccess('unavailable', 'Remote-OTA ist in dieser Portalumgebung nicht aktiviert.');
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
