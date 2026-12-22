(function () {
  const cfg = window.MOT_CONFIG || {};
  const auth = window.MOTAuth?.create({ config: cfg.auth || {} });
  const $ = id => document.getElementById(id);
  const state = {
    provider: null,
    vehicles: [],
    vehicleId: null,
    portal: null,
    busy: false,
    readOnly: false,
    smsStatus: null,
    smsError: ''
  };

  function showAccess(mode, message = '') {
    const authorized = mode === 'authorized';
    $('settings').hidden = !authorized;
    $('adapter-information').hidden = !authorized;
    $('settings-denied').hidden = authorized;
    $('settings-login').hidden = mode !== 'signed-out';
    $('settings-logout').hidden = mode === 'signed-out';
    $('settings-auth-status').textContent = authorized ? 'Angemeldet'
      : (mode === 'signed-out' ? 'Nicht angemeldet' : 'Einstellungen nicht verfügbar');
    document.querySelectorAll('[data-admin-nav]').forEach(link => {
      link.hidden = !(authorized && auth?.hasGroup?.('mot-beta-admins'));
    });
    if (message) $('settings-denied-message').textContent = message;
  }

  function snapshotValue(snapshot, key) {
    const value = snapshot?.values?.[key];
    if (value === null || value === undefined || String(value).trim() === '') return '--';
    return String(value);
  }

  function snapshotBoolean(snapshot, key) {
    const value = snapshot?.values?.[key];
    return value === true || value === 1 || String(value).toLowerCase() === 'true';
  }

  function supplyVoltage(snapshot) {
    const value = Number(snapshot?.values?.['system/supply_voltage']);
    return Number.isFinite(value) && value >= 6 && value <= 18
      ? `${value.toLocaleString(undefined, { minimumFractionDigits: 2, maximumFractionDigits: 2 })} V`
      : '--';
  }

  function renderAdapterInformation(snapshot = null, message = '') {
    $('adapter-device-id').textContent = snapshotValue(snapshot, 'system/device_id');
    $('adapter-board').textContent = snapshotValue(snapshot, 'system/board');
    $('adapter-firmware').textContent = snapshotValue(snapshot, 'system/firmware_version');
    $('display-target').textContent = snapshotValue(snapshot, 'system/display_target');
    $('display-firmware').textContent = snapshotValue(snapshot, 'system/display_firmware_version');
    $('adapter-can1').textContent = snapshotValue(snapshot, 'system/can1_profile');
    $('adapter-can2').textContent = snapshotValue(snapshot, 'system/can2_profile');
    $('adapter-ip-address').textContent = snapshotValue(snapshot, 'system/ip_address');
    $('adapter-supply-voltage').textContent = supplyVoltage(snapshot);
    const hasSupply = supplyVoltage(snapshot) !== '--';
    $('adapter-supply-status').textContent = hasSupply
      ? (snapshotBoolean(snapshot, 'system/supply_undervoltage') ? 'Unterspannung' : 'Normal')
      : '--';
    $('adapter-supply-status').classList.toggle(
      'warning-text', hasSupply && snapshotBoolean(snapshot, 'system/supply_undervoltage')
    );
    $('adapter-information-status').textContent = message;
  }

  async function loadAdapterInformation() {
    if (!state.provider || !state.vehicleId) return;
    renderAdapterInformation(null, 'Adapterinformationen werden geladen…');
    try {
      const snapshot = await state.provider.getSnapshot();
      if (snapshot?.vehicleId && snapshot.vehicleId !== state.vehicleId) return;
      renderAdapterInformation(snapshot);
    } catch (error) {
      renderAdapterInformation(null, error.message || 'Adapterinformationen konnten nicht geladen werden.');
    }
  }

  function setBusy(value) {
    state.busy = Boolean(value);
    renderControls();
  }

  function renderControls() {
    const disabled = state.busy || state.readOnly;
    [
      'notification-enabled', 'notification-threshold', 'notification-email-enabled',
      'notification-journey-email-enabled', 'notification-charging-summary-email-enabled',
      'notification-daily-summary-email-enabled', 'notification-charging-stop-email-enabled',
      'notification-supply-email-enabled', 'notification-supply-sms-enabled', 'notification-door-open-enabled',
      'notification-charging-stop-threshold', 'notification-email', 'notification-sms-phone',
      'notification-language', 'unit-system',
      'range-km-at-100', 'range-reserve-soc', 'notification-save'
    ].forEach(id => { if ($(id)) $(id).disabled = disabled; });
    $('settings-vehicle').disabled = state.busy;
    renderSmsStatus();
  }

  function updateEmailConfirmationHelp() {
    const email = $('notification-email');
    const help = $('notification-email-confirmation-help');
    const confirmedEmail = email.dataset.confirmedEmail || '';
    const currentEmail = String(email.value || '').trim().toLowerCase();
    const stillConfirmed = Boolean(confirmedEmail) && currentEmail === confirmedEmail;
    help.hidden = stillConfirmed;
    if (confirmedEmail && !stillConfirmed) {
      $('notification-email-state').textContent = 'Neue E-Mail-Adresse muss bestätigt werden';
    }
  }

  function renderSmsStatus() {
    const status = state.smsStatus;
    const phone = $('notification-sms-phone');
    if (!status) {
      $('notification-sms-state').textContent = state.smsError
        ? 'SMS-Status vorübergehend nicht verfügbar.'
        : 'Mobilnummer noch nicht bestätigt.';
    } else {
      if (status.phoneE164 && !phone.value) phone.value = status.phoneE164;
      $('notification-sms-state').textContent = status.verificationStatus !== 'VERIFIED'
        ? (status.verificationStatus === 'PENDING' ? 'Bestätigungscode ausstehend.' : 'Mobilnummer noch nicht bestätigt.')
        : (status.smsApproved
          ? 'Mobilnummer bestätigt und administrativ freigegeben.'
          : 'Mobilnummer bestätigt; administrative Freigabe ausstehend.');
      $('notification-sms-enabled').checked = status.smsEnabled === true;
    }
    const phoneUnchanged = String(phone.value || '').trim() === String(status?.phoneE164 || '');
    const locked = state.busy || state.readOnly;
    $('notification-sms-request').disabled = locked;
    $('notification-sms-confirm').disabled = locked || status?.verificationStatus !== 'PENDING';
    $('notification-sms-code').disabled = locked || status?.verificationStatus !== 'PENDING';
    $('notification-sms-confirmation-fields').hidden = status?.verificationStatus !== 'PENDING';
    $('notification-sms-enabled').disabled = locked || status?.smsReady !== true || !phoneUnchanged;
    $('notification-supply-sms-enabled').disabled = locked || status?.smsReady !== true || !phoneUnchanged;
    $('notification-tyre-sms-enabled').disabled = locked || status?.smsReady !== true || !phoneUnchanged;
    if (status?.verificationStatus !== 'VERIFIED' || !phoneUnchanged) {
      $('notification-sms-enabled').checked = false;
      $('notification-supply-sms-enabled').checked = false;
      $('notification-tyre-sms-enabled').checked = false;
    }
  }

  function renderPreferences(preferences, message = '') {
    if (preferences) {
      state.readOnly = preferences.readOnly === true;
      $('notification-enabled').checked = preferences.enabled === true;
      $('notification-threshold').value = Number(preferences.threshold || 80);
      $('notification-email-enabled').checked = preferences.emailEnabled === true;
      $('notification-journey-email-enabled').checked = preferences.journeyEmailEnabled === true;
      $('notification-charging-summary-email-enabled').checked = preferences.chargingSummaryEmailEnabled === true;
      $('notification-daily-summary-email-enabled').checked = preferences.dailySummaryEmailEnabled === true;
      $('notification-charging-stop-email-enabled').checked = preferences.chargingStopEmailEnabled === true;
      $('notification-supply-email-enabled').checked = preferences.supplyUndervoltageEmailEnabled === true;
      $('notification-door-open-enabled').checked = preferences.doorOpenWarningEnabled !== false;
      $('notification-supply-sms-enabled').checked = preferences.supplyUndervoltageSmsEnabled === true;
      $('notification-tyre-email-enabled').checked = preferences.tyrePressureEmailEnabled === true;
      $('notification-tyre-sms-enabled').checked = preferences.tyrePressureSmsEnabled === true;
      $('notification-charging-stop-threshold').value = Number(preferences.chargingStopThreshold || 80);
      const canonicalRangeKm = Number(preferences.rangeKmAt100 || cfg.vehicle?.defaultRangeKmAt100 || 140);
      $('range-km-at-100').dataset.canonicalKm = String(canonicalRangeKm);
      $('range-reserve-soc').value = Number(preferences.rangeReserveSoc || 0);
      $('notification-email').value = preferences.email || '';
      $('notification-language').value = preferences.notificationLanguage || 'de';
      $('unit-system').value = window.MOTUnits?.normalize(preferences.unitSystem) || 'metric';
      renderRangeUnit();
      $('notification-email-state').textContent = preferences.emailConfirmed
        ? 'E-Mail-Adresse bestätigt'
        : (preferences.emailEnabled ? 'Bestätigung ausstehend' : 'E-Mail deaktiviert');
      $('notification-email').dataset.confirmedEmail = preferences.emailConfirmed === true
        ? String(preferences.email || '').trim().toLowerCase()
        : '';
      $('notification-sms-enabled').checked = preferences.smsEnabled === true;
      updateEmailConfirmationHelp();
    }
    renderControls();
    $('notification-status').textContent = state.readOnly
      ? 'Demo-Zugang: Benachrichtigungen sind deaktiviert.'
      : message;
  }

  function renderRangeUnit() {
    const selectedUnit = $('unit-system').value === 'uk' ? 'uk' : 'metric';
    const uk = selectedUnit === 'uk';
    const input = $('range-km-at-100');
    const previousUnit = input.dataset.displayUnit;
    let currentKm = Number(input.dataset.canonicalKm || input.value || cfg.vehicle?.defaultRangeKmAt100 || 140);
    if (previousUnit && previousUnit !== selectedUnit) {
      const entered = Number(input.value);
      if (Number.isFinite(entered)) {
        currentKm = previousUnit === 'uk' ? entered / 0.621371192237334 : entered;
        input.dataset.canonicalKm = String(currentKm);
      }
    }
    input.value = String(Math.round(uk ? currentKm * 0.621371192237334 : currentKm));
    input.min = uk ? '12' : '20';
    input.max = uk ? '311' : '500';
    input.dataset.displayUnit = selectedUnit;
    $('range-unit-label').textContent = uk ? 'mi' : 'km';
  }

  function canonicalRangeKm() {
    const entered = Number($('range-km-at-100').value);
    return Math.round($('unit-system').value === 'uk' ? entered / 0.621371192237334 : entered);
  }

  async function loadPreferences() {
    if (!state.provider || !state.vehicleId) return;
    state.smsStatus = null;
    state.smsError = '';
    setBusy(true);
    $('notification-status').textContent = 'Einstellungen werden geladen…';
    const [preferencesResult, smsResult] = await Promise.allSettled([
      state.provider.getNotificationPreferences(),
      state.provider.getSmsNotificationStatus()
    ]);
    const preferences = preferencesResult.status === 'fulfilled' ? preferencesResult.value : null;
    if (smsResult.status === 'fulfilled') state.smsStatus = smsResult.value;
    else state.smsError = smsResult.reason?.message || 'SMS-Status nicht verfügbar';
    setBusy(false);
    if (!preferences && !state.smsStatus) {
      $('notification-status').textContent = preferencesResult.reason?.message || 'Einstellungen konnten nicht geladen werden.';
      return;
    }
    renderPreferences(preferences,
      preferencesResult.status === 'rejected' || smsResult.status === 'rejected'
        ? 'Ein Teil der Einstellungen ist vorübergehend nicht verfügbar.'
        : '');
  }

  async function selectVehicle(vehicleId) {
    if (!state.vehicles.some(vehicle => vehicle.vehicleId === vehicleId) || vehicleId === state.vehicleId) return;
    state.portal?.setVehicle(vehicleId);
    const url = new URL(location.href);
    url.searchParams.set('vehicle', vehicleId);
    history.replaceState(history.state, '', url);
    state.vehicleId = vehicleId;
    state.readOnly = false;
    state.smsStatus = null;
    $('notification-sms-phone').value = '';
    await state.provider.selectVehicle(vehicleId);
    await Promise.all([loadPreferences(), loadAdapterInformation()]);
  }

  function validateEmailDependencies() {
    if (!$('notification-email-enabled').checked) {
      const selected = [
        ['notification-journey-email-enabled', 'Für Fahrtzusammenfassungen zuerst den E-Mail-Kanal aktivieren.'],
        ['notification-charging-stop-email-enabled', 'Für Ladestopp-Meldungen zuerst den E-Mail-Kanal aktivieren.'],
        ['notification-charging-summary-email-enabled', 'Für Ladezusammenfassungen zuerst den E-Mail-Kanal aktivieren.'],
        ['notification-daily-summary-email-enabled', 'Für Tagesübersichten zuerst den E-Mail-Kanal aktivieren.'],
        ['notification-supply-email-enabled', 'Für Unterspannungs-Meldungen zuerst den E-Mail-Kanal aktivieren.']
        ,['notification-tyre-email-enabled', 'Für Reifendruck-Meldungen zuerst den E-Mail-Kanal aktivieren.']
      ].find(([id]) => $(id).checked);
      if (selected) return selected[1];
    }
    if ($('notification-supply-sms-enabled').checked && !$('notification-sms-enabled').checked) {
      return 'Für Unterspannungs-SMS zuerst den SMS-Kanal aktivieren.';
    }
    if ($('notification-tyre-sms-enabled').checked && !$('notification-sms-enabled').checked) {
      return 'Für Reifendruck-SMS zuerst den SMS-Kanal aktivieren.';
    }
    return '';
  }

  async function savePreferences(event) {
    event.preventDefault();
    if (state.busy || state.readOnly) return;
    const validationMessage = validateEmailDependencies();
    if (validationMessage) {
      $('notification-status').textContent = validationMessage;
      return;
    }
    const requested = {
      enabled: $('notification-enabled').checked,
      threshold: Number($('notification-threshold').value),
      emailEnabled: $('notification-email-enabled').checked,
      journeyEmailEnabled: $('notification-journey-email-enabled').checked,
      chargingSummaryEmailEnabled: $('notification-charging-summary-email-enabled').checked,
      dailySummaryEmailEnabled: $('notification-daily-summary-email-enabled').checked,
      supplyUndervoltageEmailEnabled: $('notification-supply-email-enabled').checked,
      doorOpenWarningEnabled: $('notification-door-open-enabled').checked,
      supplyUndervoltageSmsEnabled: $('notification-supply-sms-enabled').checked,
      tyrePressureEmailEnabled: $('notification-tyre-email-enabled').checked,
      tyrePressureSmsEnabled: $('notification-tyre-sms-enabled').checked,
      chargingStopEmailEnabled: $('notification-charging-stop-email-enabled').checked,
      chargingStopThreshold: Number($('notification-charging-stop-threshold').value),
      rangeKmAt100: canonicalRangeKm(),
      rangeReserveSoc: Number($('range-reserve-soc').value),
      email: String($('notification-email').value || '').trim(),
      notificationLanguage: $('notification-language').value || 'de',
      unitSystem: $('unit-system').value || 'metric',
      phoneE164: String($('notification-sms-phone').value || '').trim(),
      smsEnabled: $('notification-sms-enabled').checked
    };
    setBusy(true);
    $('notification-status').textContent = 'Wird gespeichert…';
    try {
      const result = await state.provider.saveNotificationPreferences(requested);
      if (state.smsStatus) state.smsStatus.smsEnabled = result.smsEnabled === true;
      setBusy(false);
      renderPreferences({ ...requested, ...result }, 'Gespeichert');
    } catch (error) {
      setBusy(false);
      $('notification-status').textContent = error.message || 'Speichern fehlgeschlagen';
    }
  }

  async function requestSmsVerification() {
    if (state.busy || state.readOnly) return;
    setBusy(true);
    $('notification-status').textContent = 'Bestätigungscode wird angefordert…';
    try {
      state.smsStatus = await state.provider.requestSmsVerification(String($('notification-sms-phone').value || '').trim());
      setBusy(false);
      renderPreferences(null, state.smsStatus.verificationStatus === 'VERIFIED'
        ? 'Bereits bestätigte Mobilnummer übernommen.' : 'Bestätigungscode gesendet.');
    } catch (error) {
      setBusy(false);
      renderPreferences(null, error?.status === 429
        ? 'Bitte mindestens 60 Sekunden bis zum nächsten Code warten.'
        : (error.message || 'Bestätigungscode konnte nicht gesendet werden.'));
    }
  }

  async function confirmSmsVerification() {
    if (state.busy || state.readOnly) return;
    setBusy(true);
    $('notification-status').textContent = 'Code wird geprüft…';
    try {
      state.smsStatus = await state.provider.confirmSmsVerification(String($('notification-sms-code').value || '').trim());
      $('notification-sms-code').value = '';
      setBusy(false);
      renderPreferences(null, 'Mobilnummer bestätigt.');
    } catch (error) {
      setBusy(false);
      renderPreferences(null, error.message || 'Code konnte nicht bestätigt werden.');
    }
  }

  async function bootstrap() {
    if (!auth?.isConfigured()) {
      showAccess('signed-out', 'Cognito ist nicht vollständig konfiguriert.');
      $('settings-login').disabled = true;
      return;
    }
    try { await auth.restoreSession(); }
    catch (error) {
      showAccess('signed-out', error.message || 'Anmeldung fehlgeschlagen');
      return;
    }
    if (!auth.isAuthenticated()) {
      showAccess('signed-out', 'Bitte zuerst im Dashboard anmelden.');
      return;
    }
    document.querySelectorAll('[data-remote-ota-nav]').forEach(link => {
      link.hidden = cfg.remoteOta?.enabled !== true;
    });
    if (cfg.dataSource?.type !== 'aws-backend' || !window.MOTDataProviders) {
      showAccess('unavailable', 'Einstellungen sind für diese Datenquelle nicht verfügbar.');
      return;
    }
    state.portal = await window.MOTPortalState?.create?.(auth);
    state.provider = window.MOTDataProviders.create('aws-backend', {
      config: {
        ...(cfg.awsBackend || {}),
        vehicleId: cfg.mqtt?.vehicleId || 'pioneer',
        getAccessToken: auth.getAccessToken,
        onUnauthorized: () => showAccess('signed-out', 'Die Sitzung ist abgelaufen. Bitte erneut anmelden.')
      }
    });
    state.vehicles = await state.provider.getVehicles();
    if (!state.vehicles.length) {
      showAccess('unavailable', 'Diesem Konto ist noch kein Fahrzeug zugeordnet.');
      return;
    }
    const configured = cfg.mqtt?.vehicleId;
    state.vehicleId = state.portal?.resolveVehicle(state.vehicles, configured) ||
      (state.vehicles.some(vehicle => vehicle.vehicleId === configured) ? configured : state.vehicles[0].vehicleId);
    const select = $('settings-vehicle');
    state.vehicles.forEach(vehicle => {
      const option = document.createElement('option');
      option.value = vehicle.vehicleId;
      option.textContent = vehicle.vehicleId;
      select.appendChild(option);
    });
    select.value = state.vehicleId;
    await state.provider.selectVehicle(state.vehicleId);
    showAccess('authorized');
    await Promise.all([loadPreferences(), loadAdapterInformation()]);
  }

  $('settings-login')?.addEventListener('click', () => auth.login({ remember: false }));
  $('settings-logout')?.addEventListener('click', () => auth.logout());
  $('settings-vehicle')?.addEventListener('change', event => selectVehicle(event.target.value));
  $('unit-system')?.addEventListener('change', renderRangeUnit);
  $('notification-form')?.addEventListener('submit', savePreferences);
  $('notification-email')?.addEventListener('input', updateEmailConfirmationHelp);
  $('notification-sms-request')?.addEventListener('click', requestSmsVerification);
  $('notification-sms-confirm')?.addEventListener('click', confirmSmsVerification);
  $('notification-sms-phone')?.addEventListener('input', () => {
    if (String($('notification-sms-phone').value || '').trim() !== String(state.smsStatus?.phoneE164 || '')) {
      $('notification-sms-enabled').checked = false;
    }
    renderSmsStatus();
  });
  bootstrap().catch(error => showAccess('unavailable', error.message || 'Einstellungen konnten nicht geladen werden.'));
})();
