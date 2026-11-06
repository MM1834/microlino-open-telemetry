(function () {
  'use strict';
  const cfg = window.MOT_CONFIG || {};
  const auth = window.MOTAuth?.create({ config: cfg.auth || {} });
  const $ = id => document.getElementById(id);
  const state = { provider: null, portal: null, vehicleId: null, busy: false };

  function showDenied(message, signedOut = false) {
    $('abrp-entry').hidden = true;
    $('abrp-denied').hidden = false;
    $('abrp-denied-message').textContent = message;
    $('abrp-login').hidden = !signedOut;
    $('abrp-logout').hidden = signedOut;
    $('abrp-auth-status').textContent = signedOut ? 'Nicht angemeldet' : 'Nicht verfügbar';
  }

  function renderStatus(status) {
    if (!status?.enabled) {
      showDenied('Die manuelle ABRP-SOC-Eingabe ist für dieses Fahrzeug nicht freigegeben.');
      return;
    }
    $('abrp-denied').hidden = true;
    $('abrp-entry').hidden = false;
    $('abrp-logout').hidden = false;
    $('abrp-auth-status').textContent = 'Angemeldet';
    $('abrp-vehicle').textContent = status.vehicleId;
    const hasSoc = Number.isFinite(Number(status.soc));
    $('abrp-last').hidden = !hasSoc;
    if (hasSoc) {
      $('abrp-last-soc').textContent = `${Number(status.soc).toFixed(1)} %`;
      $('abrp-last-time').textContent = status.enteredAt
        ? `· ${new Date(status.enteredAt).toLocaleString()}` : '';
      $('abrp-soc').value = Number(status.soc).toFixed(1);
    }
  }

  async function loadStatus() {
    try {
      renderStatus(await state.provider.getAbrpManualSoc());
    } catch (error) {
      showDenied(error?.status === 404
        ? 'Die manuelle ABRP-SOC-Eingabe ist für dieses Fahrzeug nicht freigegeben.'
        : (error?.message || 'ABRP-Status konnte nicht geladen werden.'));
    }
  }

  async function save(event) {
    event.preventDefault();
    if (state.busy) return;
    const soc = Number($('abrp-soc').value);
    if (!Number.isFinite(soc) || soc < 0 || soc > 100) {
      $('abrp-status').textContent = 'Bitte einen SOC zwischen 0 und 100 % eingeben.';
      return;
    }
    state.busy = true;
    $('abrp-save').disabled = true;
    $('abrp-status').textContent = 'SOC wird gespeichert…';
    try {
      const status = await state.provider.saveAbrpManualSoc(soc);
      renderStatus(status);
      $('abrp-status').textContent = `${Number(status.soc).toFixed(1)} % gespeichert und für die ABRP-Übertragung bereit.`;
      $('abrp-soc').focus();
      $('abrp-soc').select();
    } catch (error) {
      $('abrp-status').textContent = error?.message || 'SOC konnte nicht gespeichert werden.';
    } finally {
      state.busy = false;
      $('abrp-save').disabled = false;
    }
  }

  async function bootstrap() {
    if (!auth) return showDenied('Anmeldung ist nicht konfiguriert.');
    await auth.restoreSession();
    if (!auth.isAuthenticated()) return showDenied('Bitte zuerst anmelden.', true);
    state.portal = await window.MOTPortalState?.create?.(auth);
    state.portal?.rememberScreen('abrp-soc');
    state.provider = window.MOTDataProviders.create('aws-backend', { config: {
      ...(cfg.awsBackend || {}),
      getAccessToken: auth.getAccessToken,
      onUnauthorized: () => showDenied('Sitzung abgelaufen – bitte erneut anmelden.', true)
    } });
    const vehicles = await state.provider.getVehicles();
    state.vehicleId = state.portal?.resolveVehicle(vehicles, vehicles[0]?.vehicleId) || vehicles[0]?.vehicleId;
    if (!state.vehicleId) return showDenied('Kein Fahrzeug zugewiesen.');
    await state.provider.selectVehicle(state.vehicleId);
    state.portal?.setVehicle(state.vehicleId);
    await loadStatus();
  }

  $('abrp-form')?.addEventListener('submit', save);
  $('abrp-login')?.addEventListener('click', () => auth?.login());
  $('abrp-logout')?.addEventListener('click', () => auth?.logout());
  bootstrap().catch(error => showDenied(error?.message || 'ABRP-Seite konnte nicht geladen werden.'));
})();
