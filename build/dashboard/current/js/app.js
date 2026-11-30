(function () {
  const cfg = window.MOT_CONFIG || {};
  const mqttCfg = cfg.mqtt || {};
  const vehicleCfg = cfg.vehicle || {};
  const dashboardCfg = cfg.dashboard || {};
  const dataSourceCfg = cfg.dataSource || { type: 'legacy-mqtt' };
  const auth = dataSourceCfg.type === 'aws-backend' && window.MOTAuth
    ? window.MOTAuth.create({ config: cfg.auth || {} })
    : null;
  const $ = (id) => document.getElementById(id);
  const activeLocale = () => window.MOT_I18N?.locale || dashboardCfg.locale || 'de-CH';
  const translate = text => window.MOT_I18N?.translate?.(text) || text;
  const state = {
    lastMessage: 0,
    values: {},
    metadata: {},
    mqttConnected: false,
    mqttDetail: '',
    networkMode: '--',
    deviceIp: '--',
    adapterLastSeenMs: 0,
    vehicleLastSeenMs: 0,
    vehicleLastSeenSource: '',
    availableVehicles: [],
    selectedVehicleId: mqttCfg.vehicleId || 'pioneer',
    portal: null,
    layout: null,
    authBusy: false,
    onboardingBusy: false,
    onboardingRequired: false,
    onboardingExpanded: false,
    firmwareAccess: null,
    firmwareFlasher: null,
    firmwareBusy: false,
    passwordRecoveryAccess: null,
    passwordRecovery: null,
    passwordRecoveryBusy: false,
    usbDiagnosticsAccess: null,
    usbDiagnostics: null,
    usbDiagnosticsBusy: false,
    notificationBusy: false,
    notificationVehicleId: null,
    notificationReadOnly: false,
    smsNotificationStatus: null,
    abrpManualSocVehicleId: null,
    abrpManualSocCheckedAt: 0,
    rangeForecast: null,
    rangeForecastVehicleId: null,
    rangeForecastLoadingVehicleId: null,
    rangeForecastRequest: 0,
    efficiencyComparison: null,
    efficiencyComparisonVehicleId: null,
    efficiencyComparisonRequest: 0,
    lastCharge: null,
    lastChargeVehicleId: null,
    lastChargeRequest: 0,
    driveSinceCharge: null,
    driveSinceTripReset: null,
    rangeKmAt100: Number(vehicleCfg.defaultRangeKmAt100 || 140),
    rangeReserveSoc: 0,
    unitSystem: 'metric'
  };

  const units = () => window.MOTUnits;
  const formatDistance = (value, digits = 0) => units()?.distance(value, state.unitSystem, activeLocale(), digits) || `${fmtNum(value, digits)} km`;
  const formatEfficiency = value => units()?.efficiency(value, state.unitSystem, activeLocale(), 2) || `${fmtNum(value, 2)} kWh/100 km`;


  function renderAuthState(message = '') {
    const container = $('auth-controls');
    const loginButton = $('auth-login');
    const logoutButton = $('auth-logout');
    const rememberWrap = $('auth-remember-wrap');
    const status = $('auth-status');
    if (!container || !auth) return;

    container.hidden = false;
    const authenticated = auth.isAuthenticated();
    loginButton.hidden = authenticated;
    logoutButton.hidden = !authenticated;
    if (rememberWrap) rememberWrap.hidden = authenticated;
    loginButton.disabled = state.authBusy || !auth.isConfigured();
    logoutButton.disabled = state.authBusy;

    if (message) status.textContent = message;
    else if (!auth.isConfigured()) status.textContent = 'Cognito nicht konfiguriert';
    else status.textContent = authenticated ? 'Angemeldet' : 'Nicht angemeldet';
    document.querySelectorAll('[data-admin-nav]').forEach(link => {
      link.hidden = !(authenticated && auth.hasGroup?.('mot-beta-admins'));
    });
    document.querySelectorAll('[data-settings-nav]').forEach(link => {
      link.hidden = !authenticated;
    });
    document.querySelectorAll('[data-remote-ota-nav]').forEach(link => {
      link.hidden = !(authenticated && cfg.remoteOta?.enabled === true);
    });
    renderOnboarding(state.onboardingRequired, '');
  }

  function renderOnboarding(required, message = '') {
    const panel = $('onboarding-required');
    const form = $('onboarding-form');
    const input = $('onboarding-claim');
    const status = $('onboarding-status');
    const addButton = $('vehicle-add');
    const title = $('onboarding-title');
    const description = $('onboarding-description');
    if (!panel) return;
    state.onboardingRequired = Boolean(required);
    const authenticated = Boolean(auth?.isAuthenticated());
    const demoReadOnly = String(state.selectedVehicleId || '').startsWith('demo-');
    const canClaim = authenticated && Boolean(state.dataProvider?.claimVehicle) && !demoReadOnly;
    const visible = canClaim && (state.onboardingRequired || state.onboardingExpanded);
    panel.hidden = !visible;
    if (form) form.hidden = !visible;
    if (addButton) {
      addButton.hidden = !canClaim || state.onboardingRequired;
      addButton.textContent = state.onboardingExpanded ? 'Abbrechen' : 'Fahrzeug hinzufügen';
    }
    if (title) title.textContent = state.onboardingRequired ? 'Fahrzeug verbinden' : 'Weiteres Fahrzeug hinzufügen';
    if (description) description.textContent = state.onboardingRequired
      ? 'Deinem Konto ist noch kein Fahrzeug zugewiesen. Gib den einmaligen Claim-Code ein, den du mit deinem Adapter erhalten hast.'
      : 'Gib den einmaligen Claim-Code des zusätzlichen Fahrzeugs ein. Bestehende Fahrzeuge bleiben zugewiesen.';
    if (input) input.disabled = state.onboardingBusy;
    const button = $('onboarding-submit');
    if (button) button.disabled = state.onboardingBusy;
    if (status) status.textContent = message;
  }

  function toggleOnboarding() {
    if (state.onboardingRequired || !auth?.isAuthenticated()
      || String(state.selectedVehicleId || '').startsWith('demo-')) return;
    state.onboardingExpanded = !state.onboardingExpanded;
    renderOnboarding(false, '');
    if (state.onboardingExpanded) $('onboarding-claim')?.focus();
  }

  async function submitOnboarding(event) {
    event.preventDefault();
    if (state.onboardingBusy || !state.dataProvider?.claimVehicle
      || String(state.selectedVehicleId || '').startsWith('demo-')) return;
    const input = $('onboarding-claim');
    const claim = String(input?.value || '').trim();
    if (!claim) {
      renderOnboarding(state.onboardingRequired, 'Bitte Claim-Code eingeben.');
      return;
    }
    state.onboardingBusy = true;
    renderOnboarding(state.onboardingRequired, 'Fahrzeug wird zugewiesen…');
    try {
      await state.dataProvider.claimVehicle(claim);
      if (input) input.value = '';
      state.onboardingExpanded = false;
      renderOnboarding(false, 'Fahrzeug erfolgreich zugewiesen.');
    } catch (error) {
      state.onboardingExpanded = true;
      renderOnboarding(state.onboardingRequired, error?.message || 'Onboarding fehlgeschlagen');
    } finally {
      state.onboardingBusy = false;
      const stillRequired = state.availableVehicles.length === 0;
      renderOnboarding(stillRequired, stillRequired ? $('onboarding-status')?.textContent || '' : '');
    }
  }

  function renderFirmwareAccess(message = '') {
    const panel = $('firmware-flasher');
    const access = state.firmwareAccess;
    const authorized = access?.authorized === true && access.release;
    if (!panel) return;
    panel.hidden = !authorized;
    if (!authorized) return;

    const release = access.release;
    const displayInstall = release.installMode === 'factory-install'
      && ['waveshare-esp32-c6-lcd-128-b', 'waveshare-esp32-s3-touch-lcd-185c-v2']
        .includes(release.target);
    const displayUpdate = release.installMode === 'application-update'
      && release.target === 'waveshare-esp32-c6-lcd-128-b-update';
    const displayTouch185 = release.installMode === 'factory-install'
      && release.target === 'waveshare-esp32-s3-touch-lcd-185c-v2';
    $('firmware-title').textContent = translate(displayInstall ? 'MOT Display einrichten'
      : displayUpdate ? 'MOT Display aktualisieren' : 'Adapter-Firmware');
    $('firmware-subtitle').textContent = translate(displayInstall
      ? 'Freigegebene Erstinstallation · Waveshare-Demo wird ersetzt'
      : displayUpdate ? 'Freigegebenes Display-Update · Kopplung bleibt erhalten'
      : 'Freigegebenes Update · Konfiguration bleibt erhalten');
    $('firmware-step-connect').textContent = translate(displayInstall
      ? 'MOT Display ausschließlich über ein USB-C-Datenkabel mit dem Computer verbinden.'
      : displayUpdate ? 'MOT Display über ein USB-C-Datenkabel mit dem Computer verbinden.'
      : 'Adapter vom Fahrzeug trennen und nur über ein USB-C-Datenkabel mit dem Computer verbinden.');
    $('firmware-step-select').textContent = translate(displayInstall
      ? 'USB-Gerät auswählen. Bis zur abschließenden Bestätigung bleibt die Waveshare-Demo unverändert.'
      : displayUpdate ? 'USB-Gerät auswählen. Das Display bleibt bis zur Bestätigung unverändert.'
      : 'USB-Gerät auswählen. Der Adapter bleibt dabei normal im Netzwerk.');
    $('firmware-step-install').textContent = translate(displayInstall
      ? 'Modell bestätigen und MOT Display installieren. Erst dann werden Bootloader, Partitionstabelle und Anwendung geschrieben.'
      : displayUpdate ? 'Update bestätigen. Vor dem Schreiben werden MOT-Layoutkennung und Partitionstabelle geprüft.'
      : 'Danach bestätigen und Firmware aktualisieren. Erst dann wird der Adapter für Prüfung und Schreiben vorübergehend offline genommen.');
    $('firmware-write-scope').textContent = translate(displayInstall
      ? 'Vollständige Erstinstallation ab 0x0 · Hersteller-Demo wird ersetzt'
      : displayUpdate ? 'Nur Display-Anwendung ab 0x10000 · Kopplung bleibt erhalten'
      : 'Applikation ab 0x10000 · kein Factory Reset');
    $('firmware-confirm-text').textContent = translate(displayTouch185
      ? 'Ich bestätige das Modell Waveshare ESP32-S3-Touch-LCD-1.85C V2 (360x360, 16 MB). Die Hersteller-Firmware darf vollständig durch MOT Display ersetzt werden.'
      : displayInstall
      ? 'Ich bestätige das Modell Waveshare ESP32-C6-LCD-1.28-B (SKU 35451). Die Hersteller-Demo darf vollständig durch MOT Display ersetzt werden.'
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
    const supported = Boolean(state.firmwareFlasher?.supported());
    $('firmware-browser-warning').hidden = supported;
    $('firmware-connect').disabled = state.firmwareBusy || !supported;
    $('firmware-confirm').disabled = state.firmwareBusy || !state.firmwareFlasher?.getDeviceInfo();
    $('firmware-flash').disabled = state.firmwareBusy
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
    if (!state.dataProvider?.getFirmwareAccess) return;
    try {
      const displayTouch185Access = await state.dataProvider.getFirmwareAccess('waveshare-esp32-s3-touch-lcd-185c-v2');
      const displayUpdateAccess = displayTouch185Access?.authorized ? null
        : await state.dataProvider.getFirmwareAccess('waveshare-esp32-c6-lcd-128-b-update');
      const displayFactoryAccess = displayTouch185Access?.authorized || displayUpdateAccess?.authorized ? null
        : await state.dataProvider.getFirmwareAccess('waveshare-esp32-c6-lcd-128-b');
      state.firmwareAccess = displayTouch185Access?.authorized ? displayTouch185Access
        : displayUpdateAccess?.authorized ? displayUpdateAccess
        : displayFactoryAccess?.authorized ? displayFactoryAccess
          : await state.dataProvider.getFirmwareAccess();
      if (!state.firmwareAccess?.authorized) {
        renderFirmwareAccess();
        return;
      }
      const module = await import('./firmware/web-flasher.js?v=20261028-display-185-pre18');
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
    } catch (error) {
      console.error('Firmware access failed:', error);
      state.firmwareAccess = null;
      renderFirmwareAccess();
    }
  }

  function setPasswordRecoveryStatus(message, level = 'info') {
    const status = $('password-recovery-status');
    if (!status) return;
    status.textContent = message;
    status.dataset.level = level;
  }

  function renderPasswordRecoveryAccess(message = '') {
    const panel = $('password-recovery');
    const authorized = state.passwordRecoveryAccess?.authorized === true;
    if (!panel) return;
    panel.hidden = !authorized;
    if (!authorized) return;
    $('password-recovery-expiry').textContent = new Date(
      state.passwordRecoveryAccess.expiresAt * 1000
    ).toLocaleString(activeLocale());
    const supported = Boolean(state.passwordRecovery?.supported());
    $('password-recovery-browser-warning').hidden = supported;
    $('password-recovery-confirm').disabled = state.passwordRecoveryBusy;
    $('password-recovery-start').disabled = state.passwordRecoveryBusy
      || !supported || !$('password-recovery-confirm').checked;
    if (message) setPasswordRecoveryStatus(message);
  }

  async function loadPasswordRecoveryAccess() {
    if (!state.dataProvider?.getPasswordRecoveryAccess) return;
    try {
      state.passwordRecoveryAccess = await state.dataProvider.getPasswordRecoveryAccess();
      if (!state.passwordRecoveryAccess?.authorized) {
        renderPasswordRecoveryAccess();
        return;
      }
      const module = await import('./firmware/password-recovery.js?v=20260907-password-recovery1');
      state.passwordRecovery = module.createPasswordRecovery({
        onStatus: setPasswordRecoveryStatus,
        onPassword: password => {
          const output = $('password-recovery-output');
          output.textContent = password;
          $('password-recovery-result').hidden = false;
          $('password-recovery-clear').disabled = false;
        }
      });
      renderPasswordRecoveryAccess();
    } catch (error) {
      console.error('Password recovery access failed:', error);
      state.passwordRecoveryAccess = null;
      renderPasswordRecoveryAccess();
    }
  }

  async function recoverLocalPassword() {
    if (state.passwordRecoveryBusy || !state.passwordRecovery
      || !$('password-recovery-confirm').checked) return;
    state.passwordRecoveryBusy = true;
    $('password-recovery-output').textContent = '';
    $('password-recovery-result').hidden = true;
    $('password-recovery-clear').disabled = true;
    renderPasswordRecoveryAccess();
    try {
      await state.passwordRecovery.recover({
        authorize: () => state.dataProvider.authorizePasswordRecovery(),
        reportResult: (operationId, result) => state.dataProvider.reportPasswordRecoveryResult(operationId, result)
      });
      $('password-recovery-confirm').checked = false;
    } catch (error) {
      console.error('Password recovery failed:', error?.message || error);
    } finally {
      state.passwordRecoveryBusy = false;
      renderPasswordRecoveryAccess();
    }
  }

  function clearRecoveredPassword() {
    const output = $('password-recovery-output');
    output.textContent = '';
    $('password-recovery-result').hidden = true;
    $('password-recovery-clear').disabled = true;
    setPasswordRecoveryStatus('Passwortanzeige wurde geleert.');
  }

  function setUsbDiagnosticsStatus(message, level = 'info') {
    const status = $('usb-diagnostics-status');
    if (!status) return;
    status.textContent = message;
    status.dataset.level = level;
  }

  function renderUsbDiagnosticsAccess(message = '') {
    const panel = $('usb-diagnostics');
    const authorized = state.usbDiagnosticsAccess?.authorized === true;
    if (!panel) return;
    panel.hidden = !authorized;
    if (!authorized) return;
    $('usb-diagnostics-expiry').textContent = new Date(
      state.usbDiagnosticsAccess.expiresAt * 1000
    ).toLocaleString(activeLocale());
    const supported = Boolean(state.usbDiagnostics?.supported());
    $('usb-diagnostics-browser-warning').hidden = supported;
    $('usb-diagnostics-start').disabled = state.usbDiagnosticsBusy || !supported;
    $('usb-diagnostics-copy').disabled = state.usbDiagnosticsBusy
      || !$('usb-diagnostics-log').textContent.trim();
    if (message) setUsbDiagnosticsStatus(message);
  }

  async function loadUsbDiagnosticsAccess() {
    if (!state.dataProvider?.getUsbDiagnosticsAccess) return;
    try {
      state.usbDiagnosticsAccess = await state.dataProvider.getUsbDiagnosticsAccess();
      if (!state.usbDiagnosticsAccess?.authorized) {
        renderUsbDiagnosticsAccess();
        return;
      }
      const module = await import('./firmware/usb-diagnostics.js?v=20260917-usbdiag4');
      state.usbDiagnostics = module.createUsbDiagnostics({
        onStatus: setUsbDiagnosticsStatus,
        onLog: line => {
          const output = $('usb-diagnostics-log');
          output.textContent += `${line}\n`;
        }
      });
      renderUsbDiagnosticsAccess();
    } catch (error) {
      console.error('USB diagnostics access failed:', error);
      state.usbDiagnosticsAccess = null;
      renderUsbDiagnosticsAccess();
    }
  }

  async function runUsbDiagnostics() {
    if (state.usbDiagnosticsBusy || !state.usbDiagnostics) return;
    state.usbDiagnosticsBusy = true;
    $('usb-diagnostics-log').textContent = '';
    renderUsbDiagnosticsAccess();
    try {
      await state.usbDiagnostics.run({
        authorize: () => state.dataProvider.authorizeUsbDiagnostics(),
        reportResult: (operationId, result) => state.dataProvider.reportUsbDiagnosticsResult(operationId, result)
      });
    } catch (error) {
      console.error('USB diagnostics failed:', error?.message || error);
    } finally {
      state.usbDiagnosticsBusy = false;
      renderUsbDiagnosticsAccess();
    }
  }

  async function copyUsbDiagnostics() {
    const text = $('usb-diagnostics-log')?.textContent.trim();
    if (!text) return;
    try {
      await navigator.clipboard.writeText(text);
      setUsbDiagnosticsStatus('Diagnose wurde kopiert.', 'success');
    } catch (_) {
      setUsbDiagnosticsStatus('Diagnose konnte nicht kopiert werden.', 'error');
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
        authorizeDownload: () => state.dataProvider.authorizeFirmwareDownload(
          state.firmwareAccess.release.target
        ),
        reportResult: (operationId, result, target) => state.dataProvider.reportFirmwareResult(operationId, result, target)
      });
      const displayInstall = state.firmwareAccess?.release?.installMode === 'factory-install';
      const displayUpdate = state.firmwareAccess?.release?.target === 'waveshare-esp32-c6-lcd-128-b-update';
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

  async function beginLogin() {
    if (!auth || state.authBusy) return;
    state.authBusy = true;
    renderAuthState('Weiterleitung…');
    try { await auth.login({ remember: Boolean($('auth-remember')?.checked) }); }
    catch (error) {
      state.authBusy = false;
      console.error('MOT login failed:', error);
      renderAuthState(error.message || 'Login fehlgeschlagen');
    }
  }

  async function beginLogout() {
    if (!auth || state.authBusy) return;
    state.authBusy = true;
    renderAuthState('Abmeldung…');
    try { await auth.logout(); }
    catch (error) {
      state.authBusy = false;
      console.error('MOT logout failed:', error);
      renderAuthState(error.message || 'Logout fehlgeschlagen');
    }
  }

  function configuredSeconds(value, fallback) {
    const seconds = Number(value ?? fallback);
    return Number.isFinite(seconds) && seconds >= 0 ? seconds : fallback;
  }

  const VEHICLE_ONLINE_MS =
    configuredSeconds(dashboardCfg.vehicleOnlineSeconds, 120) * 1000;
  const SUPPLY_STALE_MS = 60 * 60 * 1000;
  const LOCATION_CURRENT_MS = (() => {
    const milliseconds = Number(dashboardCfg.locationFreshnessMs ?? 60000);
    return Number.isFinite(milliseconds) && milliseconds >= 0
      ? milliseconds
      : 60000;
  })();
  const VEHICLE_STALE_MS =
    Math.max(
      configuredSeconds(dashboardCfg.vehicleStaleSeconds, 600) * 1000,
      VEHICLE_ONLINE_MS
    );
  const OBD2_FRESHNESS_KEYS = [
    'display/soc',
    'bms/soc_display',
    'bms/standard_soc',
    'display/speed_kmh',
    'display/odometer_km'
  ];
  const ADAPTER_FRESHNESS_KEYS = [
    'status/online',
    'system/heartbeat'
  ];
  const CHARGING_FRESHNESS_KEYS = [
    'charging/is_charging',
    'charging/plugged'
  ];
  const POWER_FRESHNESS_KEYS = [
    'bms/vehicle_power_w',
    'bms/pack_power_w',
    'charging/power_signed',
    'charging/power_display'
  ];

  function setText(id, value) {
    const el = $(id);
    if (el) el.textContent = value;
    document.querySelectorAll(`[data-mirror-for="${id}"]`).forEach(mirror => {
      mirror.textContent = value;
    });
  }
  function syncDot(id) {
    const source = $(id);
    if (!source) return;
    document.querySelectorAll(`[data-mirror-dot="${id}"]`).forEach(mirror => {
      mirror.className = source.className;
    });
  }
  function fmtNum(v, digits = 0) { const n = Number(v); return Number.isFinite(n) ? n.toFixed(digits) : '--'; }
  function fmtCoord(v, positiveSuffix, negativeSuffix) {
    const n = Number(v);
    if (!Number.isFinite(n)) return '--';
    const suffix = n >= 0 ? positiveSuffix : negativeSuffix;
    return `${Math.abs(n).toFixed(5)}° ${suffix}`;
  }
  function baseTopic(vehicleId = state.selectedVehicleId) {
    const prefix = (mqttCfg.topicPrefix || 'mot').replace(/\/$/, '');
    const vehicle = vehicleId || mqttCfg.vehicleId || 'pioneer';
    return `${prefix}/${vehicle}`;
  }
  function isUsableIp(value) {
    const ip = String(value || '').trim();
    return ip !== '' && ip !== '--' && ip !== '0.0.0.0';
  }

  function parseTimestampMs(value) {
    if (value === null || value === undefined) return 0;

    if (typeof value === 'number' && Number.isFinite(value)) {
      if (value >= 1e12) return value;
      if (value >= 1e9) return value * 1000;
      return 0;
    }

    const raw = String(value).trim();
    if (!raw) return 0;

    if (/^\d{13}$/.test(raw)) return Number(raw);
    if (/^\d{10}$/.test(raw)) return Number(raw) * 1000;

    const parsed = Date.parse(raw);
    return Number.isNaN(parsed) ? 0 : parsed;
  }

  function relativeTime(timestampMs) {
    if (!timestampMs) return translate('Noch kein Update empfangen');
    return window.MOTFreshness.ageLabel(timestampMs, {
      locale: activeLocale(),
      translate
    });
  }

  function updateVehicleStatus() {
    const statusEl = $('vehicle-status');
    const detailEl = $('vehicle-last-update');
    const dotEl = $('vehicle-dot');

    if (!statusEl || !detailEl || !dotEl) return;

    dotEl.classList.remove('online', 'connected', 'stale', 'offline');

    const adapterAgeMs = state.adapterLastSeenMs
      ? Math.max(0, Date.now() - state.adapterLastSeenMs)
      : Number.POSITIVE_INFINITY;
    const adapterConnected = adapterAgeMs <= VEHICLE_ONLINE_MS &&
      state.values['status/online'] !== false;
    const telemetryAgeMs = state.vehicleLastSeenMs
      ? Math.max(0, Date.now() - state.vehicleLastSeenMs)
      : Number.POSITIVE_INFINITY;
    const telemetryFresh = telemetryAgeMs <= VEHICLE_ONLINE_MS;

    if (telemetryFresh) {
      setText('vehicle-status', translate('Sendet Daten'));
      setText('vehicle-last-update', `${translate('Letztes Fahrzeugupdate')} ${relativeTime(state.vehicleLastSeenMs)}`);
      setText('side-updated', relativeTime(state.vehicleLastSeenMs));
      dotEl.classList.add('online');
      syncDot('vehicle-dot');
      return;
    }

    if (adapterConnected) {
      setText('vehicle-status', translate('Adapter verbunden'));
      setText('vehicle-last-update', state.vehicleLastSeenMs
        ? `${translate('Keine aktuellen Fahrzeugdaten')} · ${translate('letztes Update')} ${relativeTime(state.vehicleLastSeenMs)}`
        : translate('Noch keine Fahrzeugdaten empfangen'));
      setText('side-updated', state.vehicleLastSeenMs ? relativeTime(state.vehicleLastSeenMs) : '--');
      dotEl.classList.add('connected');
      syncDot('vehicle-dot');
      return;
    }

    setText('vehicle-status', translate('Offline'));
    setText('vehicle-last-update', state.adapterLastSeenMs
      ? `${translate('Letzter Adapterkontakt')} ${relativeTime(state.adapterLastSeenMs)}`
      : translate('Noch kein Adapterkontakt empfangen'));
    setText('side-updated', state.vehicleLastSeenMs ? relativeTime(state.vehicleLastSeenMs) : '--');
    dotEl.classList.add('offline');
    syncDot('vehicle-dot');
  }

  function setLiveStatus(status = {}) {
    const stateName = status.state || 'disabled';
    const labels = {
      connected: 'Verbunden',
      connecting: 'Verbinden…',
      reconnecting: 'Wiederverbinden…',
      disconnected: 'Getrennt',
      disabled: 'Deaktiviert'
    };
    setText('live-status', labels[stateName] || stateName);
    setText('live-detail', status.detail || '');
    const dot = $('live-dot');
    if (!dot) return;
    dot.classList.remove('online', 'stale');
    if (stateName === 'connected') dot.classList.add('online');
    else if (stateName === 'connecting' || stateName === 'reconnecting') dot.classList.add('stale');
    syncDot('live-dot');
  }

  function updateObd2Freshness() {
    let latest = 0;
    let source = '';
    OBD2_FRESHNESS_KEYS.forEach(key => {
      const receivedAt = parseTimestampMs(state.metadata[key]?.receivedAt);
      if (receivedAt > latest) {
        latest = receivedAt;
        source = key;
      }
    });
    state.vehicleLastSeenMs = latest;
    state.vehicleLastSeenSource = source;
    updateVehicleStatus();
  }

  function updateAdapterFreshness() {
    state.adapterLastSeenMs = ADAPTER_FRESHNESS_KEYS.reduce((latest, key) => Math.max(
      latest,
      parseTimestampMs(state.metadata[key]?.receivedAt)
    ), 0);
    updateVehicleStatus();
  }

  const SOC_TOPIC_PRIORITY = ['display/soc', 'bms/soc_display', 'bms/standard_soc'];

  function resolvedSoc() {
    const candidates = SOC_TOPIC_PRIORITY.map((key, priority) => {
      const raw = state.values[key];
      const value = raw === null || raw === undefined || raw === '' ? NaN : Number(raw);
      return {
        key,
        priority,
        value,
        receivedAt: parseTimestampMs(state.metadata[key]?.receivedAt)
      };
    }).filter(candidate => Number.isFinite(candidate.value));

    if (!candidates.length) return null;
    // Display-CAN is the canonical SOC for the main dashboard. Older Pioneer
    // V1 firmware can also publish a newer but invalid Standard-CAN value near
    // 100%, so timestamps must never override the source priority here.
    return candidates[0];
  }

  function updateSocFreshness() {
    const receivedAt = resolvedSoc()?.receivedAt || 0;
    if (!receivedAt) {
      setText('soc-updated', 'Stand: unbekannt');
      return;
    }
    setText('soc-updated', window.MOTFreshness.status(receivedAt, VEHICLE_ONLINE_MS, {
      locale: activeLocale(),
      translate
    }));
  }

  function latestTopicTimestamp(keys) {
    return keys.reduce((latest, key) => Math.max(
      latest,
      parseTimestampMs(state.metadata[key]?.receivedAt)
    ), 0);
  }

  function updatePowerFreshness() {
    const card = $('overview')?.querySelector('.overview-charging');
    const status = $('power-updated');
    if (!card || !status) return;

    const charging = state.values['charging/is_charging'] === true ||
      Number(state.values['charging/is_charging']) === 1;
    const speed = Number(state.values['display/speed_kmh'] ?? state.values['display/speed']);
    const moving = !charging && Number.isFinite(speed) && speed > 1;
    const chargingTimestamp = latestTopicTimestamp(CHARGING_FRESHNESS_KEYS);
    const powerTimestamp = latestTopicTimestamp(POWER_FRESHNESS_KEYS);
    const receivedAt = moving
      ? powerTimestamp
      : charging
        ? Math.max(chargingTimestamp, powerTimestamp)
        : chargingTimestamp;

    if (!receivedAt) {
      card.classList.remove('is-data-stale');
      status.hidden = true;
      status.textContent = '';
      return;
    }

    const stale = Date.now() - receivedAt > VEHICLE_ONLINE_MS;
    card.classList.toggle('is-data-stale', stale);
    status.hidden = !stale;
    status.textContent = stale
      ? window.MOTFreshness.status(receivedAt, VEHICLE_ONLINE_MS, {
        locale: activeLocale(),
        translate
      })
      : '';
  }

  function updateDeviceInfo() {
    const mode = String(state.networkMode || '--').trim() || '--';
    const ip = String(state.deviceIp || '--').trim() || '--';
    const hasIp = isUsableIp(ip);
    const localWebUiReachable = hasIp && mode.toLowerCase() === 'wifi';

    setText('device-network-mode', mode);

    const ipEl = $('device-ip');
    if (ipEl) {
      ipEl.textContent = hasIp ? ip : '--';

      if (localWebUiReachable) {
        ipEl.href = `http://${ip}/`;
        ipEl.classList.add('available');
        ipEl.setAttribute('aria-disabled', 'false');
        ipEl.title = 'Lokale Geräte-WebUI öffnen';
      } else {
        ipEl.removeAttribute('href');
        ipEl.classList.remove('available');
        ipEl.setAttribute('aria-disabled', 'true');
        ipEl.title = hasIp
          ? 'Diese IP ist nur im gleichen lokalen Netzwerk erreichbar'
          : 'Noch keine Geräte-IP über MQTT empfangen';
      }
    }

    let detail = state.mqttDetail ||
      (state.mqttConnected ? 'Verbunden' : 'MQTT getrennt');

    if (state.mqttConnected) {
      const parts = ['Verbunden mit MQTT'];
      if (mode !== '--') parts.push(mode);
      if (hasIp) parts.push(ip);
      detail = parts.join(' · ');
    }

    setText('mqtt-detail', detail);

    const mobileDetail = $('mobile-device-detail');
    if (mobileDetail) {
      mobileDetail.textContent =
        `Netzwerk: ${mode} · WebUI: ${hasIp ? ip : '--'}`;

      mobileDetail.classList.toggle('available', localWebUiReachable);

      if (localWebUiReachable) {
        mobileDetail.setAttribute('role', 'link');
        mobileDetail.setAttribute('tabindex', '0');
        mobileDetail.title = 'Lokale Geräte-WebUI öffnen';
      } else {
        mobileDetail.removeAttribute('role');
        mobileDetail.removeAttribute('tabindex');
        mobileDetail.title = hasIp
          ? 'Diese IP ist nur im gleichen lokalen WLAN erreichbar'
          : 'Noch keine Geräte-IP über MQTT empfangen';
      }
    }
    setText('mobile-connection-network', `Netzwerk: ${mode} · WebUI: ${hasIp ? ip : '--'}`);
  }

  function openLocalWebUi() {
    const mode = String(state.networkMode || '').trim().toLowerCase();
    const ip = String(state.deviceIp || '').trim();

    if (mode === 'wifi' && isUsableIp(ip)) {
      window.open(`http://${ip}/`, '_blank', 'noopener');
    }
  }

  document.addEventListener('click', event => {
    if (event.target?.id === 'mobile-device-detail' &&
        event.target.classList.contains('available')) {
      openLocalWebUi();
    }
  });

  document.addEventListener('keydown', event => {
    if (event.target?.id === 'mobile-device-detail' &&
        event.target.classList.contains('available') &&
        (event.key === 'Enter' || event.key === ' ')) {
      event.preventDefault();
      openLocalWebUi();
    }
  });

  function setOnline(ok, detail) {
    state.mqttConnected = ok;
    state.mqttDetail = detail || (ok ? 'Verbunden mit MQTT' : 'MQTT getrennt');

    setText('mqtt-status', ok ? 'Online' : 'Offline');
    setText('side-online', ok ? 'Online' : 'Offline');
    $('mqtt-dot')?.classList.toggle('online', ok);
    $('side-dot')?.classList.toggle('online', ok);
    syncDot('mqtt-dot');

    updateDeviceInfo();
  }
  function updateClock() {
    const d = new Date();
    setText('date-now', d.toLocaleDateString(activeLocale()));
    setText('time-now', d.toLocaleTimeString(activeLocale()));
    updateVehicleStatus();
    updateSocFreshness();
    updatePowerFreshness();
    if (state.values['location/latitude'] !== undefined && state.values['location/longitude'] !== undefined) {
      renderLocationStatus('mqtt');
    }
  }
  setInterval(updateClock, 1000); updateClock();

  function setSoc(v) {
    const soc = Math.max(0, Math.min(100, Number(v)));
    if (!Number.isFinite(soc)) return;
    setText('soc-main', `${soc.toFixed(0)}%`); setText('soc-battery', `${soc.toFixed(0)}%`);
    $('soc-ring')?.style.setProperty('--p', soc); $('soc-ring-2')?.style.setProperty('--p', soc);
    renderRangeForecast();
  }
  function renderResolvedSoc() {
    const selected = resolvedSoc();
    if (selected) setSoc(selected.value);
  }
  function renderRangeForecast() {
    const soc = resolvedSoc()?.value;
    const maxRange = Number(state.rangeKmAt100 || vehicleCfg.defaultRangeKmAt100 || 140);
    const reserveSoc = Math.max(0, Math.min(50, Number(state.rangeReserveSoc || 0)));
    if (!Number.isFinite(soc)) return;
    const usableSoc = Math.max(0, soc - reserveSoc);
    const standardRange = Math.round(maxRange * usableSoc / 100);
    const forecast = state.rangeForecast;
    const historical = Number(forecast?.historicalKmPerSoc);
    const confidence = Math.max(0, Math.min(1, Number(forecast?.confidence)));
    const learned = Number.isFinite(historical) && Number.isFinite(confidence)
      ? confidence * historical + (1 - confidence) * maxRange / 100
      : Number(forecast?.effectiveKmPerSoc);
    const hasForecast = Number.isFinite(learned) && Number(forecast?.tripCount) > 0;
    const displayedRange = hasForecast ? Math.round(usableSoc * learned) : standardRange;
    const rangeToZero = hasForecast ? Math.round(soc * learned) : Math.round(maxRange * soc / 100);
    const reserveLabel = reserveSoc > 0 ? ` · bis ${reserveSoc}%` : '';
    setText('range-main', formatDistance(displayedRange));
    setText('range-reserve-label', `bis ${reserveSoc} %`);
    setText('range-zero-main', formatDistance(rangeToZero));
    setText('range-forecast-main', formatDistance(displayedRange));
    setText('range-method-main', hasForecast ? 'Persönliche Prognose' : `Nach SoC · Basis ${formatDistance(maxRange)}`);
    setText('range-method-reserve', reserveLabel);
    setText('range-soc-comparison', `Nach SoC: ${formatDistance(standardRange)} · Basis ${formatDistance(maxRange)}${reserveLabel}`);
    setText('range-forecast-basis', hasForecast
      ? `Basierend auf ${formatDistance(forecast.distanceKm)} · ${forecast.tripCount} ${Number(forecast.tripCount) === 1 ? 'Fahrt' : 'Fahrten'}`
      : 'Noch keine ausreichende Fahrhistorie');
  }
  async function loadRangeForecast(force = false) {
    const vehicleId = state.selectedVehicleId;
    if (!vehicleId || !state.dataProvider?.getRangeForecast) return;
    if (!force && state.rangeForecastVehicleId === vehicleId) return;
    if (!force && state.rangeForecastLoadingVehicleId === vehicleId) return;
    const requestId = ++state.rangeForecastRequest;
    state.rangeForecastLoadingVehicleId = vehicleId;
    try {
      const result = await state.dataProvider.getRangeForecast();
      if (requestId !== state.rangeForecastRequest || vehicleId !== state.selectedVehicleId) return;
      state.rangeForecast = result?.rangeForecast || null;
      state.rangeForecastVehicleId = vehicleId;
      renderRangeForecast();
    } catch (error) {
      if (requestId !== state.rangeForecastRequest || vehicleId !== state.selectedVehicleId) return;
      console.warn('MOT range forecast request failed', error);
    } finally {
      if (requestId === state.rangeForecastRequest) state.rangeForecastLoadingVehicleId = null;
    }
  }
  function renderEfficiencyComparison() {
    const panel = $('efficiency-comparison');
    if (!panel) return;
    const comparison = state.efficiencyComparison;
    panel.hidden = !comparison;
    if (!comparison) return;
    const translate = text => window.MOT_I18N?.translate?.(text) || text;
    const month = /^\d{4}-\d{2}$/.test(String(comparison.month || ''))
      ? new Intl.DateTimeFormat(activeLocale(), { month: 'long', year: 'numeric' })
        .format(new Date(`${comparison.month}-01T12:00:00Z`))
      : translate('Vormonat');
    setText('efficiency-period', month);
    const flag = $('efficiency-flag');
    flag?.classList.remove('is-positive', 'is-neutral', 'is-negative');
    if (!comparison.available) {
      setText('efficiency-flag', '=');
      flag?.classList.add('is-neutral');
      setText('efficiency-personal', '--');
      setText('efficiency-community', '--');
      setText('efficiency-result', translate('Noch nicht genügend Vergleichsdaten'));
      return;
    }
    const marker = ['+', '=', '-'].includes(comparison.flag) ? comparison.flag : '=';
    setText('efficiency-flag', marker);
    flag?.classList.add(marker === '+' ? 'is-positive' : (marker === '-' ? 'is-negative' : 'is-neutral'));
    const personalEfficiency = Number(comparison.personal?.averageNetKwhPer100Km);
    const communityEfficiency = Number(comparison.community?.averageNetKwhPer100Km);
    setText('efficiency-personal', formatEfficiency(personalEfficiency));
    setText('efficiency-community', formatEfficiency(communityEfficiency));
    const label = marker === '+'
      ? 'Effizienter als die Community'
      : (marker === '-' ? 'Weniger effizient als die Community' : 'Ähnlich wie die Community');
    const signed = units()?.efficiencyDifference(
      personalEfficiency, communityEfficiency, state.unitSystem, activeLocale(), 2
    ) || '--';
    setText('efficiency-result', `${translate(label)} · ${signed}`);
  }
  async function loadEfficiencyComparison() {
    const vehicleId = state.selectedVehicleId;
    if (!vehicleId || !state.dataProvider?.getEfficiencyComparison || !auth?.isAuthenticated()) return;
    const requestId = ++state.efficiencyComparisonRequest;
    try {
      const result = await state.dataProvider.getEfficiencyComparison();
      if (requestId !== state.efficiencyComparisonRequest || vehicleId !== state.selectedVehicleId) return;
      state.efficiencyComparison = result;
      state.efficiencyComparisonVehicleId = vehicleId;
      renderEfficiencyComparison();
    } catch (error) {
      if (requestId !== state.efficiencyComparisonRequest) return;
      console.warn('MOT efficiency comparison request failed', error);
      state.efficiencyComparison = null;
      renderEfficiencyComparison();
    }
  }
  function renderLastCharge() {
    const translate = text => window.MOT_I18N?.translate?.(text) || text;
    const charge = state.lastCharge;
    const chargeNumber = value => {
      if (value === null || value === undefined || value === '') return NaN;
      const parsed = Number(value);
      return Number.isFinite(parsed) ? parsed : NaN;
    };
    const energy = chargeNumber(charge?.energyKwh);
    const discharged = chargeNumber(charge?.dischargedKwh);
    const net = chargeNumber(charge?.netKwh);
    const coverage = chargeNumber(charge?.coveragePercent);
    const estimate = chargeNumber(charge?.socEstimateKwh);
    const startSoc = chargeNumber(charge?.startSoc);
    const peakSoc = chargeNumber(charge?.peakSoc);
    const endSoc = chargeNumber(charge?.endSoc);
    const sessions = chargeNumber(charge?.sessionCount);
    const measuredUsable = Number.isFinite(energy) && (!Number.isFinite(coverage) || coverage >= 5);
    const minimum = measuredUsable && Number.isFinite(coverage) && coverage < 95;
    setText('charge-energy', measuredUsable
      ? `${minimum ? `${translate('mind.')} ` : ''}${fmtNum(energy, 2)} kWh`
      : translate('Messenergie nicht verfügbar'));
    const details = [];
    if (Number.isFinite(net)) details.push(`${translate('Netto im Akku')} ${fmtNum(net, 2)} kWh`);
    if (Number.isFinite(discharged) && discharged > 0.005) details.push(`${translate('Entladung vor Fahrt')} ${fmtNum(discharged, 2)} kWh`);
    if (Number.isFinite(estimate)) details.push(`${translate('SoC-Schätzung')} ${fmtNum(estimate, 2)} kWh`);
    if (charge?.source === 'inferred_offline') details.push(translate('Offline-Ladung aus SOC und Kilometerstand erkannt'));
    if (Number.isFinite(startSoc) && Number.isFinite(peakSoc) && Number.isFinite(endSoc)) details.push(`SoC ${fmtNum(startSoc, 0)} → max. ${fmtNum(peakSoc, 0)} → ${fmtNum(endSoc, 0)} %`);
    if (Number.isFinite(sessions) && sessions > 1) details.push(`${fmtNum(sessions, 0)} ${translate('Ladevorgänge')}`);
    if (Number.isFinite(coverage)) details.push(`${translate('Datenabdeckung')} ${fmtNum(coverage, 0)} %`);
    if (charge?.finalized === false) details.push(translate('Ladebilanz offen'));
    if (Number.isFinite(Number(charge?.at))) details.push(new Date(Number(charge.at)).toLocaleString(activeLocale(), {
      day: '2-digit', month: '2-digit', year: '2-digit', hour: '2-digit', minute: '2-digit'
    }));
    setText('charge-energy-detail', details.length ? details.join(' · ') : translate('Noch keine abgeschlossene Ladung'));
  }
  function renderDriveSinceCharge() {
    const summary = state.driveSinceCharge;
    const incomplete = summary?.distanceComplete === false;
    const number = value => {
      if (value === null || value === undefined || value === '') return NaN;
      const parsed = Number(value);
      return Number.isFinite(parsed) ? parsed : NaN;
    };
    const distance = number(summary?.distanceKm);
    const consumption = number(summary?.consumptionKwhPer100Km);
    const duration = number(summary?.durationMinutes);
    setText('trip', formatDistance(distance));
    setText('consumption', Number.isFinite(consumption)
      ? formatEfficiency(consumption)
      : '--');
    const incompleteNote = document.getElementById('drive-since-charge-incomplete');
    if (incompleteNote) {
      incompleteNote.hidden = !incomplete;
      incompleteNote.textContent = translate('Seit letzter Ladung unvollständig: Ein Teil der Fahrt wurde offline aufgezeichnet.');
    }
    if (!Number.isFinite(duration)) {
      setText('drive-time', '--');
    } else {
      const minutes = Math.max(0, Math.round(duration));
      const hours = Math.floor(minutes / 60);
      setText('drive-time', hours
        ? `${hours} h ${minutes % 60} min`
        : `${minutes} min`);
    }
  }
  function renderDriveSinceTripReset() {
    const summary = state.driveSinceTripReset;
    const number = value => {
      if (value === null || value === undefined || value === '') return NaN;
      const parsed = Number(value);
      return Number.isFinite(parsed) ? parsed : NaN;
    };
    const consumption = number(summary?.consumptionKwhPer100Km);
    const duration = number(summary?.durationMinutes);
    setText('trip-reset-distance', formatDistance(number(summary?.distanceKm)));
    setText('trip-reset-consumption', Number.isFinite(consumption)
      ? formatEfficiency(consumption) : '--');
    if (!Number.isFinite(duration)) {
      setText('trip-reset-time', '--');
    } else {
      const minutes = Math.max(0, Math.round(duration));
      const hours = Math.floor(minutes / 60);
      setText('trip-reset-time', hours ? `${hours} h ${minutes % 60} min` : `${minutes} min`);
    }
  }
  async function loadLastCharge() {
    const vehicleId = state.selectedVehicleId;
    if (!vehicleId || !state.dataProvider?.getCurrentJourney) return;
    const requestId = ++state.lastChargeRequest;
    try {
      const result = await state.dataProvider.getCurrentJourney();
      if (requestId !== state.lastChargeRequest || vehicleId !== state.selectedVehicleId) return;
      state.lastCharge = result?.lastCharge || null;
      state.driveSinceCharge = result?.driveSinceCharge || null;
      state.driveSinceTripReset = result?.driveSinceTripReset || null;
      state.lastChargeVehicleId = vehicleId;
      renderLastCharge();
      renderDriveSinceCharge();
      renderDriveSinceTripReset();
    } catch (error) {
      if (requestId !== state.lastChargeRequest) return;
      console.warn('MOT last charge request failed', error);
    }
  }
  window.addEventListener('mot-language-change', () => {
    updateClock();
    renderRangeForecast();
    renderEfficiencyComparison();
    renderLastCharge();
    renderDriveSinceCharge();
    renderDriveSinceTripReset();
    renderAccessStatus();
    renderTyrePressure();
    renderSupplyVoltage();
    updateDeviceInfo();
    window.MOTHistoryChart?.render?.();
  });
  function locationReceivedAtMs() {
    const latMeta =
      state.metadata['location/latitude'] ||
      state.metadata['location/lat'] ||
      state.metadata['gps/latitude'] ||
      state.metadata['gps/lat'];
    const lonMeta =
      state.metadata['location/longitude'] ||
      state.metadata['location/lon'] ||
      state.metadata['gps/longitude'] ||
      state.metadata['gps/lon'];
    const latMs = parseTimestampMs(latMeta?.receivedAt);
    const lonMs = parseTimestampMs(lonMeta?.receivedAt);
    if (latMs && lonMs) return Math.min(latMs, lonMs);
    return latMs || lonMs || 0;
  }

  function formatLocationTimestamp(timestampMs) {
    const date = new Date(timestampMs);
    if (Number.isNaN(date.getTime())) return 'Zeitpunkt nicht verfügbar';

    return new Intl.DateTimeFormat(activeLocale(), {
      dateStyle: 'short',
      timeStyle: 'medium'
    }).format(date);
  }

  function renderLocationStatus(source = 'mqtt') {
    if (source === 'default') {
      setText(
        'location-title',
        vehicleCfg.defaultLocation?.label || 'Default Standort'
      );
      setText('location-updated', 'Default Standort aus config.js');
      return;
    }

    const receivedAt = locationReceivedAtMs();

    if (!receivedAt) {
      setText('location-title', 'Letzter Standort');
      setText('location-updated', 'Zeitpunkt nicht verfügbar');
      return;
    }

    const ageMs = Math.max(0, Date.now() - receivedAt);
    const isCurrent = ageMs <= LOCATION_CURRENT_MS;
    const absolute = formatLocationTimestamp(receivedAt);
    const relative = relativeTime(receivedAt);

    setText(
      'location-title',
      isCurrent ? 'Aktueller Standort' : 'Letzter Standort'
    );
    setText(
      'location-updated',
      `Letzte Aktualisierung ${relative} · ${absolute}`
    );
  }

  function renderLocationAltitude() {
    const rawAltitude = state.values['location/altitude_m'];
    const altitude = rawAltitude === null || rawAltitude === undefined || rawAltitude === ''
      ? NaN
      : Number(rawAltitude);
    const receivedAt = parseTimestampMs(state.metadata['location/altitude_m']?.receivedAt);
    const label = receivedAt && Date.now() - receivedAt > LOCATION_CURRENT_MS
      ? 'Letzte Höhe'
      : 'Aktuelle Höhe';
    setText(
      'location-altitude',
      Number.isFinite(altitude) ? `· ${label} ${Math.round(altitude)} m` : '· Aktuelle Höhe -- m'
    );
  }




  function uptime(sec) {
    const n = Number(sec); if (!Number.isFinite(n)) return '--';
    const h = Math.floor(n / 3600), m = Math.floor((n % 3600) / 60);
    return h > 0 ? `${h}h ${m}m` : `${m}m`;
  }
  function parsePayload(payload) {
    const s = payload.toString();
    if (s === 'true') return true; if (s === 'false') return false;
    const n = Number(s); if (s.trim() !== '' && Number.isFinite(n)) return n;
    try { return JSON.parse(s); } catch { return s; }
  }
  function updateBmsPowerFlow() {
    const vehiclePower = Number(state.values['bms/vehicle_power_w']);
    const packPower = Number(state.values['bms/pack_power_w']);
    const powerW = Number.isFinite(vehiclePower)
      ? vehiclePower
      : (Number.isFinite(packPower) ? -packPower : NaN);
    const charging = state.values['charging/is_charging'] === true || Number(state.values['charging/is_charging']) === 1;
    const regenerating = state.values['bms/is_regenerating'] === true || Number(state.values['bms/is_regenerating']) === 1 || powerW < -100;
    const discharging = state.values['bms/is_discharging'] === true || Number(state.values['bms/is_discharging']) === 1 || powerW > 100;
    if (Number.isFinite(powerW)) {
      const displayedPowerW = charging ? Math.abs(powerW) : powerW;
      setText('power', `${fmtNum(displayedPowerW / 1000, 2)} kW`);
    }
    const chargingPowerMain = document.getElementById('charging-power-main');
    if (chargingPowerMain) {
      chargingPowerMain.hidden = !(charging && Number.isFinite(powerW));
      if (!chargingPowerMain.hidden) chargingPowerMain.textContent = `${fmtNum(Math.abs(powerW) / 1000, 2)} kW`;
    }
    setText('power-label', charging ? 'Ladeleistung' : 'Fahrzeugleistung');
    const flow = charging ? 'Laden' : regenerating ? 'Rekuperation' : discharging ? 'Verbrauch' : 'Bereit';
    setText('power-flow', flow);
    setText('mobile-power-flow', flow);
    setText('mobile-vehicle-power', Number.isFinite(powerW) ? `${fmtNum(Math.abs(powerW) / 1000, 2)} kW` : '-- kW');
    const speed = Number(state.values['display/speed_kmh'] ?? state.values['display/speed']);
    const moving = !charging && Number.isFinite(speed) && speed > 1;
    $('overview')?.querySelector('.overview-charging')?.classList.toggle('is-driving', moving);
    const powerKw = Number.isFinite(powerW) ? Math.abs(powerW) / 1000 : NaN;
    document.querySelectorAll('[data-power-meter]').forEach(meter => {
      const visible = Number.isFinite(powerKw) && (charging || moving);
      meter.hidden = !visible;
      if (!visible) return;
      const mode = charging ? 'charging' : regenerating ? 'regeneration' : 'consumption';
      const scaleMax = mode === 'charging' ? 3.5 : 20;
      const level = mode === 'charging'
        ? (powerKw <= 1.6 ? 'low' : powerKw <= 2.4 ? 'medium' : 'high')
        : mode === 'regeneration'
          ? (powerKw <= 5 ? 'low' : powerKw <= 10 ? 'medium' : 'high')
          : (powerKw <= 3 ? 'low' : powerKw <= 10 ? 'medium' : 'high');
      meter.dataset.mode = mode;
      meter.dataset.level = level;
      meter.setAttribute('aria-valuemax', String(scaleMax));
      meter.setAttribute('aria-valuenow', powerKw.toFixed(2));
      meter.querySelector('[data-power-meter-fill]')?.style.setProperty('--power-level', `${Math.min(100, powerKw / scaleMax * 100)}%`);
    });
    updatePowerFreshness();
  }
  function renderChargingState() {
    const charging = state.values['charging/is_charging'] === true || Number(state.values['charging/is_charging']) === 1;
    const plugged = state.values['charging/plugged'] === true || Number(state.values['charging/plugged']) === 1;
    const label = charging ? 'Lädt' : plugged ? 'Eingesteckt' : 'Nicht am Laden';
    setText('charging-main', label);
    setText('charging-card', label);
    updatePowerFreshness();
    renderAccessStatus();
  }
  function topicTrue(value) {
    return value === true || Number(value) === 1 || String(value).toLowerCase() === 'true';
  }
  function renderSupplyVoltage() {
    const voltage = Number(state.values['system/supply_voltage']);
    const receivedAt = parseTimestampMs(state.metadata['system/supply_voltage']?.receivedAt);
    const explicitValid = state.values['system/supply_voltage_valid'];
    const valid = explicitValid !== false && Number(explicitValid) !== 0 && receivedAt > 0 &&
      Number.isFinite(voltage) && voltage >= 6 && voltage <= 18;
    const sourceAge = Number(state.values['system/supply_voltage_source_age_s']);
    const measurementAt = valid
      ? Math.max(0, receivedAt - (Number.isFinite(sourceAge) && sourceAge > 0 ? sourceAge * 1000 : 0))
      : 0;
    const stale = valid && Date.now() - measurementAt > SUPPLY_STALE_MS;
    const undervoltage = valid && topicTrue(state.values['system/supply_undervoltage']);
    const overvoltage = valid && topicTrue(state.values['system/supply_overvoltage']);
    const alarm = undervoltage || overvoltage;
    const warning = valid && !alarm && (voltage < 12.2 || voltage > 14.2);
    setText('vehicle-supply-voltage', valid ? `${fmtNum(voltage, 2)} V` : '--');
    setText('vehicle-supply-status', valid
      ? translate(undervoltage ? 'Unterspannungsalarm' : overvoltage ? 'Überspannungsalarm' : warning ? 'GEL-Batterie prüfen' : 'Normal')
      : translate('Nicht verfügbar'));
    setText('vehicle-supply-updated', measurementAt
      ? window.MOTFreshness.status(measurementAt, SUPPLY_STALE_MS, {
        locale: activeLocale(),
        translate,
        absoluteAfterMs: SUPPLY_STALE_MS,
        fullYear: true
      })
      : translate('Stand: unbekannt'));
    const source = String(state.values['system/supply_voltage_source'] || '');
    const sourceLabel = source === 'bm2_ble'
      ? translate('BM2-Batteriemonitor')
      : source === 'adapter_adc'
        ? translate('Adaptermessung')
        : translate('nicht verfügbar');
    const ageLabel = Number.isFinite(sourceAge) && sourceAge > 0
      ? ` · ${Math.round(sourceAge)} s ${translate('Messalter')}` : '';
    const staleLabel = stale ? ` · ${translate('Letzter Wert')}` : '';
    setText('vehicle-supply-source', valid
      ? `${translate('Quelle')}: ${sourceLabel}${ageLabel}${staleLabel}`
      : `${translate('Quelle')}: ${translate('nicht verfügbar')}`);
    const temperature = Number(state.values['system/supply_temperature_c']);
    const temperatureReceivedAt = parseTimestampMs(
      state.metadata['system/supply_temperature_c']?.receivedAt);
    const temperatureSourceAge = Number(
      state.values['system/supply_temperature_source_age_s']);
    const temperatureMeasurementAt = temperatureReceivedAt > 0
      ? Math.max(0, temperatureReceivedAt -
          (Number.isFinite(temperatureSourceAge) && temperatureSourceAge > 0
            ? temperatureSourceAge * 1000 : 0))
      : 0;
    const temperatureValid = topicTrue(state.values['system/supply_temperature_valid']) &&
      Number.isFinite(temperature) && temperature >= -60 && temperature <= 100 &&
      temperatureMeasurementAt > 0 && Date.now() - temperatureMeasurementAt <= SUPPLY_STALE_MS &&
      !topicTrue(state.values['system/supply_temperature_stale']);
    setText('vehicle-supply-temperature', temperatureValid
      ? `${fmtNum(temperature, 1)} °C`
      : '--');
    const status = $('vehicle-supply-status');
    status?.classList.toggle('warning-text', warning);
    status?.classList.toggle('alarm-text', alarm);
    $('board-network')?.setAttribute('data-voltage-state', alarm ? 'alarm' : warning ? 'warning' : valid ? 'normal' : 'unknown');
    $('board-network')?.setAttribute('data-voltage-stale', stale ? 'true' : 'false');
  }
  function renderTyrePressure() {
    const tyres = [
      ['front-left', 'vehicle/tyre_pressure_front_left'],
      ['front-right', 'vehicle/tyre_pressure_front_right'],
      ['rear-left', 'vehicle/tyre_pressure_rear_left'],
      ['rear-right', 'vehicle/tyre_pressure_rear_right']
    ];
    tyres.forEach(([id, topic]) => {
      const pressure = Number(state.values[topic]);
      const validSignal = state.values[`${topic}_valid`];
      const valid = validSignal !== false && Number(validSignal) !== 0 &&
        Number.isFinite(pressure) && pressure >= 0.5 && pressure <= 5;
      const ageSeconds = Number(state.values[`${topic}_age_s`]);
      const stale = valid && (topicTrue(state.values[`${topic}_stale`]) ||
        (Number.isFinite(ageSeconds) && ageSeconds > 600));
      const alarm = valid && pressure <= 1.70;
      const warning = valid && pressure > 2.00;
      setText(`tyre-${id}`, valid ? `${fmtNum(pressure, 2)} bar` : '--');
      setText(`tyre-${id}-state`, valid
        ? stale
          ? `${translate('Letzter Wert')}${Number.isFinite(ageSeconds)
              ? ` · ${Math.max(10, Math.round(ageSeconds / 60))} min` : ''}`
          : translate(alarm ? 'Alarm' : warning ? 'Prüfen' : 'Normal')
        : translate('Nicht verfügbar'));
      const card = document.querySelector(`[data-tyre="${id}"]`);
      card?.setAttribute('data-pressure-state', alarm ? 'alarm' : warning ? 'warning' : valid ? 'normal' : 'unknown');
      card?.setAttribute('data-pressure-stale', stale ? 'true' : 'false');
    });
  }
  function renderAccessStatus() {
    const element = $('access-status');
    if (!element) return;
    const valid = topicTrue(state.values['access/central_lock_valid']);
    const locked = topicTrue(state.values['access/central_locked']);
    const doorOpen = topicTrue(state.values['access/door_open']);
    const plugged = topicTrue(state.values['charging/plugged']);
    const charging = topicTrue(state.values['charging/is_charging']);
    const speed = Number(state.values['display/speed_kmh'] ?? state.values['display/speed']);
    const stopped = !Number.isFinite(speed) || speed <= 1;
    let status = 'unknown';
    let label = 'Schlossstatus nicht verfügbar';
    let detail = 'Elektronischer Zentralverschluss · Display-CAN';
    let icon = '◇';
    if (doorOpen) {
      status = 'warning'; label = 'Tür offen'; detail = 'Fahrzeugzugang offen'; icon = '!';
    } else if (plugged || charging) {
      status = 'warning'; label = 'Schlossstatus nicht bestätigt';
      detail = 'Beim Laden kann der gemeldete Zustand stehen bleiben'; icon = '?';
    } else if (valid && locked) {
      status = 'locked'; label = 'Verriegelt'; detail = 'Elektronisch gemeldeter Zentralverschluss'; icon = '✓';
    } else if (valid) {
      status = stopped ? 'warning' : 'unlocked'; label = 'Entriegelt';
      detail = stopped ? 'Fahrzeug steht und ist elektronisch entriegelt' : 'Während der Fahrt normal'; icon = '○';
    }
    element.dataset.state = status;
    element.querySelector('.access-status-icon').textContent = icon;
    setText('access-status-label', translate(label));
    setText('access-status-detail', translate(detail));
  }
  function applyTopic(topic, payload, metadata = null) {
    const base = baseTopic() + '/';
    const key = topic.startsWith(base) ? topic.slice(base.length) : topic;
    const val = parsePayload(payload);
    state.values[key] = val;
    state.lastMessage = Date.now();
    if (metadata?.receivedAt) {
      state.metadata[key] = metadata;
    } else if (dataSourceCfg.type === 'legacy-mqtt') {
      // A direct legacy MQTT message is a newly received value. AWS REST and
      // WebSocket updates carry their authoritative backend receivedAt value.
      state.metadata[key] = { receivedAt: Date.now() };
    }
    switch (key) {
      case 'display/soc': renderResolvedSoc(); break;
      case 'display/speed_kmh': case 'display/speed': {
        const converted = state.unitSystem === 'uk' ? Number(val) * 0.621371192237334 : Number(val);
        setText('speed-main', fmtNum(converted, 0)); setText('speed-card', fmtNum(converted, 0));
        setText('speed-main-unit', state.unitSystem === 'uk' ? 'mph' : 'km/h');
        setText('speed-card-unit', state.unitSystem === 'uk' ? 'mph' : 'km/h');
        updateBmsPowerFlow(); renderAccessStatus(); break;
      }
      case 'display/odometer_km': case 'display/odo': setText('odo-main', formatDistance(val)); break;
      case 'display/estimated_range_km': case 'display/range': state.values.range = val; renderRangeForecast(); break;
      case 'charging/is_charging': renderChargingState(); updateBmsPowerFlow(); break;
      case 'charging/plugged': renderChargingState(); break;
      case 'access/central_lock_valid': case 'access/central_locked': case 'access/door_open': renderAccessStatus(); break;
      case 'charging/power_signed': case 'charging/power_display': {
        const p=Number(val)/10;
        const charging = state.values['charging/is_charging'] === true || Number(state.values['charging/is_charging']) === 1;
        const plugged = state.values['charging/plugged'] === true || Number(state.values['charging/plugged']) === 1;
        setText('power', `${fmtNum(charging ? Math.abs(p) : p,1)} kW`);
        if(p < -0.1 && !charging && !plugged) setText('charging-card','Rekuperation');
        break;
      }
      case 'bms/pack_voltage': setText('voltage', `${fmtNum(val,1)} V`); setText('charge-voltage', `${fmtNum(val,1)} V`); break;
      case 'bms/pack_current': setText('current', `${fmtNum(val,1)} A`); setText('charge-current', `${fmtNum(val,1)} A`); break;
      case 'bms/pack_power_w': case 'bms/vehicle_power_w': case 'bms/is_regenerating': case 'bms/is_discharging': updateBmsPowerFlow(); break;
      case 'bms/cell_min_mv': setText('cell-min', `${fmtNum(Number(val)/1000,3)} V`); break;
      case 'bms/cell_max_mv': setText('cell-max', `${fmtNum(Number(val)/1000,3)} V`); break;
      case 'bms/cell_delta_mv': setText('cell-delta', `${fmtNum(val,0)} mV`); break;
      case 'bms/soc_internal':
        setText('bms-soc-internal', `${fmtNum(val,0)}%`);
        $('bms-soc-internal-row')?.removeAttribute('hidden');
        $('bms-soc-details')?.removeAttribute('hidden');
        break;
      case 'bms/soc_display':
        setText('bms-soc-display', `${fmtNum(val,0)}%`);
        $('bms-soc-display-row')?.removeAttribute('hidden');
        $('bms-soc-details')?.removeAttribute('hidden');
        renderResolvedSoc();
        break;
      case 'bms/standard_soc':
        setText('bms-standard-soc', `${fmtNum(val,2)}%`);
        $('bms-standard-soc-row')?.removeAttribute('hidden');
        $('bms-soc-details')?.removeAttribute('hidden');
        renderResolvedSoc();
        break;
      case 'bms/soh_percent':
        setText('bms-soh', `${fmtNum(val,2)}%`);
        $('bms-soh-row')?.removeAttribute('hidden');
        $('bms-soc-details')?.removeAttribute('hidden');
        break;
      case 'system/firmware': case 'system/version': case 'system/firmware_version': setText('fw-version', val); break;
      case 'system/device_id': setText('device-id', val); break;
      case 'system/rssi': case 'system/wifi_rssi': setText('rssi', `${fmtNum(val,0)} dBm`); break;
      case 'system/ip_address':
        state.deviceIp = String(val || '--');
        updateDeviceInfo();
        break;
      case 'system/network_mode':
        state.networkMode = String(val || '--');
        updateDeviceInfo();
        break;
      case 'system/last_seen_utc':
      case 'time/utc':
        // Device heartbeat freshness belongs to the Cloud/device status. It must
        // not make retained OBD2 values appear current.
        break;
      case 'system/uptime': case 'system/uptime_sec': setText('uptime', uptime(val)); break;
      case 'system/supply_voltage': case 'system/supply_undervoltage': case 'system/supply_overvoltage':
      case 'system/supply_voltage_source': case 'system/supply_voltage_source_age_s':
      case 'system/supply_voltage_valid': case 'system/supply_voltage_stale': renderSupplyVoltage(); break;
      case 'system/supply_temperature_c': case 'system/supply_temperature_valid':
      case 'system/supply_temperature_stale': case 'system/supply_temperature_source':
      case 'system/supply_temperature_source_age_s': renderSupplyVoltage(); break;
      case 'vehicle/tyre_pressure_front_left': case 'vehicle/tyre_pressure_front_right':
      case 'vehicle/tyre_pressure_rear_left': case 'vehicle/tyre_pressure_rear_right':
      case 'vehicle/tyre_pressure_front_left_age_s': case 'vehicle/tyre_pressure_front_right_age_s':
      case 'vehicle/tyre_pressure_rear_left_age_s': case 'vehicle/tyre_pressure_rear_right_age_s':
      case 'vehicle/tyre_pressure_front_left_stale': case 'vehicle/tyre_pressure_front_right_stale':
      case 'vehicle/tyre_pressure_rear_left_stale': case 'vehicle/tyre_pressure_rear_right_stale':
      case 'vehicle/tyre_pressure_front_left_valid': case 'vehicle/tyre_pressure_front_right_valid':
      case 'vehicle/tyre_pressure_rear_left_valid': case 'vehicle/tyre_pressure_rear_right_valid':
      case 'vehicle/tyre_pressure_alarm': renderTyrePressure(); break;
      case 'vehicle/vcu_software_version': setText('vehicle-vcu-version', val || '--'); break;
      case 'vehicle/ipc_software_version': setText('vehicle-ipc-version', val || '--'); break;
      case 'vehicle/bdu_software_version': setText('vehicle-bdu-version', val || '--'); break;
      case 'location/latitude': case 'location/lat': case 'gps/latitude': case 'gps/lat': updateCoords('mqtt'); break;
      case 'location/longitude': case 'location/lon': case 'gps/longitude': case 'gps/lon': updateCoords('mqtt'); break;
      case 'location/altitude_m': renderLocationAltitude(); break;
    }
    if (OBD2_FRESHNESS_KEYS.includes(key)) updateObd2Freshness();
    if (ADAPTER_FRESHNESS_KEYS.includes(key)) updateAdapterFreshness();
    if (SOC_TOPIC_PRIORITY.includes(key)) updateSocFreshness();
    if (CHARGING_FRESHNESS_KEYS.includes(key) || POWER_FRESHNESS_KEYS.includes(key)) updatePowerFreshness();

    if (dataSourceCfg.type === 'legacy-mqtt') {
      window.MOTHistoryRecorder?.update(state.values, {
        vehicleId: state.selectedVehicleId || mqttCfg.vehicleId || 'pioneer'
      });
    }
  }

  function updateLocationMap(lat, lon) {
    const nLat = Number(lat);
    const nLon = Number(lon);
    if (!Number.isFinite(nLat) || !Number.isFinite(nLon)) return;

    const delta = 0.0032;
    const bbox = [
      (nLon - delta).toFixed(6),
      (nLat - delta).toFixed(6),
      (nLon + delta).toFixed(6),
      (nLat + delta).toFixed(6)
    ].join(',');

    const marker = `${nLat.toFixed(6)},${nLon.toFixed(6)}`;
    const iframe = $('location-map-frame');
    const link = $('location-map-link');

    const src = `https://www.openstreetmap.org/export/embed.html?bbox=${encodeURIComponent(bbox)}&layer=mapnik&marker=${encodeURIComponent(marker)}`;
    const href = `https://www.openstreetmap.org/?mlat=${nLat.toFixed(6)}&mlon=${nLon.toFixed(6)}#map=17/${nLat.toFixed(6)}/${nLon.toFixed(6)}`;

    if (iframe && iframe.src !== src) iframe.src = src;
    if (link) link.href = href;
  }

  const protectedMapInputQuery = window.matchMedia('(pointer: coarse), (hover: none)');

  function syncLocationMapInputMode() {
    const interaction = $('location-map-interaction');
    if (!interaction) return;
    interaction.classList.toggle('requires-activation', protectedMapInputQuery.matches);
    setLocationMapInteractive(false);
  }

  function setLocationMapInteractive(active) {
    const interaction = $('location-map-interaction');
    const button = $('location-map-activate');
    if (!interaction || !button) return;

    const enabled = Boolean(active && protectedMapInputQuery.matches);
    interaction.classList.toggle('is-interactive', enabled);
    button.setAttribute('aria-pressed', String(enabled));
    button.textContent = enabled ? 'Seitenscrollen' : 'Karte bedienen';
  }

  function initLocationMapInteraction() {
    const interaction = $('location-map-interaction');
    const button = $('location-map-activate');
    if (!interaction || !button) return;

    button.addEventListener('click', event => {
      event.preventDefault();
      event.stopPropagation();
      setLocationMapInteractive(!interaction.classList.contains('is-interactive'));
    });
    document.addEventListener('pointerdown', event => {
      if (interaction.classList.contains('is-interactive') && !interaction.contains(event.target)) {
        setLocationMapInteractive(false);
      }
    });
    if (typeof protectedMapInputQuery.addEventListener === 'function') {
      protectedMapInputQuery.addEventListener('change', syncLocationMapInputMode);
    } else {
      protectedMapInputQuery.addListener?.(syncLocationMapInputMode);
    }
    syncLocationMapInputMode();
  }

  function updateCoords(source = 'mqtt') {
    const lat = state.values['location/latitude'] ?? state.values['location/lat'] ?? state.values['gps/latitude'] ?? state.values['gps/lat'];
    const lon = state.values['location/longitude'] ?? state.values['location/lon'] ?? state.values['gps/longitude'] ?? state.values['gps/lon'];

    if (lat !== undefined && lon !== undefined) {
      renderLocationStatus(source);
      setText('location-coords', `${fmtCoord(lat, 'N', 'S')} · ${fmtCoord(lon, 'E', 'W')}`);
      updateLocationMap(lat, lon);
    }
  }

  function applyDefaultLocation() {
    const loc = vehicleCfg.defaultLocation || {};
    if (loc.enabled === false) return;
    const lat = Number(loc.latitude);
    const lon = Number(loc.longitude);
    if (!Number.isFinite(lat) || !Number.isFinite(lon)) return;

    state.values['location/latitude'] = lat;
    state.values['location/longitude'] = lon;
    updateCoords('default');
    setText('location-updated', 'Default Standort aus config.js');
  }
  function initBars() {
    const wrap = $('cell-bars'); if (!wrap) return;
    wrap.innerHTML = ''; for (let i=0;i<16;i++){ const b=document.createElement('span'); b.style.height = `${55 + (i%4)*4}%`; wrap.appendChild(b); }
  }
  function initStatic() {
    const img = vehicleCfg.image || 'img/microlino.jpeg';
    $('hero-image')?.setAttribute('src', img); $('brand-image')?.setAttribute('src', img);
    setText('vehicle-name', vehicleCfg.name || 'Microlino Pioneer'); setText('side-vehicle', mqttCfg.vehicleId || 'pioneer'); setText('side-topic', `${baseTopic()}/#`);
    initBars(); initLocationMapInteraction(); setSoc(NaN); applyDefaultLocation(); updateDeviceInfo(); updateVehicleStatus();
  }



function resetDashboardForVehicle(vehicleId) {
  state.values = {};
  state.metadata = {};
  state.lastMessage = 0;
  state.networkMode = '--';
  state.deviceIp = '--';
  state.adapterLastSeenMs = 0;
  state.vehicleLastSeenMs = 0;
  state.vehicleLastSeenSource = '';
  state.rangeForecast = null;
  state.rangeForecastVehicleId = null;
  state.rangeForecastLoadingVehicleId = null;
  state.rangeForecastRequest += 1;
  state.efficiencyComparison = null;
  state.efficiencyComparisonVehicleId = null;
  state.efficiencyComparisonRequest += 1;
  state.lastCharge = null;
  state.driveSinceCharge = null;
  state.driveSinceTripReset = null;
  state.lastChargeVehicleId = null;
  state.lastChargeRequest += 1;
  state.rangeKmAt100 = Number(vehicleCfg.defaultRangeKmAt100 || 140);
  state.rangeReserveSoc = 0;
  state.unitSystem = 'metric';
  window.MOTUnitSystem = 'metric';

  setText('side-vehicle', vehicleId || '--');
  setText('side-topic', vehicleId ? `${baseTopic(vehicleId)}/#` : '--');

  setText('soc-main', '--');
  setText('soc-battery', '--');
  $('soc-ring')?.style.setProperty('--p', 0);
  $('soc-ring-2')?.style.setProperty('--p', 0);
  setText('speed-main', '--');
  setText('speed-card', '--');
  setText('odo-main', '-- km');
  setText('range-main', '-- km');
  setText('range-reserve-label', 'bis 0 %');
  setText('range-zero-main', '-- km');
  setText('range-method-main', `Nach SoC · Basis ${Number(vehicleCfg.defaultRangeKmAt100 || 140)} km`);
  setText('range-method-reserve', '');
  setText('range-forecast-main', '-- km');
  setText('range-forecast-basis', 'Noch keine ausreichende Fahrhistorie');
  setText('range-soc-comparison', 'Nach SoC: -- km');
  setText('trip', '-- km');
  setText('consumption', '--');
  setText('drive-time', '--');
  setText('vehicle-supply-voltage', '--');
  setText('vehicle-supply-temperature', '--');
  setText('vehicle-supply-status', '--');
  setText('vehicle-supply-updated', 'Stand: unbekannt');
  setText('vehicle-vcu-version', '--');
  setText('vehicle-ipc-version', '--');
  setText('vehicle-bdu-version', '--');
  $('vehicle-supply-status')?.classList.remove('warning-text');
  $('efficiency-comparison')?.setAttribute('hidden', '');

  setText('charging-main', 'Keine Daten');
  setText('charging-card', 'Keine Daten');
  setText('mobile-power-flow', '--');
  setText('mobile-vehicle-power', '-- kW');
  $('overview')?.querySelector('.overview-charging')?.classList.remove('is-driving');
  $('overview')?.querySelector('.overview-charging')?.classList.remove('is-data-stale');
  const powerUpdated = $('power-updated');
  if (powerUpdated) {
    powerUpdated.hidden = true;
    powerUpdated.textContent = '';
  }
  setText('power', '-- kW');
  setText('voltage', '-- V');
  setText('charge-voltage', '-- V');
  setText('current', '-- A');
  setText('charge-current', '-- A');
  setText('charge-energy', '-- kWh');
  setText('charge-energy-detail', 'Noch keine abgeschlossene Ladung');
  $('bms-soc-details')?.setAttribute('hidden', '');
  for (const id of ['bms-soc-internal-row', 'bms-soc-display-row', 'bms-standard-soc-row', 'bms-soh-row']) {
    $(id)?.setAttribute('hidden', '');
  }

  setText('fw-version', '--');
  setText('device-id', '--');
  setText('rssi', '-- dBm');
  setText('uptime', '--');

  setText('location-title', 'Kein Standort');
  setText('location-coords', '--');
  setText('location-updated', 'Noch keine Standortdaten');

  const mapFrame = $('location-map-frame');
  if (mapFrame) mapFrame.removeAttribute('src');
  const mapLink = $('location-map-link');
  if (mapLink) mapLink.removeAttribute('href');
  setLocationMapInteractive(false);

  updateDeviceInfo();
  updateVehicleStatus();
}


function updateVehicleSelector(vehicles) {
  state.availableVehicles = Array.isArray(vehicles) ? vehicles : [];
  const wrap = $('vehicle-selector-wrap');
  const select = $('vehicle-selector');
  if (!wrap || !select) return;

  select.innerHTML = '';
  state.availableVehicles.forEach(vehicle => {
    const option = document.createElement('option');
    option.value = vehicle.vehicleId;
    const status = vehicle.online === true
      ? 'online'
      : (vehicle.online === false ? 'offline' : '');
    option.textContent = status
      ? `${vehicle.vehicleId} · ${status}`
      : vehicle.vehicleId;
    select.appendChild(option);
  });

  if (!state.availableVehicles.some(v => v.vehicleId === state.selectedVehicleId)
      && state.availableVehicles.length) {
    state.selectedVehicleId = state.availableVehicles[0].vehicleId;
  }

  select.value = state.selectedVehicleId;
  wrap.hidden = state.availableVehicles.length <= 1;
}

async function selectVehicle(vehicleId) {
  if (!vehicleId) return;
  state.portal?.setVehicle(vehicleId);
  if (vehicleId === state.selectedVehicleId) return;

  state.selectedVehicleId = vehicleId;
  resetDashboardForVehicle(vehicleId);
  updateVehicleSelector(state.availableVehicles);

  if (state.dataProvider?.selectVehicle) {
    await state.dataProvider.selectVehicle(vehicleId);
  }
  await loadNotificationPreferences(true);
  await refreshAbrpManualSocAccess(true);
  loadRangeForecast().catch(error => console.warn('Range forecast failed:', error));
  loadEfficiencyComparison().catch(error => console.warn('Efficiency comparison failed:', error));
  loadLastCharge().catch(error => console.warn('Last charge failed:', error));
  window.MOTHistoryChart?.render?.();
}

async function refreshAbrpManualSocAccess(force = false) {
  const configuredVehicles = Array.isArray(cfg.awsBackend?.abrpManualSocVehicleIds)
    ? cfg.awsBackend.abrpManualSocVehicleIds.map(String) : [];
  const configured = configuredVehicles.includes(String(state.selectedVehicleId || ''));
  document.querySelectorAll('[data-abrp-soc-nav]').forEach(link => {
    link.hidden = !configured;
  });
  if (!configured || !state.dataProvider?.getAbrpManualSoc
      || !auth?.isAuthenticated() || !state.selectedVehicleId) return;
  const now = Date.now();
  if (!force && state.abrpManualSocVehicleId === state.selectedVehicleId
      && now - state.abrpManualSocCheckedAt < 300000) return;
  state.abrpManualSocVehicleId = state.selectedVehicleId;
  state.abrpManualSocCheckedAt = now;
  try {
    const status = await state.dataProvider.getAbrpManualSoc();
    document.querySelectorAll('[data-abrp-soc-nav]').forEach(link => {
      link.hidden = status?.enabled !== true;
    });
  } catch (error) {
    if ([403, 404].includes(error?.status)) {
      document.querySelectorAll('[data-abrp-soc-nav]').forEach(link => { link.hidden = true; });
    } else {
      console.warn('ABRP manual SOC status failed:', error);
    }
  }
}

function renderNotificationPreferences(preferences = null, message = '') {
  const panel = $('settings');
  const supported = Boolean(state.dataProvider?.getNotificationPreferences && auth?.isAuthenticated());
  if (preferences) {
    state.rangeKmAt100 = Number(preferences.rangeKmAt100 || vehicleCfg.defaultRangeKmAt100 || 140);
    state.rangeReserveSoc = Number(preferences.rangeReserveSoc || 0);
    state.unitSystem = units()?.normalize(preferences.unitSystem) || 'metric';
    window.MOTUnitSystem = state.unitSystem;
    renderRangeForecast();
    renderEfficiencyComparison();
    renderDriveSinceCharge();
    const currentSpeed = Number(state.values['display/speed_kmh'] ?? state.values['display/speed']);
    const displayedSpeed = state.unitSystem === 'uk' ? currentSpeed * 0.621371192237334 : currentSpeed;
    setText('speed-main', Number.isFinite(displayedSpeed) ? fmtNum(displayedSpeed, 0) : '--');
    setText('speed-card', Number.isFinite(displayedSpeed) ? fmtNum(displayedSpeed, 0) : '--');
    setText('speed-main-unit', state.unitSystem === 'uk' ? 'mph' : 'km/h');
    setText('speed-card-unit', state.unitSystem === 'uk' ? 'mph' : 'km/h');
    const odometer = Number(state.values['display/odometer_km'] ?? state.values['display/odo']);
    setText('odo-main', formatDistance(odometer));
    window.MOTHistoryChart?.render?.();
  }
  if (!panel) return;
  panel.hidden = !supported || !state.selectedVehicleId;
  if (panel.hidden) return;
  $('notification-vehicle').textContent = state.selectedVehicleId;
  if (preferences) {
    state.notificationReadOnly = preferences.readOnly === true;
    $('notification-enabled').checked = preferences.enabled === true;
    $('notification-threshold').value = Number(preferences.threshold || 80);
    $('notification-email-enabled').checked = preferences.emailEnabled === true;
    $('notification-journey-email-enabled').checked = preferences.journeyEmailEnabled === true;
    $('notification-charging-summary-email-enabled').checked = preferences.chargingSummaryEmailEnabled === true;
    $('notification-daily-summary-email-enabled').checked = preferences.dailySummaryEmailEnabled === true;
    $('notification-charging-stop-email-enabled').checked = preferences.chargingStopEmailEnabled === true;
    $('notification-charging-stop-threshold').value = Number(preferences.chargingStopThreshold || 80);
    $('range-km-at-100').value = state.rangeKmAt100;
    $('range-reserve-soc').value = state.rangeReserveSoc;
    $('notification-email').value = preferences.email || '';
    $('notification-email-state').textContent = preferences.emailConfirmed
      ? 'E-Mail-Adresse bestätigt'
      : (preferences.emailEnabled ? 'Bestätigung ausstehend' : 'E-Mail deaktiviert');
    $('notification-email').dataset.confirmedEmail = preferences.emailConfirmed === true
      ? String(preferences.email || '').trim().toLowerCase()
      : '';
    $('notification-sms-enabled').checked = preferences.smsEnabled === true;
    updateEmailConfirmationHelp();
  }
  const disabled = state.notificationBusy || state.notificationReadOnly;
  ['notification-enabled', 'notification-threshold', 'notification-email-enabled',
    'notification-journey-email-enabled', 'notification-charging-summary-email-enabled',
    'notification-daily-summary-email-enabled', 'notification-charging-stop-email-enabled',
    'notification-charging-stop-threshold', 'notification-email', 'notification-sms-phone',
    'range-km-at-100', 'range-reserve-soc', 'notification-save'
  ].forEach(id => { if ($(id)) $(id).disabled = disabled; });
  renderSmsNotificationStatus();
  $('notification-status').textContent = state.notificationReadOnly
    ? 'Demo-Zugang: Benachrichtigungen sind deaktiviert.'
    : message;
}

function renderSmsNotificationStatus() {
  const status = state.smsNotificationStatus;
  const readOnly = state.notificationReadOnly;
  const busy = state.notificationBusy;
  if (!status) {
    $('notification-sms-state').textContent = state.smsNotificationError
      ? 'SMS-Status vorübergehend nicht verfügbar.'
      : 'Mobilnummer noch nicht bestätigt.';
  } else {
    if (status.phoneE164 && !$('notification-sms-phone').value) {
      $('notification-sms-phone').value = status.phoneE164;
    }
    const label = status.verificationStatus !== 'VERIFIED'
      ? (status.verificationStatus === 'PENDING'
        ? 'Bestätigungscode ausstehend.'
        : 'Mobilnummer noch nicht bestätigt.')
      : (status.smsApproved
        ? 'Mobilnummer bestätigt und administrativ freigegeben.'
        : 'Mobilnummer bestätigt; administrative Freigabe ausstehend.');
    $('notification-sms-state').textContent = label;
    $('notification-sms-enabled').checked = status.smsEnabled === true;
  }
  const verified = status?.verificationStatus === 'VERIFIED';
  const phoneUnchanged = String($('notification-sms-phone').value || '').trim()
    === String(status?.phoneE164 || '');
  $('notification-sms-request').disabled = busy || readOnly;
  $('notification-sms-confirm').disabled = busy || readOnly || status?.verificationStatus !== 'PENDING';
  $('notification-sms-code').disabled = busy || readOnly || status?.verificationStatus !== 'PENDING';
  $('notification-sms-confirmation-fields').hidden = status?.verificationStatus !== 'PENDING';
  $('notification-sms-enabled').disabled = busy || readOnly || status?.smsReady !== true || !phoneUnchanged;
  if (!verified || !phoneUnchanged) $('notification-sms-enabled').checked = false;
}

function updateEmailConfirmationHelp() {
  const email = $('notification-email');
  const help = $('notification-email-confirmation-help');
  if (!email || !help) return;
  const confirmedEmail = email.dataset.confirmedEmail || '';
  const currentEmail = String(email.value || '').trim().toLowerCase();
  const stillConfirmed = Boolean(confirmedEmail) && currentEmail === confirmedEmail;
  help.hidden = stillConfirmed;
  if (confirmedEmail && !stillConfirmed) {
    $('notification-email-state').textContent = 'Neue E-Mail-Adresse muss bestätigt werden';
  }
}

async function loadNotificationPreferences(force = false) {
  if (!state.dataProvider?.getNotificationPreferences || !state.selectedVehicleId) return;
  if (!force && state.notificationVehicleId === state.selectedVehicleId) return;
  if (!$('settings')) {
    try {
      const preferences = await state.dataProvider.getNotificationPreferences();
      state.notificationVehicleId = state.selectedVehicleId;
      renderNotificationPreferences(preferences);
    } catch (error) {
      console.error('Range settings failed:', error);
    }
    return;
  }
  state.notificationBusy = true;
  state.smsNotificationStatus = null;
  state.smsNotificationError = '';
  renderNotificationPreferences(null, 'Einstellungen werden geladen…');
  const [preferencesResult, smsResult] = await Promise.allSettled([
    state.dataProvider.getNotificationPreferences(),
    state.dataProvider.getSmsNotificationStatus?.() || Promise.resolve(null)
  ]);
  const preferences = preferencesResult.status === 'fulfilled' ? preferencesResult.value : null;
  if (smsResult.status === 'fulfilled') {
    state.smsNotificationStatus = smsResult.value;
  } else {
    state.smsNotificationError = smsResult.reason?.message || 'SMS-Status nicht verfügbar';
  }
  if (preferences || state.smsNotificationStatus) state.notificationVehicleId = state.selectedVehicleId;
  state.notificationBusy = false;
  const partialFailure = preferencesResult.status === 'rejected' || smsResult.status === 'rejected';
  renderNotificationPreferences(
    preferences,
    partialFailure ? 'Ein Teil der Einstellungen ist vorübergehend nicht verfügbar.' : ''
  );
}

async function saveNotificationPreferences(event) {
  event.preventDefault();
  if (state.notificationBusy || state.notificationReadOnly || !state.dataProvider?.saveNotificationPreferences) return;
  if ($('notification-journey-email-enabled').checked && !$('notification-email-enabled').checked) {
    renderNotificationPreferences(null, 'Für Fahrtzusammenfassungen zuerst den E-Mail-Kanal aktivieren.');
    return;
  }
  if ($('notification-charging-stop-email-enabled').checked && !$('notification-email-enabled').checked) {
    renderNotificationPreferences(null, 'Für Ladestopp-Meldungen zuerst den E-Mail-Kanal aktivieren.');
    return;
  }
  if ($('notification-charging-summary-email-enabled').checked && !$('notification-email-enabled').checked) {
    renderNotificationPreferences(null, 'Für Ladezusammenfassungen zuerst den E-Mail-Kanal aktivieren.');
    return;
  }
  if ($('notification-daily-summary-email-enabled').checked && !$('notification-email-enabled').checked) {
    renderNotificationPreferences(null, 'Für Tagesübersichten zuerst den E-Mail-Kanal aktivieren.');
    return;
  }
  const requestedPreferences = {
    enabled: $('notification-enabled').checked,
    threshold: Number($('notification-threshold').value),
    emailEnabled: $('notification-email-enabled').checked,
    journeyEmailEnabled: $('notification-journey-email-enabled').checked,
    chargingSummaryEmailEnabled: $('notification-charging-summary-email-enabled').checked,
    dailySummaryEmailEnabled: $('notification-daily-summary-email-enabled').checked,
    chargingStopEmailEnabled: $('notification-charging-stop-email-enabled').checked,
    chargingStopThreshold: Number($('notification-charging-stop-threshold').value),
    rangeKmAt100: Number($('range-km-at-100').value),
    rangeReserveSoc: Number($('range-reserve-soc').value),
    email: String($('notification-email').value || '').trim(),
    phoneE164: String($('notification-sms-phone').value || '').trim(),
    smsEnabled: $('notification-sms-enabled').checked
  };
  state.notificationBusy = true;
  renderNotificationPreferences(null, 'Wird gespeichert…');
  try {
    const responsePreferences = await state.dataProvider.saveNotificationPreferences(requestedPreferences);
    const preferences = {
      ...requestedPreferences,
      ...responsePreferences,
      rangeKmAt100: responsePreferences?.rangeKmAt100 ?? requestedPreferences.rangeKmAt100,
      rangeReserveSoc: responsePreferences?.rangeReserveSoc ?? requestedPreferences.rangeReserveSoc
    };
    if (state.smsNotificationStatus) {
      state.smsNotificationStatus.smsEnabled = preferences.smsEnabled === true;
    }
    state.notificationBusy = false;
    renderNotificationPreferences(preferences, 'Gespeichert');
  } catch (error) {
    state.notificationBusy = false;
    renderNotificationPreferences(null, error?.message || 'Speichern fehlgeschlagen');
  }
}

async function requestSmsVerification() {
  if (state.notificationBusy || state.notificationReadOnly || !state.dataProvider?.requestSmsVerification) return;
  state.notificationBusy = true;
  renderNotificationPreferences(null, 'Bestätigungscode wird angefordert…');
  try {
    state.smsNotificationStatus = await state.dataProvider.requestSmsVerification(
      String($('notification-sms-phone').value || '').trim()
    );
    state.notificationBusy = false;
    renderNotificationPreferences(null, state.smsNotificationStatus.verificationStatus === 'VERIFIED'
      ? 'Bereits bestätigte Mobilnummer übernommen.'
      : 'Bestätigungscode gesendet.');
  } catch (error) {
    state.notificationBusy = false;
    renderNotificationPreferences(null, error?.status === 429
      ? 'Bitte mindestens 60 Sekunden bis zum nächsten Code warten.'
      : (error?.message || 'Bestätigungscode konnte nicht gesendet werden.'));
  }
}

async function confirmSmsVerification() {
  if (state.notificationBusy || state.notificationReadOnly || !state.dataProvider?.confirmSmsVerification) return;
  state.notificationBusy = true;
  renderNotificationPreferences(null, 'Code wird geprüft…');
  try {
    state.smsNotificationStatus = await state.dataProvider.confirmSmsVerification(
      String($('notification-sms-code').value || '').trim()
    );
    $('notification-sms-code').value = '';
    state.notificationBusy = false;
    renderNotificationPreferences(null, 'Mobilnummer bestätigt.');
  } catch (error) {
    state.notificationBusy = false;
    renderNotificationPreferences(null, error?.message || 'Code konnte nicht bestätigt werden.');
  }
}

function startDataProvider() {
  const registry = window.MOTDataProviders;
  if (!registry) {
    setOnline(false, 'Data Provider Registry fehlt');
    return;
  }

  const type = dataSourceCfg.type || 'legacy-mqtt';
  let providerConfig;

  if (type === 'legacy-mqtt') {
    providerConfig = mqttCfg;
  } else if (type === 'aws-backend') {
    providerConfig = {
      ...(cfg.awsBackend || {}),
      vehicleId: mqttCfg.vehicleId || 'pioneer',
      topicPrefix: mqttCfg.topicPrefix || 'mot',
      getAccessToken: auth?.getAccessToken,
      onUnauthorized: () => {
        renderAuthState('Sitzung abgelaufen – erneut anmelden');
      }
    };
  } else {
    setOnline(false, `Unbekannte Datenquelle: ${type}`);
    return;
  }

  try {
    const provider = registry.create(type, { config: providerConfig });
    state.dataProvider = provider;
    window.MOTHistorySource = {
      getHistory: hours => provider.getHistory?.(hours),
      getVehicleId: () => state.selectedVehicleId
    };

    provider.start({
      onConnection: (ok, detail) => setOnline(ok, detail),
      onLiveConnection: status => setLiveStatus(status),
      onLiveMessage: message => console.debug('MOT live control message:', message),
      onMessage: (topic, payload, metadata) => applyTopic(topic, payload, metadata),
      onVehicles: vehicles => {
        const previous = state.selectedVehicleId;
        updateVehicleSelector(vehicles);
        const providerSelected = provider.getSelectedVehicleId?.();
        const selected = state.portal?.resolveVehicle(vehicles, providerSelected || state.selectedVehicleId)
          || providerSelected;

        if (selected) {
          state.selectedVehicleId = selected;
          state.portal?.setVehicle(selected);
          updateVehicleSelector(vehicles);
          refreshAbrpManualSocAccess(true).catch(error => {
            console.warn('ABRP manual SOC access failed:', error);
          });

          if (selected !== providerSelected) {
            provider.selectVehicle?.(selected).catch(error => console.warn('Vehicle selection failed:', error));
          }

          if (selected !== previous) {
            resetDashboardForVehicle(selected);
            window.MOTHistoryChart?.render?.();
          }
          loadRangeForecast().catch(error => console.warn('Range forecast failed:', error));
          loadEfficiencyComparison().catch(error => console.warn('Efficiency comparison failed:', error));
          loadLastCharge().catch(error => console.warn('Last charge failed:', error));
        }
        loadNotificationPreferences().catch(error => console.error('Notification settings failed:', error));
      },
      onOnboardingRequired: required => renderOnboarding(required),
      onSnapshot: snapshot => {
        if (snapshot?.vehicleId) {
          state.selectedVehicleId = snapshot.vehicleId;
          state.portal?.setVehicle(snapshot.vehicleId);
        }
        state.metadata = snapshot?.metadata || {};
        updateObd2Freshness();
        updateSocFreshness();
        updatePowerFreshness();
        updateCoords('mqtt');
        renderLocationAltitude();
        refreshAbrpManualSocAccess().catch(error => console.warn('ABRP manual SOC access failed:', error));
      },
      onError: error => console.error('MOT data provider error:', error)
    });

    console.info('MOT provider details:', provider.describe?.());
    console.info('MOT provider capabilities:', registry.capabilities?.(type));
    if (auth) console.info('MOT auth details:', auth.describe?.());
  } catch (error) {
    console.error(error);
    setOnline(false, error?.message || 'Datenquelle konnte nicht gestartet werden');
  }
}

  $('vehicle-selector')?.addEventListener('change', event => {
    selectVehicle(event.target.value);
  });
  $('auth-login')?.addEventListener('click', beginLogin);
  $('auth-logout')?.addEventListener('click', beginLogout);
  $('vehicle-add')?.addEventListener('click', toggleOnboarding);
  $('onboarding-form')?.addEventListener('submit', submitOnboarding);
  $('firmware-connect')?.addEventListener('click', connectFirmwareAdapter);
  $('firmware-confirm')?.addEventListener('change', updateFirmwareConfirmation);
  $('firmware-flash')?.addEventListener('click', flashFirmware);
  $('password-recovery-confirm')?.addEventListener('change', () => renderPasswordRecoveryAccess());
  $('password-recovery-start')?.addEventListener('click', recoverLocalPassword);
  $('password-recovery-clear')?.addEventListener('click', clearRecoveredPassword);
  $('usb-diagnostics-start')?.addEventListener('click', runUsbDiagnostics);
  $('usb-diagnostics-copy')?.addEventListener('click', copyUsbDiagnostics);
  $('notification-form')?.addEventListener('submit', saveNotificationPreferences);
  $('notification-email')?.addEventListener('input', updateEmailConfirmationHelp);
  $('notification-sms-request')?.addEventListener('click', requestSmsVerification);
  $('notification-sms-confirm')?.addEventListener('click', confirmSmsVerification);
  $('notification-sms-phone')?.addEventListener('input', () => {
    const changed = String($('notification-sms-phone').value || '').trim()
      !== String(state.smsNotificationStatus?.phoneE164 || '');
    if (changed) $('notification-sms-enabled').checked = false;
    renderSmsNotificationStatus();
  });
  async function bootstrap() {
    initStatic();
    resetDashboardForVehicle(state.selectedVehicleId);
    updateVehicleSelector([]);
    const authenticationCallback = new URLSearchParams(window.location.search).has('code');

    if (auth) {
      renderAuthState('Sitzung wird geprüft…');
      try {
        await auth.restoreSession();
      } catch (error) {
        console.error('MOT authentication callback failed:', error);
        renderAuthState(error.message || 'Anmeldung fehlgeschlagen');
        setOnline(false, 'Anmeldung fehlgeschlagen');
        return;
      }
      renderAuthState();
      if (!auth.isAuthenticated()) {
        setOnline(false, 'Anmeldung erforderlich');
        return;
      }
    }
    state.portal = await window.MOTPortalState?.create?.(auth);
    if (auth && state.portal?.resumeFromMain({ afterLogin: authenticationCallback })) return;
    state.portal?.rememberScreen('main');
    state.portal?.updateLinks(state.selectedVehicleId);
    state.layout = window.MOTDashboardLayout?.create?.({
      portal: state.portal,
      page: 'main',
      breakpoint: 900,
      toolbarParent: '.main',
      containers: [
        { id: 'primary', selector: '.hero-metrics', orderBase: { mobile: 19, desktop: 0 } },
        { id: 'details', selector: '.grid', orderBase: { mobile: 49, desktop: 0 } },
        { id: 'history', selector: '.history-split' }
      ]
    });
    setLiveStatus({ state: 'connecting', detail: 'WebSocket wird initialisiert' });
    startDataProvider();
    window.setInterval(() => loadLastCharge().catch(error => console.warn('Last charge refresh failed:', error)), 60000);
    window.setInterval(() => refreshAbrpManualSocAccess().catch(error => console.warn('ABRP manual SOC access refresh failed:', error)), 300000);
    await Promise.all([loadFirmwareAccess(), loadPasswordRecoveryAccess(), loadUsbDiagnosticsAccess()]);
  }

  bootstrap().catch(error => {
    console.error('MOT dashboard bootstrap failed:', error);
    setOnline(false, error?.message || 'Dashboard konnte nicht gestartet werden');
  });
})();


window.addEventListener('DOMContentLoaded', () => {
  window.MOTHistoryChart?.init();
});
