(function () {
  'use strict';

  const STORAGE_VERSION = 1;
  const STORAGE_PREFIX = `mot.portal.v${STORAGE_VERSION}`;
  const SCREEN_PATHS = Object.freeze({
    main: './',
    drive: 'drive/',
    settings: 'settings/',
    lite: 'lite/',
    'lite-drive': 'lite/drive/',
    'abrp-soc': 'abrp-soc/'
  });

  function decodeClaims(token) {
    try {
      const part = String(token || '').split('.')[1];
      if (!part) return {};
      const normalized = part.replace(/-/g, '+').replace(/_/g, '/');
      const padded = normalized.padEnd(Math.ceil(normalized.length / 4) * 4, '=');
      return JSON.parse(decodeURIComponent(Array.from(atob(padded), char =>
        `%${char.charCodeAt(0).toString(16).padStart(2, '0')}`).join('')));
    } catch (_error) {
      return {};
    }
  }

  function safeRead(storage, key) {
    try { return storage.getItem(key); } catch (_error) { return null; }
  }

  function safeWrite(storage, key, value) {
    try { storage.setItem(key, value); return true; } catch (_error) { return false; }
  }

  async function create(auth) {
    const token = await auth?.getAccessToken?.();
    const claims = decodeClaims(token);
    const subject = String(claims.sub || claims.username || claims['cognito:username'] || 'local');
    const prefix = `${STORAGE_PREFIX}.${subject}`;
    const key = name => `${prefix}.${name}`;

    function storedVehicle() {
      return String(safeRead(localStorage, key('vehicle')) || '').trim();
    }

    function setVehicle(vehicleId) {
      const value = String(vehicleId || '').trim();
      if (!value) return;
      safeWrite(localStorage, key('vehicle'), value);
      updateLinks(value);
    }

    function resolveVehicle(vehicles, fallback = '') {
      const allowed = new Set((vehicles || []).map(vehicle => String(vehicle.vehicleId || '')).filter(Boolean));
      const requested = String(new URLSearchParams(location.search).get('vehicle') || '').trim();
      const candidates = [requested, storedVehicle(), String(fallback || '').trim()];
      const selected = candidates.find(candidate => allowed.has(candidate))
        || (vehicles?.[0] && String(vehicles[0].vehicleId || ''));
      if (selected) setVehicle(selected);
      return selected || '';
    }

    function updateLinks(vehicleId = storedVehicle()) {
      document.querySelectorAll('[data-portal-screen]').forEach(link => {
        const screen = String(link.dataset.portalScreen || '');
        const path = String(link.dataset.portalPath || link.getAttribute('href') || '');
        if (!SCREEN_PATHS[screen] || !path) return;
        const url = new URL(path, location.href);
        url.searchParams.set('view', screen);
        if (vehicleId) url.searchParams.set('vehicle', vehicleId);
        link.href = url.href;
      });
    }

    function rememberScreen(screen) {
      if (!SCREEN_PATHS[screen]) return;
      safeWrite(localStorage, key('screen'), screen);
      safeWrite(sessionStorage, key('resume-consumed'), '1');
    }

    function resumeFromMain(options = {}) {
      const query = new URLSearchParams(location.search);
      if (query.has('view') || (!options.afterLogin && safeRead(sessionStorage, key('resume-consumed')) === '1')) return false;
      safeWrite(sessionStorage, key('resume-consumed'), '1');
      const screen = String(safeRead(localStorage, key('screen')) || 'main');
      if (!SCREEN_PATHS[screen] || screen === 'main') return false;
      const url = new URL(SCREEN_PATHS[screen], location.href);
      const vehicleId = storedVehicle();
      url.searchParams.set('view', screen);
      if (vehicleId) url.searchParams.set('vehicle', vehicleId);
      location.replace(url.href);
      return true;
    }

    return Object.freeze({
      subject,
      resolveVehicle,
      setVehicle,
      storedVehicle,
      updateLinks,
      rememberScreen,
      resumeFromMain,
      readPreference(name) { return safeRead(localStorage, key(`preference.${name}`)); },
      writePreference(name, value) { return safeWrite(localStorage, key(`preference.${name}`), value); }
    });
  }

  window.MOTPortalState = Object.freeze({ create });
})();
