(function () {
  const cfg = window.MOT_CONFIG || {};
  const auth = window.MOTAuth?.create({ config: cfg.auth || {} });
  const $ = id => document.getElementById(id);
  const state = { provider: null, vehicleId: null, values: {}, metadata: {}, preferences: {}, forecast: null, journey: null, wakeLock: null, wakeLockWanted: true, wakeLockError: false, portal: null, layout: null };

  const number = value => {
    if (value === null || value === undefined || value === '') return NaN;
    const parsed = Number(value);
    return Number.isFinite(parsed) ? parsed : NaN;
  };
  const isTrue = value => value === true || Number(value) === 1 || String(value).toLowerCase() === 'true';
  const text = (id, value) => { if ($(id)) $(id).textContent = value; };
  const tr = value => window.MOT_I18N?.translate?.(value) || value;
  const locale = () => window.MOT_I18N?.locale || cfg.dashboard?.locale || 'de-CH';
  const unitSystem = () => window.MOTUnits?.normalize(state.preferences.unitSystem) || 'metric';
  const formatDistance = (value, digits = 0) => window.MOTUnits?.distance(value, unitSystem(), locale(), digits) || `${value} km`;
  const speed = value => window.MOTUnits?.speed(value, unitSystem(), locale(), 0) || `${value} km/h`;
  const efficiency = value => window.MOTUnits?.efficiency(value, unitSystem(), locale(), 2) || `${value} kWh/100 km`;
  const DRIVE_THEME_KEY = 'mot-drive-theme';
  const chartColor = name => getComputedStyle(document.documentElement).getPropertyValue(name).trim();

  function applyDriveTheme(theme) {
    const light = theme === 'light';
    document.documentElement.dataset.driveTheme = light ? 'light' : 'dark';
    const button = $('drive-theme-toggle');
    if (button) {
      const label = tr(light ? 'Dunkles Design' : 'Helles Design');
      button.textContent = light ? '☾' : '☀';
      button.setAttribute('aria-label', label);
      button.setAttribute('title', label);
      button.setAttribute('aria-pressed', String(light));
    }
    $('drive-theme-color')?.setAttribute('content', light ? '#e7eef5' : '#07111f');
    try { localStorage.setItem(DRIVE_THEME_KEY, light ? 'light' : 'dark'); } catch (_error) {}
  }

  function storedDriveTheme() {
    try { return localStorage.getItem(DRIVE_THEME_KEY) === 'light' ? 'light' : 'dark'; } catch (_error) { return 'dark'; }
  }

  function toggleDriveTheme() {
    applyDriveTheme(document.documentElement.dataset.driveTheme === 'light' ? 'dark' : 'light');
    renderChart();
  }
  const powerValue = () => {
    const vehicle = number(state.values['bms/vehicle_power_w']);
    const pack = number(state.values['bms/pack_power_w']);
    return Number.isFinite(vehicle) ? vehicle : (Number.isFinite(pack) ? -pack : NaN);
  };

  function renderWakeLock() {
    const button = $('drive-wake-lock');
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
      renderWakeLock();
      return;
    }
    if (state.wakeLock && !state.wakeLock.released) {
      renderWakeLock();
      return;
    }
    try {
      const sentinel = await navigator.wakeLock.request('screen');
      state.wakeLock = sentinel;
      sentinel.addEventListener('release', () => {
        if (state.wakeLock === sentinel) state.wakeLock = null;
        renderWakeLock();
      });
    } catch (error) {
      state.wakeLock = null;
      state.wakeLockError = true;
      console.warn('MOT screen wake lock failed', error);
    }
    renderWakeLock();
  }

  async function toggleWakeLock() {
    if (state.wakeLock && !state.wakeLock.released) {
      state.wakeLockWanted = false;
      const sentinel = state.wakeLock;
      state.wakeLock = null;
      await sentinel.release().catch(() => {});
      renderWakeLock();
      return;
    }
    state.wakeLockWanted = true;
    await requestWakeLock();
  }

  function renderPower() {
    const watts = powerValue();
    const charging = isTrue(state.values['charging/is_charging']);
    const regen = isTrue(state.values['bms/is_regenerating']) || watts < -100;
    const consumption = isTrue(state.values['bms/is_discharging']) || watts > 100;
    const mode = charging ? 'charging' : regen ? 'regeneration' : consumption ? 'consumption' : 'ready';
    const label = charging ? 'Laden' : regen ? 'Rekuperation' : consumption ? 'Verbrauch' : 'Bereit';
    const kw = Number.isFinite(watts) ? Math.abs(watts) / 1000 : NaN;
    const sign = mode === 'regeneration' || mode === 'charging' ? '+' : '';
    text('drive-power-mode', tr(label));
    text('drive-power', Number.isFinite(kw) ? `${sign}${kw.toLocaleString(locale(), { minimumFractionDigits: 1, maximumFractionDigits: 2 })} kW` : '-- kW');
    document.querySelector('.power-card')?.setAttribute('data-mode', mode);
    const meter = $('drive-power-meter');
    const max = charging ? 3.5 : 20;
    const level = charging ? (kw <= 1.6 ? 'low' : kw <= 2.4 ? 'medium' : 'high')
      : regen ? (kw <= 5 ? 'low' : kw <= 10 ? 'medium' : 'high')
        : (kw <= 3 ? 'low' : kw <= 10 ? 'medium' : 'high');
    meter.dataset.mode = mode; meter.dataset.level = level;
    meter.setAttribute('aria-valuemax', String(max)); meter.setAttribute('aria-valuenow', Number.isFinite(kw) ? kw.toFixed(2) : '0');
    meter.querySelector('i').style.width = `${Number.isFinite(kw) ? Math.min(100, kw / max * 100) : 0}%`;
    const altitude = number(state.values['location/altitude_m']);
    const altitudeReceivedRaw = state.metadata['location/altitude_m']?.receivedAt;
    const altitudeReceived = Number.isFinite(Number(altitudeReceivedRaw))
      ? Number(altitudeReceivedRaw)
      : Date.parse(altitudeReceivedRaw || '');
    const altitudeLabel = Number.isFinite(altitudeReceived) && Date.now() - altitudeReceived > 120000
      ? 'Letzte Höhe'
      : 'Aktuelle Höhe';
    const altitudeElement = $('drive-power-altitude');
    text('drive-power-altitude', Number.isFinite(altitude) ? `${tr(altitudeLabel)} ${Math.round(altitude)} m` : '');
    if (altitudeElement) altitudeElement.hidden = !Number.isFinite(altitude);
    const received = number(state.metadata['bms/vehicle_power_w']?.receivedAt || state.metadata['bms/pack_power_w']?.receivedAt);
    text('drive-power-freshness', received && Date.now() - received > 120000
      ? window.MOTFreshness.status(received, 120000, { locale: locale(), translate: tr }) : '');
  }

  function renderAccess() {
    const valid = isTrue(state.values['access/central_lock_valid']);
    const locked = isTrue(state.values['access/central_locked']);
    const doorOpen = isTrue(state.values['access/door_open']);
    const plugged = isTrue(state.values['charging/plugged']);
    const charging = isTrue(state.values['charging/is_charging']);
    const speed = number(state.values['display/speed_kmh'] ?? state.values['display/speed']);
    const stopped = !Number.isFinite(speed) || speed <= 1;
    const chip = $('drive-access-status');
    let label = 'Schlossstatus nicht verfügbar', mode = 'unknown';
    if (doorOpen) { label = 'Tür offen'; mode = 'warning'; }
    else if (plugged || charging) { label = 'Schlossstatus nicht bestätigt'; mode = 'warning'; }
    else if (valid && locked) { label = 'Verriegelt'; mode = 'locked'; }
    else if (valid) { label = 'Entriegelt'; mode = stopped ? 'warning' : 'unlocked'; }
    const vehicleLabel = state.vehicleId ? `${state.vehicleId} · ` : '';
    text('drive-access-status', `${vehicleLabel}${tr(label)}`);
    if (chip) chip.dataset.state = mode;
  }

  function renderRange() {
    const soc = number(state.values['display/soc']);
    const configured = number(state.preferences.rangeKmAt100 || cfg.vehicle?.defaultRangeKmAt100 || 140) / 100;
    const learned = number(state.forecast?.effectiveKmPerSoc);
    const kmPerSoc = Number.isFinite(learned) ? learned : configured;
    const reserve = Math.max(0, Math.min(50, number(state.preferences.rangeReserveSoc || 0)));
    text('drive-range-zero', formatDistance(Number.isFinite(soc) ? Math.round(soc * kmPerSoc) : NaN));
    text('drive-range-reserve', formatDistance(Number.isFinite(soc) ? Math.round(Math.max(0, soc - reserve) * kmPerSoc) : NaN));
    text('drive-reserve-label', formatReserveLabel(reserve));
  }

  function formatReserveLabel(reserve) {
    const value = Number(reserve).toFixed(0);
    const language = String(window.MOT_I18N?.getLanguage?.() || locale() || 'de').toLowerCase();
    if (language.startsWith('en')) return `to ${value}% reserve`;
    if (language.startsWith('fr')) return `jusqu’à ${value} % de réserve`;
    if (language.startsWith('it')) return `fino al ${value}% di riserva`;
    return `bis Reserve ${value} %`;
  }

  function currentOdometer() {
    const live = number(state.values['display/odometer_km'] ?? state.values['display/odo']);
    return Number.isFinite(live) ? live : number(state.journey?.lastOdometer);
  }

  function renderDistance() {
    const odometer = currentOdometer();
    const start = number(state.journey?.startOdometer);
    const distance = Number.isFinite(odometer) && Number.isFinite(start) && odometer >= start
      ? odometer - start : NaN;
    text('drive-distance', window.MOTUnits?.distance(distance, unitSystem(), locale(), 0) || '-- km');
    text('drive-distance-context', tr(state.journey?.active ? 'Aktuelle Fahrt' : 'Letzte Fahrt'));
    const ascent = number(state.journey?.altitudeAscentM);
    const descent = number(state.journey?.altitudeDescentM);
    text('drive-elevation', Number.isFinite(ascent) && Number.isFinite(descent)
      ? `${tr('Höhenmeter')}: +${Math.round(ascent)} / -${Math.round(descent)} m`
      : `${tr('Höhenmeter')}: --`);
    const regenPeak = number(state.journey?.regenPeakW);
    const vehiclePeak = number(state.journey?.vehicleMaxRegenPeakW);
    const peakSource = state.journey?.regenPeakSource === 'firmware_counter' ? tr('lokal gemessen') : tr('AWS-Messpunkt');
    const recordSource = state.journey?.vehicleMaxRegenPeakSource === 'firmware_counter' ? tr('lokal gemessen') : tr('AWS-Messpunkt');
    text('drive-regen-peak', `${tr('Rekuperationspeak')}: ${Number.isFinite(regenPeak) ? `${(regenPeak / 1000).toLocaleString(locale(), { minimumFractionDigits: 1, maximumFractionDigits: 1 })} kW · ${peakSource}` : '--'}`);
    text('drive-regen-record', `${tr('Fahrzeugmaximum')}: ${Number.isFinite(vehiclePeak) ? `${(vehiclePeak / 1000).toLocaleString(locale(), { minimumFractionDigits: 1, maximumFractionDigits: 1 })} kW · ${recordSource}` : '--'}`);
    text('drive-odometer', window.MOTUnits?.distance(odometer, unitSystem(), locale(), 0) || '-- km');
  }

  function renderChargeReference() {
    const cards = document.querySelectorAll('.charge-reference-card');
    const setReady = ready => cards.forEach(card => card.setAttribute('data-ready', ready ? 'true' : 'false'));
    const reference = state.journey?.chargeReference;
    const lastCharge = state.journey?.lastCharge;
    const energy = number(lastCharge?.energyKwh);
    const discharged = number(lastCharge?.dischargedKwh);
    const net = number(lastCharge?.netKwh);
    const coverage = number(lastCharge?.coveragePercent);
    const estimate = number(lastCharge?.socEstimateKwh);
    const startSoc = number(lastCharge?.startSoc);
    const peakSoc = number(lastCharge?.peakSoc);
    const endSoc = number(lastCharge?.endSoc);
    const sessions = number(lastCharge?.sessionCount);
    const reserve = Math.max(0, Math.min(50, number(state.preferences.rangeReserveSoc || 0)));
    text('drive-since-charge-reserve-label', formatReserveLabel(reserve));
    const consumption = number(state.journey?.driveSinceCharge?.consumptionKwhPer100Km);
    text('drive-since-charge-consumption', efficiency(consumption));
    const measuredUsable = Number.isFinite(energy) && (!Number.isFinite(coverage) || coverage >= 5);
    const measuredPrefix = measuredUsable && Number.isFinite(coverage) && coverage < 95 ? `${tr('mind.')} ` : '';
    text('drive-last-charge-energy', measuredUsable
      ? `${measuredPrefix}${energy.toLocaleString(locale(), { minimumFractionDigits: 2, maximumFractionDigits: 2 })} kWh`
      : tr('Messenergie nicht verfügbar'));
    const energyDetails = [];
    if (Number.isFinite(net)) energyDetails.push(`${tr('Netto im Akku')} ${net.toLocaleString(locale(), { minimumFractionDigits: 2, maximumFractionDigits: 2 })} kWh`);
    if (Number.isFinite(discharged) && discharged > 0.005) energyDetails.push(`${tr('Entladung vor Fahrt')} ${discharged.toLocaleString(locale(), { minimumFractionDigits: 2, maximumFractionDigits: 2 })} kWh`);
    if (Number.isFinite(estimate)) energyDetails.push(`${tr('SoC-Schätzung')} ${estimate.toLocaleString(locale(), { minimumFractionDigits: 2, maximumFractionDigits: 2 })} kWh`);
    if (lastCharge?.source === 'inferred_offline') energyDetails.push(tr('Offline-Ladung aus SOC und Kilometerstand erkannt'));
    if (Number.isFinite(startSoc) && Number.isFinite(peakSoc) && Number.isFinite(endSoc)) energyDetails.push(`SoC ${startSoc.toFixed(0)} → max. ${peakSoc.toFixed(0)} → ${endSoc.toFixed(0)} %`);
    if (Number.isFinite(sessions) && sessions > 1) energyDetails.push(`${sessions.toFixed(0)} ${tr('Ladevorgänge')}`);
    if (Number.isFinite(coverage)) energyDetails.push(`${tr('Datenabdeckung')} ${coverage.toLocaleString(locale(), { maximumFractionDigits: 0 })} %`);
    if (lastCharge?.finalized === false) energyDetails.push(tr('Ladebilanz offen'));
    text('drive-last-charge-detail', energyDetails.length ? energyDetails.join(' · ') : tr('Noch keine abgeschlossene Ladung'));
    if (lastCharge?.finalized === false) {
      const socGain = endSoc - startSoc;
      text('drive-charge-heading', tr('Aktueller Ladeblock'));
      text('drive-charge-summary', Number.isFinite(startSoc) && Number.isFinite(endSoc)
        ? `${startSoc.toFixed(0)} % → ${endSoc.toFixed(0)} % · ${Number.isFinite(socGain) ? socGain.toFixed(0) : '--'} ${tr('SOC-Punkte geladen')}`
        : tr('Ladebilanz offen'));
      text('drive-charge-soc', Number.isFinite(number(lastCharge?.at))
        ? new Date(number(lastCharge.at)).toLocaleDateString(locale(), { day: '2-digit', month: '2-digit', year: '2-digit' }) : '--');
      text('drive-since-charge-distance', formatDistance(NaN));
      text('drive-since-charge-consumption', efficiency(NaN));
      text('drive-since-charge-zero', formatDistance(NaN));
      text('drive-since-charge-reserve', formatDistance(NaN));
      text('drive-charge-note', tr('Ladebilanz wird mit der nächsten Fahrt abgeschlossen'));
      setReady(false);
      return;
    }
    text('drive-charge-heading', tr('Seit letzter Ladung'));
    const odometer = currentOdometer();
    const soc = number(state.values['display/soc'] ?? state.journey?.lastSoc);
    const referenceSoc = number(reference?.soc);
    const referenceOdometer = number(reference?.odometer);
    const pairedDistance = number(state.journey?.driveSinceCharge?.distanceKm);
    const distance = Number.isFinite(pairedDistance) ? pairedDistance : NaN;
    const socUsed = referenceSoc - soc;
    const valid = reference && state.journey?.driveSinceCharge?.distanceComplete !== false
      && Number.isFinite(distance) && distance >= 0
      && Number.isFinite(socUsed) && socUsed >= 0;
    const ready = valid && distance >= 5 && socUsed >= 5;
    setReady(ready);
    if (!valid) {
      const incomplete = state.journey?.driveSinceCharge?.distanceComplete === false;
      text('drive-charge-summary', incomplete
        ? tr('Fahrtdaten seit letzter Ladung unvollständig')
        : tr('Noch keine Ladereferenz'));
      text('drive-charge-soc', '--');
      text('drive-since-charge-distance', formatDistance(NaN));
      text('drive-since-charge-consumption', efficiency(NaN));
      text('drive-since-charge-zero', formatDistance(NaN));
      text('drive-since-charge-reserve', formatDistance(NaN));
      text('drive-charge-note', incomplete
        ? tr('Ein Teil der Fahrt wurde offline aufgezeichnet. Verbrauch und Reichweite werden deshalb nicht berechnet.')
        : tr('Die nächste qualifizierte Ladung setzt die Referenz'));
      return;
    }
    text('drive-charge-summary', `${referenceSoc.toFixed(0)} % → ${soc.toFixed(0)} % · ${socUsed.toFixed(0)} ${tr('SOC-Punkte')}`);
    text('drive-charge-soc', new Date(reference.at).toLocaleDateString(locale(), {
      day: '2-digit', month: '2-digit', year: '2-digit'
    }));
    text('drive-since-charge-distance', window.MOTUnits?.distance(distance, unitSystem(), locale(), 0) || '-- km');
    if (!ready) {
      text('drive-since-charge-zero', window.MOTUnits?.distance(NaN, unitSystem(), locale(), 0) || '-- km');
      text('drive-since-charge-reserve', window.MOTUnits?.distance(NaN, unitSystem(), locale(), 0) || '-- km');
      text('drive-charge-note', tr('Hochrechnung ab 5 km und 5 verbrauchten SOC-Punkten'));
      return;
    }
    const kmPerSoc = distance / socUsed;
    text('drive-since-charge-zero', window.MOTUnits?.distance(Math.round(kmPerSoc * referenceSoc), unitSystem(), locale(), 0) || '-- km');
    text('drive-since-charge-reserve', window.MOTUnits?.distance(Math.round(kmPerSoc * Math.max(0, referenceSoc - reserve)), unitSystem(), locale(), 0) || '-- km');
    text('drive-charge-note', tr('Hochrechnung aus der Fahrt seit dem letzten Ladeende'));
  }

  function renderTripResetReference() {
    const summary = state.journey?.driveSinceTripReset;
    const distance = number(summary?.distanceKm);
    const consumption = number(summary?.consumptionKwhPer100Km);
    const duration = number(summary?.durationMinutes);
    text('drive-trip-reset-distance', formatDistance(distance));
    text('drive-trip-reset-consumption', efficiency(consumption));
    text('drive-trip-reset-time', Number.isFinite(duration) ? `${Math.max(0, Math.round(duration))} min` : '--');
    text('drive-trip-reset-note', Number.isFinite(number(summary?.referenceAt))
      ? `${tr('Erkannt am')} ${new Date(number(summary.referenceAt)).toLocaleString(locale())}`
      : tr('Wird nach dem nächsten erkannten Zurücksetzen des Microlino-Tripzählers berechnet'));
  }

  function appendLivePoint() {
    if (!state.journey?.active) return;
    const speed = number(state.values['display/speed_kmh'] ?? state.values['display/speed']);
    const power = powerValue();
    if (!Number.isFinite(speed) && !Number.isFinite(power)) return;
    const now = Date.now();
    const points = state.journey.points ||= [];
    const last = points[points.length - 1];
    if (last && now - last.ts < 4000) return;
    points.push({ ts: now, ...(Number.isFinite(speed) ? { speed } : {}), ...(Number.isFinite(power) ? { power } : {}) });
    if (points.length > 1500) points.splice(0, points.length - 1500);
  }

  function renderChart() {
    const canvas = $('drive-chart'), box = canvas.getBoundingClientRect(), ratio = window.devicePixelRatio || 1;
    canvas.width = Math.max(1, Math.round(box.width * ratio)); canvas.height = Math.max(1, Math.round(box.height * ratio));
    const ctx = canvas.getContext('2d'); ctx.scale(ratio, ratio); ctx.clearRect(0, 0, box.width, box.height);
    const points = state.journey?.points || [];
    const hasJourney = state.journey?.available === true || state.journey?.active === true;
    const historical = hasJourney && state.journey?.active !== true;
    document.querySelector('.journey-card')?.setAttribute('data-history', historical ? 'true' : 'false');
    text('drive-journey-mode', tr(state.journey?.active ? 'Aktuelle Fahrt' : (hasJourney ? 'Letzte Fahrt' : 'Aktuelle Fahrt')));
    text('drive-journey-title', state.journey?.active
      ? `${tr('Seit')} ${new Date(state.journey.startedAt).toLocaleTimeString(locale(), { hour: '2-digit', minute: '2-digit' })}`
      : (hasJourney
        ? `${tr('Beendet um')} ${new Date(state.journey.endedAt).toLocaleTimeString(locale(), { hour: '2-digit', minute: '2-digit' })}`
        : tr('Keine laufende Fahrt')));
    text('drive-speed', speed(number(state.values['display/speed_kmh'] ?? state.values['display/speed'])));
    if (!hasJourney || !points.length) { ctx.fillStyle=chartColor('--muted');ctx.textAlign='center';ctx.fillText(tr('Noch keine Fahrdaten'),box.width/2,box.height/2);return; }
    const pad=24,w=box.width-pad*2,h=box.height-pad*2,min=state.journey.startedAt,max=Math.max(state.journey.active ? Date.now() : state.journey.endedAt,min+60000);
    const x=ts=>pad+(ts-min)/(max-min)*w, zero=pad+h*.62, powerScale=(h*.35)/20000, speedScale=(h*.5)/Math.max(60,...points.map(p=>number(p.speed)||0));
    ctx.strokeStyle=document.documentElement.dataset.driveTheme === 'light' ? '#aebdca' : '#29425b';ctx.beginPath();ctx.moveTo(pad,zero);ctx.lineTo(pad+w,zero);ctx.stroke();
    const powerPoints=points.filter(p=>Number.isFinite(number(p.power)));
    const powerY=value=>zero-Math.max(-h*.35,Math.min(h*.35,value*powerScale));
    const powerColor=value=>value<0?chartColor('--green'):value>10000?chartColor('--red'):value>3000?chartColor('--amber'):chartColor('--green');
    const powerBarWidth=Math.max(3,Math.min(8,w/Math.max(45,powerPoints.length*1.6)));
    powerPoints.forEach(point=>{
      const value=number(point.power),px=x(point.ts),py=powerY(value);
      ctx.fillStyle=powerColor(value);
      ctx.fillRect(px-powerBarWidth/2,Math.min(zero,py),powerBarWidth,Math.max(2,Math.abs(zero-py)));
    });
    ctx.strokeStyle=chartColor('--cyan');ctx.lineWidth=3;ctx.beginPath();let previous=null;
    points.forEach(p=>{if(!Number.isFinite(number(p.speed)))return;const px=x(p.ts),py=zero-number(p.speed)*speedScale;const gap=previous&&p.ts-previous.ts>150000;if(!previous||gap)ctx.moveTo(px,py);else ctx.lineTo(px,py);previous=p;});ctx.stroke();
  }

  function render() { renderPower(); renderAccess(); renderRange(); renderDistance(); renderTripResetReference(); renderChargeReference(); appendLivePoint(); renderChart(); }
  function onMessage(topic, payload, metadata) {
    const key=topic.split('/').slice(2).join('/'); let value=payload;
    if(payload==='true'||payload==='false')value=payload==='true';else if(payload!==''&&Number.isFinite(Number(payload)))value=Number(payload);else{try{value=JSON.parse(payload);}catch{}}
    state.values[key]=value; if(metadata)state.metadata[key]=metadata; render();
  }
  function mergeJourney(incoming) {
    if (!incoming?.journeyId || incoming.journeyId !== state.journey?.journeyId) return incoming;
    const points = new Map((state.journey.points || []).map(point => [Number(point.ts), { ...point }]));
    (incoming.points || []).forEach(point => {
      const timestamp = Number(point.ts);
      points.set(timestamp, { ...(points.get(timestamp) || {}), ...point, ts: timestamp });
    });
    return { ...state.journey, ...incoming, points: [...points.values()].sort((a, b) => a.ts - b.ts).slice(-1500) };
  }
  function normalizeJourneyHistory(journey) {
    if (!journey) return journey;
    return {
      ...journey,
      points: (journey.points || []).map(point => ({
        ...point,
        // AWS History stores charging/power_signed in 0.1 kW. The live
        // driving value is bms/vehicle_power_w in W; normalize both to W.
        ...(Number.isFinite(number(point.power)) ? { power: number(point.power) * 100 } : {})
      }))
    };
  }
  async function loadJourney() { state.journey=mergeJourney(normalizeJourneyHistory(await state.provider.getCurrentJourney()));render(); }
  async function loadPreferences() {
    if (!state.provider || !state.vehicleId) return;
    const preferences = await state.provider.getNotificationPreferences();
    state.preferences = preferences || {};
    render();
  }
  async function selectVehicle(vehicleId) {
    if (!vehicleId) return;
    state.portal?.setVehicle(vehicleId);
    if ($('drive-vehicle')) $('drive-vehicle').value = vehicleId;
    state.vehicleId=vehicleId;state.values={};state.metadata={};state.journey=null;await state.provider.selectVehicle(vehicleId);
    const [prefs,forecast,journey]=await Promise.allSettled([state.provider.getNotificationPreferences(),state.provider.getRangeForecast(),state.provider.getCurrentJourney()]);
    state.preferences=prefs.status==='fulfilled'?prefs.value:{};state.forecast=forecast.status==='fulfilled'?forecast.value.rangeForecast:null;state.journey=journey.status==='fulfilled'?mergeJourney(normalizeJourneyHistory(journey.value)):{active:false,points:[]};render();
  }
  async function bootstrap() {
    if(!auth?.isConfigured())throw new Error('Cognito ist nicht konfiguriert.');await auth.restoreSession();
    if(!auth.isAuthenticated()){text('drive-status','Nicht angemeldet');return;}
    state.portal=await window.MOTPortalState?.create?.(auth);state.portal?.rememberScreen('drive');state.portal?.updateLinks();
    state.provider=window.MOTDataProviders.create('aws-backend',{config:{...(cfg.awsBackend||{}),vehicleId:cfg.mqtt?.vehicleId||'pioneer',getAccessToken:auth.getAccessToken,onUnauthorized:()=>location.reload()}});
    const vehicles=await state.provider.getVehicles();if(!vehicles.length)throw new Error('Kein Fahrzeug zugeordnet.');
    const select=$('drive-vehicle');vehicles.forEach(vehicle=>{const option=document.createElement('option');option.value=vehicle.vehicleId;option.textContent=vehicle.vehicleId;select.appendChild(option);});
    $('drive-denied').hidden=true;$('drive-content').hidden=false;text('drive-status','Live · fahrtenbezogen');await requestWakeLock();
    state.layout=window.MOTDashboardLayout?.create?.({portal:state.portal,page:'drive',breakpoint:900,toolbarParent:'.drive-shell',containers:[{id:'sections',selector:'#drive-content'}]});
    state.provider.start({onMessage,onSnapshot:snapshot=>{state.values={...state.values,...snapshot.values};state.metadata={...state.metadata,...snapshot.metadata};render();},onConnection:connected=>text('drive-status',connected?'Live · fahrtenbezogen':'Verbindung unterbrochen'),onError:console.warn});
    await selectVehicle(state.portal?.resolveVehicle(vehicles,vehicles[0].vehicleId)||vehicles[0].vehicleId);window.setInterval(loadJourney,60000);
  }
  $('drive-login')?.addEventListener('click',()=>auth.login({remember:true}));$('drive-vehicle')?.addEventListener('change',event=>selectVehicle(event.target.value));$('drive-wake-lock')?.addEventListener('click',toggleWakeLock);$('drive-theme-toggle')?.addEventListener('click',toggleDriveTheme);window.addEventListener('resize',renderChart);
  document.addEventListener('visibilitychange',()=>{
    if(document.visibilityState!=='visible')return;
    if(state.wakeLockWanted)requestWakeLock();
    loadPreferences().catch(error=>console.warn('MOT drive preferences refresh failed',error));
  });
  window.addEventListener('pagehide',()=>{state.wakeLock?.release().catch(()=>{});state.wakeLock=null;});
  window.addEventListener('mot-language-change',render);
  window.addEventListener('mot-language-change',()=>applyDriveTheme(document.documentElement.dataset.driveTheme));
  window.addEventListener('mot-language-change',renderWakeLock);
  applyDriveTheme(storedDriveTheme());
  renderWakeLock();
  bootstrap().catch(error=>{text('drive-status','Nicht verfügbar');text('drive-denied-message',error.message||'Fahrtansicht nicht verfügbar.');});
})();
