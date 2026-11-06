(function () {
  'use strict';

  const cfg = window.MOT_CONFIG || {};
  const auth = window.MOTAuth?.create({ config: cfg.auth || {} });
  const $ = id => document.getElementById(id);
  const state = { provider: null, vehicleId: null, values: {}, metadata: {}, cloudConnected: false, wakeLock: null, wakeLockWanted: true, wakeLockError: false, portal: null, layout: null };
  const FRESH_MS = Math.max(0, Number(cfg.dashboard?.vehicleOnlineSeconds ?? 120)) * 1000;
  const SOC_KEYS = ['bms/soc_display', 'bms/standard_soc'];
  const VEHICLE_KEYS = [...SOC_KEYS, 'bms/vehicle_power_w', 'bms/pack_voltage', 'bms/pack_current', 'charging/plugged', 'charging/is_charging'];
  const ADAPTER_KEYS = ['status/online', 'system/heartbeat'];

  const tr = value => window.MOT_I18N?.translate?.(value) || value;
  const locale = () => window.MOT_I18N?.locale || 'de-CH';
  const text = (id, value) => { if ($(id)) $(id).textContent = value; };
  const number = value => {
    if (value === null || value === undefined || value === '') return NaN;
    const parsed = Number(value);
    return Number.isFinite(parsed) ? parsed : NaN;
  };
  const isTrue = value => value === true || Number(value) === 1 || String(value).toLowerCase() === 'true';

  function timestamp(value) {
    if (typeof value === 'number' && Number.isFinite(value)) {
      if (value >= 1e12) return value;
      if (value >= 1e9) return value * 1000;
      return 0;
    }
    const raw = String(value || '').trim();
    if (!raw) return 0;
    if (/^\d{13}$/.test(raw)) return Number(raw);
    if (/^\d{10}$/.test(raw)) return Number(raw) * 1000;
    const parsed = Date.parse(raw);
    return Number.isNaN(parsed) ? 0 : parsed;
  }

  function receivedAt(key) { return timestamp(state.metadata[key]?.receivedAt); }
  function newest(keys) { return Math.max(0, ...keys.map(receivedAt)); }
  function fresh(at) { return at > 0 && Date.now() - at <= FRESH_MS; }
  function freshness(at) {
    return window.MOTFreshness.status(at, FRESH_MS, { locale: locale(), translate: tr });
  }

  function resolvedSoc() {
    return SOC_KEYS.map((key, priority) => ({ key, priority, value: number(state.values[key]), at: receivedAt(key) }))
      .filter(item => Number.isFinite(item.value) && item.value >= 0 && item.value <= 100)
      .sort((a, b) => b.at - a.at || a.priority - b.priority)[0] || null;
  }

  function renderWakeLock() {
    const button = $('lite-drive-wake-lock');
    if (!button) return;
    const supported = 'wakeLock' in navigator;
    const active = supported && state.wakeLock && !state.wakeLock.released;
    button.disabled = !supported;
    button.dataset.state = !supported ? 'unsupported' : active ? 'active' : state.wakeLockError ? 'error' : 'idle';
    button.setAttribute('aria-pressed', String(Boolean(active)));
    button.textContent = tr(!supported
      ? 'Bildschirmsteuerung nicht unterstützt'
      : active
        ? 'Bildschirm bleibt aktiv'
        : state.wakeLockError
          ? 'Bildschirmsperre verhindern'
          : state.wakeLockWanted
            ? 'Bildschirm aktiv halten'
            : 'Bildschirmsperre erlaubt');
  }

  async function requestWakeLock() {
    state.wakeLockError = false;
    if (!state.wakeLockWanted || !('wakeLock' in navigator) || document.visibilityState !== 'visible') {
      renderWakeLock(); return;
    }
    if (state.wakeLock && !state.wakeLock.released) { renderWakeLock(); return; }
    try {
      const sentinel = await navigator.wakeLock.request('screen');
      state.wakeLock = sentinel;
      sentinel.addEventListener('release', () => {
        if (state.wakeLock === sentinel) state.wakeLock = null;
        renderWakeLock();
      });
    } catch (error) {
      state.wakeLock = null; state.wakeLockError = true;
      console.warn('MOT Lite screen wake lock failed', error);
    }
    renderWakeLock();
  }

  async function toggleWakeLock() {
    if (state.wakeLock && !state.wakeLock.released) {
      state.wakeLockWanted = false;
      const sentinel = state.wakeLock; state.wakeLock = null;
      await sentinel.release().catch(() => {});
      renderWakeLock(); return;
    }
    state.wakeLockWanted = true;
    await requestWakeLock();
  }

  function renderPower() {
    const watts = number(state.values['bms/vehicle_power_w']);
    const charging = isTrue(state.values['charging/is_charging']);
    const mode = charging ? 'charging' : watts < -100 ? 'regeneration' : watts > 100 ? 'consumption' : 'ready';
    const label = mode === 'charging' ? 'Laden' : mode === 'regeneration' ? 'Rekuperation' : mode === 'consumption' ? 'Verbrauch' : 'Bereit';
    const kw = Number.isFinite(watts) ? Math.abs(watts) / 1000 : NaN;
    text('lite-drive-power-mode', tr(label));
    text('lite-drive-power', Number.isFinite(kw) ? `${kw.toLocaleString(locale(), { minimumFractionDigits: 1, maximumFractionDigits: 2 })} kW` : '-- kW');
    const at = receivedAt('bms/vehicle_power_w');
    text('lite-drive-power-updated', freshness(at));
    document.querySelector('.power-card')?.setAttribute('data-mode', Number.isFinite(kw) ? mode : 'unavailable');
    const meter = $('lite-drive-power-meter');
    const max = charging ? 3.5 : 20;
    const level = charging ? (kw <= 1.6 ? 'low' : kw <= 2.4 ? 'medium' : 'high')
      : mode === 'regeneration' ? (kw <= 5 ? 'low' : kw <= 10 ? 'medium' : 'high')
        : (kw <= 3 ? 'low' : kw <= 10 ? 'medium' : 'high');
    meter.dataset.mode = mode; meter.dataset.level = level;
    meter.setAttribute('aria-valuemax', String(max));
    meter.setAttribute('aria-valuenow', Number.isFinite(kw) ? kw.toFixed(2) : '0');
    meter.querySelector('i').style.width = `${Number.isFinite(kw) ? Math.min(100, kw / max * 100) : 0}%`;
  }

  function renderSoc() {
    const soc = resolvedSoc();
    text('lite-drive-soc', soc ? `${soc.value.toLocaleString(locale(), { maximumFractionDigits: 1 })}%` : '--');
    text('lite-drive-soc-source', tr(!soc ? 'Standard-CAN SoC' : soc.key === 'bms/standard_soc' ? 'V2 BMS-SoC' : 'V1 Anzeige-SoC'));
    $('lite-drive-soc-ring')?.style.setProperty('--soc', soc ? String(Math.max(0, Math.min(100, soc.value))) : '0');
  }

  function renderCharging() {
    const hasPlugged = state.values['charging/plugged'] !== undefined;
    const hasCharging = state.values['charging/is_charging'] !== undefined;
    const plugged = isTrue(state.values['charging/plugged']);
    const charging = isTrue(state.values['charging/is_charging']);
    text('lite-drive-charging-state', tr(charging ? 'Lädt' : plugged ? 'Eingesteckt' : (hasPlugged || hasCharging) ? 'Nicht am Laden' : '--'));
    text('lite-drive-charging-detail', `${tr('Ladekabel')}: ${hasPlugged ? tr(plugged ? 'Ja' : 'Nein') : '--'}`);
  }

  function renderCompactValues() {
    const voltage = number(state.values['bms/pack_voltage']);
    const current = number(state.values['bms/pack_current']);
    text('lite-drive-voltage', Number.isFinite(voltage) ? `${voltage.toLocaleString(locale(), { minimumFractionDigits: 2, maximumFractionDigits: 3 })} V` : '-- V');
    text('lite-drive-current', Number.isFinite(current) ? `${current.toLocaleString(locale(), { minimumFractionDigits: 1, maximumFractionDigits: 1 })} A` : '-- A');
  }

  function renderConnection() {
    const telemetryAt = newest(VEHICLE_KEYS);
    const adapterAt = newest(ADAPTER_KEYS);
    const telemetryOnline = fresh(telemetryAt);
    const adapterOnline = fresh(adapterAt) && state.values['status/online'] !== false;
    const mode = telemetryOnline ? 'online' : adapterOnline ? 'connected' : 'offline';
    const label = telemetryOnline ? 'Sendet Daten' : adapterOnline ? 'Adapter verbunden' : 'Offline';
    const chip = $('lite-drive-connection');
    if (chip) chip.dataset.state = mode;
    text('lite-drive-connection', tr(label));
    text('lite-drive-status', tr(state.cloudConnected ? 'Live · MOT Lite' : 'Verbindung unterbrochen'));
  }

  function render() { renderPower(); renderSoc(); renderCharging(); renderCompactValues(); renderConnection(); }

  function decode(payload) {
    if (payload === 'true' || payload === 'false') return payload === 'true';
    if (payload !== '' && Number.isFinite(Number(payload))) return Number(payload);
    try { return JSON.parse(payload); } catch (_error) { return payload; }
  }

  function onMessage(topic, payload, metadata) {
    const key = topic.split('/').slice(2).join('/');
    state.values[key] = decode(payload);
    if (metadata) state.metadata[key] = metadata;
    render();
  }

  async function selectVehicle(vehicleId) {
    if (!vehicleId) return;
    state.portal?.setVehicle(vehicleId);
    if ($('lite-drive-vehicle')) $('lite-drive-vehicle').value = vehicleId;
    state.vehicleId = vehicleId; state.values = {}; state.metadata = {};
    render();
    await state.provider.selectVehicle(vehicleId);
  }

  async function bootstrap() {
    if (!auth?.isConfigured()) throw new Error('Cognito ist nicht konfiguriert.');
    await auth.restoreSession();
    if (!auth.isAuthenticated()) return;
    state.portal = await window.MOTPortalState?.create?.(auth);
    state.portal?.rememberScreen('lite-drive');
    state.portal?.updateLinks();
    state.provider = window.MOTDataProviders.create('aws-backend', { config: {
      ...(cfg.awsBackend || {}), vehicleId: cfg.mqtt?.vehicleId || 'pioneer',
      getAccessToken: auth.getAccessToken, onUnauthorized: () => location.reload()
    } });
    const vehicles = await state.provider.getVehicles();
    if (!vehicles.length) throw new Error('Kein Fahrzeug zugeordnet.');
    const select = $('lite-drive-vehicle');
    vehicles.forEach(vehicle => {
      const option = document.createElement('option');
      option.value = vehicle.vehicleId; option.textContent = vehicle.vehicleId;
      select.appendChild(option);
    });
    $('lite-drive-denied').hidden = true; $('lite-drive-content').hidden = false;
    await requestWakeLock();
    state.layout = window.MOTDashboardLayout?.create?.({
      portal: state.portal, page: 'lite-drive', breakpoint: 560, toolbarParent: '.lite-drive-shell',
      containers: [{ id: 'sections', selector: '#lite-drive-content' }]
    });
    state.provider.start({
      onMessage,
      onSnapshot: snapshot => {
        state.values = { ...state.values, ...(snapshot.values || {}) };
        state.metadata = { ...state.metadata, ...(snapshot.metadata || {}) };
        render();
      },
      onConnection: connected => { state.cloudConnected = Boolean(connected); renderConnection(); },
      onError: error => console.warn('MOT Lite drive', error)
    });
    await selectVehicle(state.portal?.resolveVehicle(vehicles, vehicles[0].vehicleId) || vehicles[0].vehicleId);
    window.setInterval(renderConnection, 5000);
  }

  $('lite-drive-login')?.addEventListener('click', () => auth.login({ remember: true }));
  $('lite-drive-vehicle')?.addEventListener('change', event => selectVehicle(event.target.value));
  $('lite-drive-wake-lock')?.addEventListener('click', toggleWakeLock);
  document.addEventListener('visibilitychange', () => { if (document.visibilityState === 'visible' && state.wakeLockWanted) requestWakeLock(); });
  window.addEventListener('pagehide', () => { state.wakeLock?.release().catch(() => {}); state.wakeLock = null; });
  window.addEventListener('mot-language-change', () => { render(); renderWakeLock(); });
  renderWakeLock(); render();
  bootstrap().catch(error => { text('lite-drive-status', tr('Nicht verfügbar')); text('lite-drive-denied-message', error.message || 'MOT Lite Fahrt ist nicht verfügbar.'); });
})();
