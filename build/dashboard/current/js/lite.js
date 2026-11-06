(function () {
  'use strict';

  const cfg = window.MOT_CONFIG || {};
  const auth = window.MOTAuth?.create({ config: cfg.auth || {} });
  const $ = id => document.getElementById(id);
  const state = { provider: null, vehicleId: null, values: {}, metadata: {}, cloudConnected: false, portal: null, layout: null };
  const FRESH_MS = Math.max(0, Number(cfg.dashboard?.vehicleOnlineSeconds ?? 120)) * 1000;
  const SOC_KEYS = ['bms/soc_display', 'bms/standard_soc'];
  const VEHICLE_KEYS = [
    ...SOC_KEYS, 'bms/soc_internal', 'bms/soh_percent', 'bms/pack_voltage',
    'bms/pack_current', 'bms/pack_power_w', 'bms/vehicle_power_w',
    'bms/cell_min_mv', 'bms/cell_max_mv', 'bms/cell_delta_mv',
    'bms/is_regenerating', 'bms/is_discharging',
    'charging/plugged', 'charging/is_charging'
  ];
  const ADAPTER_KEYS = ['status/online', 'system/heartbeat'];
  const ADAPTER_INFO = {
    'system/device_id': 'lite-device-id', 'system/board': 'lite-board',
    'system/firmware_version': 'lite-firmware', 'system/can1_profile': 'lite-can1',
    'system/can2_profile': 'lite-can2'
  };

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
  function relative(at) {
    return window.MOTFreshness.ageLabel(at, { locale: locale(), translate: tr });
  }

  function freshness(at) {
    return window.MOTFreshness.status(at, FRESH_MS, { locale: locale(), translate: tr });
  }

  function resolvedSoc() {
    return SOC_KEYS.map((key, priority) => ({ key, priority, value: number(state.values[key]), at: receivedAt(key) }))
      .filter(item => Number.isFinite(item.value) && item.value >= 0 && item.value <= 100)
      .sort((a, b) => b.at - a.at || a.priority - b.priority)[0] || null;
  }

  function renderSoc() {
    const soc = resolvedSoc();
    const value = soc?.value;
    text('lite-soc', Number.isFinite(value) ? `${value.toLocaleString(locale(), { maximumFractionDigits: 1 })}%` : '--');
    text('lite-soc-source', tr(!soc ? 'Standard-CAN SoC' : soc.key === 'bms/standard_soc' ? 'V2 BMS-SoC' : 'V1 Anzeige-SoC'));
    text('lite-soc-updated', freshness(soc?.at));
    $('lite-soc-ring')?.style.setProperty('--soc', Number.isFinite(value) ? String(Math.max(0, Math.min(100, value))) : '0');
  }

  function renderPower() {
    const watts = number(state.values['bms/vehicle_power_w']);
    const charging = isTrue(state.values['charging/is_charging']);
    const mode = charging ? 'charging' : watts < -100 ? 'regeneration' : watts > 100 ? 'consumption' : 'ready';
    const label = mode === 'charging' ? 'Laden' : mode === 'regeneration' ? 'Rekuperation' : mode === 'consumption' ? 'Verbrauch' : 'Bereit';
    const kw = Number.isFinite(watts) ? Math.abs(watts) / 1000 : NaN;
    text('lite-power-mode', tr(label));
    text('lite-power', Number.isFinite(kw) ? `${kw.toLocaleString(locale(), { minimumFractionDigits: 1, maximumFractionDigits: 2 })} kW` : '-- kW');
    text('lite-power-updated', freshness(receivedAt('bms/vehicle_power_w')));
    document.querySelector('.power-card')?.setAttribute('data-mode', Number.isFinite(kw) ? mode : 'unavailable');
    const meter = $('lite-power-meter');
    const max = charging ? 3.5 : 20;
    const level = charging ? (kw <= 1.6 ? 'low' : kw <= 2.4 ? 'medium' : 'high')
      : mode === 'regeneration' ? (kw <= 5 ? 'low' : kw <= 10 ? 'medium' : 'high')
        : (kw <= 3 ? 'low' : kw <= 10 ? 'medium' : 'high');
    meter.dataset.mode = mode; meter.dataset.level = level;
    meter.setAttribute('aria-valuemax', String(max));
    meter.setAttribute('aria-valuenow', Number.isFinite(kw) ? kw.toFixed(2) : '0');
    meter.querySelector('i').style.width = `${Number.isFinite(kw) ? Math.min(100, kw / max * 100) : 0}%`;
  }

  function renderCharging() {
    const hasPlugged = state.values['charging/plugged'] !== undefined;
    const hasCharging = state.values['charging/is_charging'] !== undefined;
    const plugged = isTrue(state.values['charging/plugged']);
    const charging = isTrue(state.values['charging/is_charging']);
    text('lite-charging-state', tr(charging ? 'Lädt' : plugged ? 'Eingesteckt' : (hasPlugged || hasCharging) ? 'Nicht am Laden' : '--'));
    text('lite-plugged', hasPlugged ? tr(plugged ? 'Ja' : 'Nein') : '--');
    text('lite-charging', hasCharging ? tr(charging ? 'Ja' : 'Nein') : '--');
    const at = newest(['charging/plugged', 'charging/is_charging']);
    text('lite-charging-updated', freshness(at));
  }

  function format(value, digits, unit) {
    const parsed = number(value);
    return Number.isFinite(parsed)
      ? `${parsed.toLocaleString(locale(), { minimumFractionDigits: digits, maximumFractionDigits: digits })}${unit}`
      : `--${unit}`;
  }

  function renderDecoderDetails() {
    text('lite-voltage', format(state.values['bms/pack_voltage'], 3, ' V'));
    text('lite-current', format(state.values['bms/pack_current'], 1, ' A'));
    const packPower = number(state.values['bms/pack_power_w']);
    text('lite-pack-power', Number.isFinite(packPower) ? format(packPower / 1000, 2, ' kW') : '-- kW');
    text('lite-internal-soc', format(state.values['bms/soc_internal'], 1, ' %'));
    text('lite-soh', format(state.values['bms/soh_percent'], 2, ' %'));
    const batteryAt = newest(['bms/pack_voltage', 'bms/pack_current', 'bms/pack_power_w', 'bms/soc_internal', 'bms/soh_percent']);
    text('lite-battery-updated', freshness(batteryAt));

    const minimum = number(state.values['bms/cell_min_mv']);
    const maximum = number(state.values['bms/cell_max_mv']);
    text('lite-cell-min', Number.isFinite(minimum) ? format(minimum / 1000, 3, ' V') : '-- V');
    text('lite-cell-max', Number.isFinite(maximum) ? format(maximum / 1000, 3, ' V') : '-- V');
    text('lite-cell-delta', format(state.values['bms/cell_delta_mv'], 0, ' mV'));
    const cellsAt = newest(['bms/cell_min_mv', 'bms/cell_max_mv', 'bms/cell_delta_mv']);
    text('lite-cells-updated', freshness(cellsAt));
  }

  function setDot(id, status) { if ($(id)) $(id).dataset.state = status; }

  function renderStatus() {
    setDot('lite-cloud-dot', state.cloudConnected ? 'online' : 'offline');
    text('lite-cloud-status', tr(state.cloudConnected ? 'Verbunden' : 'Nicht verbunden'));
    text('lite-cloud-detail', tr(state.cloudConnected ? 'Verbunden mit AWS Vehicle API' : 'AWS Vehicle API wird verbunden'));

    const adapterAt = newest(ADAPTER_KEYS);
    const adapterOnline = fresh(adapterAt) && state.values['status/online'] !== false;
    setDot('lite-adapter-dot', adapterOnline ? 'online' : 'offline');
    text('lite-adapter-status', tr(adapterOnline ? 'Adapter verbunden' : 'Offline'));
    text('lite-adapter-detail', adapterAt ? `${tr('Letzter Adapterkontakt')} ${relative(adapterAt)}` : tr('Noch kein Adapterkontakt empfangen'));

    const vehicleAt = newest(VEHICLE_KEYS);
    const vehicleOnline = fresh(vehicleAt);
    setDot('lite-vehicle-dot', vehicleOnline ? 'online' : adapterOnline ? 'connected' : 'offline');
    text('lite-vehicle-status', tr(vehicleOnline ? 'Sendet Daten' : adapterOnline ? 'Keine aktuellen Fahrzeugdaten' : 'Offline'));
    text('lite-vehicle-detail', vehicleAt ? `${tr('Letztes Fahrzeugupdate')} ${relative(vehicleAt)}` : tr('Noch keine Fahrzeugdaten empfangen'));
  }

  function renderAdapter() {
    Object.entries(ADAPTER_INFO).forEach(([key, id]) => text(id, state.values[key] ?? '--'));
    const ip = String(state.values['system/ip_address'] || '').trim();
    const link = $('lite-ip');
    text('lite-ip', ip || '--');
    if (link) {
      link.href = ip ? `http://${ip}/` : '#';
      link.setAttribute('aria-disabled', String(!ip));
      link.title = ip ? tr('Diese IP ist nur im gleichen lokalen WLAN erreichbar') : '';
    }
    const supplyVoltage = number(state.values['system/supply_voltage']);
    const supplyValid = Number.isFinite(supplyVoltage) && supplyVoltage >= 6 && supplyVoltage <= 18;
    const supplyLow = supplyValid && isTrue(state.values['system/supply_undervoltage']);
    text('lite-supply-voltage', supplyValid ? format(supplyVoltage, 2, ' V') : '--');
    text('lite-supply-status', supplyValid ? tr(supplyLow ? 'Unterspannung' : 'Normal') : '--');
    $('lite-supply-status')?.classList.toggle('warning-text', supplyLow);
    const present = Object.keys(ADAPTER_INFO).some(key => state.values[key] !== undefined) || Boolean(ip) || supplyValid;
    text('lite-adapter-information-status', tr(present ? 'Aktuell' : 'Adapterinformationen werden geladen…'));
  }

  function render() { renderSoc(); renderPower(); renderCharging(); renderDecoderDetails(); renderStatus(); renderAdapter(); }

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
    if ($('lite-vehicle')) $('lite-vehicle').value = vehicleId;
    state.vehicleId = vehicleId;
    state.values = {}; state.metadata = {};
    render();
    await state.provider.selectVehicle(vehicleId);
  }

  async function bootstrap() {
    if (!auth?.isConfigured()) throw new Error('Cognito ist nicht konfiguriert.');
    await auth.restoreSession();
    if (!auth.isAuthenticated()) return;
    state.portal = await window.MOTPortalState?.create?.(auth);
    state.portal?.rememberScreen('lite');
    state.portal?.updateLinks();
    state.provider = window.MOTDataProviders.create('aws-backend', { config: {
      ...(cfg.awsBackend || {}), vehicleId: cfg.mqtt?.vehicleId || 'pioneer',
      getAccessToken: auth.getAccessToken, onUnauthorized: () => location.reload()
    } });
    const vehicles = await state.provider.getVehicles();
    if (!vehicles.length) throw new Error('Kein Fahrzeug zugeordnet.');
    const select = $('lite-vehicle');
    vehicles.forEach(vehicle => {
      const option = document.createElement('option');
      option.value = vehicle.vehicleId; option.textContent = vehicle.vehicleId;
      select.appendChild(option);
    });
    $('lite-denied').hidden = true; $('lite-content').hidden = false;
    state.layout = window.MOTDashboardLayout?.create?.({
      portal: state.portal, page: 'lite', breakpoint: 760, toolbarParent: '.lite-shell',
      containers: [{ id: 'sections', selector: '#lite-content' }]
    });
    state.provider.start({
      onMessage,
      onSnapshot: snapshot => {
        state.values = { ...state.values, ...(snapshot.values || {}) };
        state.metadata = { ...state.metadata, ...(snapshot.metadata || {}) };
        render();
      },
      onConnection: connected => { state.cloudConnected = Boolean(connected); renderStatus(); },
      onError: error => console.warn('MOT Lite dashboard', error)
    });
    await selectVehicle(state.portal?.resolveVehicle(vehicles, vehicles[0].vehicleId) || vehicles[0].vehicleId);
    window.setInterval(renderStatus, 5000);
  }

  $('lite-login')?.addEventListener('click', () => auth.login({ remember: true }));
  $('lite-vehicle')?.addEventListener('change', event => selectVehicle(event.target.value));
  window.addEventListener('mot-language-change', render);
  render();
  bootstrap().catch(error => {
    text('lite-denied-message', error.message || 'MOT Lite ist nicht verfügbar.');
  });
})();
