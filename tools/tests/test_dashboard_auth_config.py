from pathlib import Path
import unittest


ROOT = Path(__file__).resolve().parents[2]
AUTH_MANAGER = ROOT / "build/dashboard/current/js/auth/auth-manager.js"
CONFIG_EXAMPLE = ROOT / "build/dashboard/current/config.example.js"
BETA_CONFIG_EXAMPLE = ROOT / "build/dashboard/current/config.beta.example.js"
PRODUCTION_CONFIG_EXAMPLE = ROOT / "build/dashboard/current/config.production.example.js"
EFFECTIVE_CONFIG = ROOT / "build/dashboard/current/config.js"
CALLBACK_PAGE = ROOT / "build/dashboard/current/callback/index.html"


class DashboardLogoutConfigurationTests(unittest.TestCase):
    def test_logout_uses_dedicated_registered_uri(self) -> None:
        source = AUTH_MANAGER.read_text(encoding="utf-8")
        self.assertIn("!config.logoutUri", source)
        self.assertIn("logout_uri: config.logoutUri", source)
        self.assertNotIn("logout_uri: config.redirectUri", source)

    def test_example_separates_callback_and_logout_destinations(self) -> None:
        source = CONFIG_EXAMPLE.read_text(encoding="utf-8")
        self.assertIn('redirectUri: "https://YOUR_DASHBOARD_URL/callback"', source)
        self.assertIn('logoutUri: "https://YOUR_DASHBOARD_URL/"', source)

    def test_beta_config_uses_exact_hosted_paths(self) -> None:
        source = BETA_CONFIG_EXAMPLE.read_text(encoding="utf-8")
        self.assertIn(
            'redirectUri: "https://www.microlino-open-telemetry.ch/motbeta/callback/"',
            source,
        )
        self.assertIn(
            'logoutUri: "https://www.microlino-open-telemetry.ch/motbeta/"',
            source,
        )
        self.assertNotIn("localhost", source)

    def test_production_config_matches_effective_dashboard_urls(self) -> None:
        source = PRODUCTION_CONFIG_EXAMPLE.read_text(encoding="utf-8")
        self.assertIn(
            'redirectUri: "https://www.microlino-open-telemetry.ch/dashboard/"',
            source,
        )
        self.assertIn(
            'logoutUri: "https://www.microlino-open-telemetry.ch/dashboard/"',
            source,
        )
        self.assertNotIn("localhost", source)
        self.assertNotIn("/motbeta/", source)

    def test_callback_preserves_portal_subdirectory(self) -> None:
        source = CALLBACK_PAGE.read_text(encoding="utf-8")
        self.assertIn("window.location.pathname.replace", source)
        self.assertIn("/callback(?:\\/index\\.html)?\\/?$/", source)
        self.assertNotIn("window.location.replace('/'", source)

    def test_auth_manager_keeps_motbeta_login_inside_beta_path(self) -> None:
        source = AUTH_MANAGER.read_text(encoding="utf-8")
        self.assertIn("window.location.pathname.startsWith('/motbeta/')", source)
        self.assertIn("`${window.location.origin}/motbeta/callback/`", source)
        self.assertIn("`${window.location.origin}/motbeta/`", source)


class DashboardRevocationTests(unittest.TestCase):
    def test_provider_resynchronizes_assignments_and_stops_live_connection(self) -> None:
        source = (ROOT / "build/dashboard/current/js/providers/aws-backend-provider.js").read_text(
            encoding="utf-8"
        )
        self.assertIn("async function syncVehicles(callbacks)", source)
        self.assertIn("if (!exists) activeVehicleId = vehicles[0]?.vehicleId || null", source)
        self.assertIn("liveClient?.stop()", source)
        self.assertIn("Keine aktive Fahrzeugzuordnung", source)
        self.assertIn("window.setInterval(() => refresh(callbacks)", source)

    def test_dashboard_cache_busts_revocation_aware_provider(self) -> None:
        source = (ROOT / "build/dashboard/current/index.html").read_text(encoding="utf-8")
        self.assertIn("aws-backend-provider.js?v=20260917-usbdiag1", source)
        self.assertIn("app.js?v=20261001-layout-fix2", source)


class DashboardTouchMapInteractionTests(unittest.TestCase):
    def test_touch_map_requires_deliberate_activation_independent_of_layout(self) -> None:
        html = (ROOT / "build/dashboard/current/index.html").read_text(encoding="utf-8")
        css = (ROOT / "build/dashboard/current/css/location-map.css").read_text(encoding="utf-8")
        app = (ROOT / "build/dashboard/current/js/app.js").read_text(encoding="utf-8")

        self.assertIn('id="location-map-interaction"', html)
        self.assertIn('id="location-map-activate"', html)
        self.assertIn('aria-pressed="false"', html)
        self.assertIn(".location-map-interaction.requires-activation:not(.is-interactive) .location-map-frame", css)
        self.assertIn(".location-map-interaction.requires-activation .location-map-activate", css)
        self.assertIn("pointer-events:none", css)
        self.assertNotIn("@media (max-width:900px)", css)
        self.assertIn("function setLocationMapInteractive(active)", app)
        self.assertIn("function syncLocationMapInputMode()", app)
        self.assertIn("'(pointer: coarse), (hover: none)'", app)
        self.assertIn("'requires-activation'", app)
        self.assertIn("!interaction.contains(event.target)", app)
        self.assertIn("protectedMapInputQuery.addEventListener('change', syncLocationMapInputMode)", app)
        self.assertIn("protectedMapInputQuery.addListener?.(syncLocationMapInputMode)", app)


class DashboardNotificationSettingsTests(unittest.TestCase):
    def test_portal_exposes_vehicle_scoped_email_settings(self) -> None:
        dashboard = (ROOT / "build/dashboard/current/index.html").read_text(encoding="utf-8")
        html = (ROOT / "build/dashboard/current/settings/index.html").read_text(encoding="utf-8")
        i18n_js = (ROOT / "build/dashboard/current/js/i18n.js").read_text(encoding="utf-8")
        self.assertIn('href="settings/"', dashboard)
        self.assertIn('data-settings-nav hidden', dashboard)
        self.assertNotIn('id="notification-form"', dashboard)
        css = (ROOT / "build/dashboard/current/css/dashboard.css").read_text(encoding="utf-8")
        self.assertIn(".settings-page .settings-topbar{position:static;order:0", css)
        self.assertIn('id="notification-form"', html)
        self.assertIn('id="settings-vehicle"', html)
        self.assertIn('id="notification-threshold"', html)
        self.assertIn('id="notification-email"', html)
        self.assertIn('id="notification-language"', html)
        self.assertIn('Notification language', i18n_js)
        self.assertIn('Langue des notifications', i18n_js)
        self.assertIn('Lingua delle notifiche', i18n_js)
        self.assertIn('id="notification-journey-email-enabled"', html)
        self.assertIn('id="notification-daily-summary-email-enabled"', html)
        self.assertIn('id="notification-supply-email-enabled"', html)
        self.assertIn('id="notification-supply-sms-enabled"', html)
        self.assertIn('id="notification-charging-stop-email-enabled"', html)
        self.assertIn('id="notification-charging-summary-email-enabled"', html)
        self.assertIn('id="notification-charging-stop-threshold"', html)
        self.assertIn('id="range-km-at-100"', html)
        self.assertIn('id="range-reserve-soc"', html)
        self.assertIn("nach mindestens 45 Sekunden Ladezeit", html)
        self.assertIn("mindestens 60 Sekunden stoppt", html)
        self.assertIn("Zusammenfassung geeigneter Fahrten per E-Mail", html)
        self.assertIn('id="notification-sms-enabled" type="checkbox" disabled', html)
        self.assertIn("Persönlich · fahrzeugbezogen", html)
        self.assertIn("AWS Notifications", html)
        self.assertIn("Confirm subscription", html)
        self.assertIn("prüfen Sie deshalb auch den Spam-Ordner", html)
        self.assertIn('id="notification-email-confirmation-help"', html)

    def test_provider_uses_separate_notification_api(self) -> None:
        provider = (ROOT / "build/dashboard/current/js/providers/aws-backend-provider.js").read_text(
            encoding="utf-8"
        )
        self.assertIn("notificationApiBaseUrl", provider)
        self.assertIn("async getNotificationPreferences()", provider)
        self.assertIn("async saveNotificationPreferences(preferences)", provider)

        for config in (CONFIG_EXAMPLE, BETA_CONFIG_EXAMPLE, PRODUCTION_CONFIG_EXAMPLE):
            self.assertIn("notificationApiBaseUrl:", config.read_text(encoding="utf-8"))

    def test_read_requests_retry_transient_capacity_failures(self) -> None:
        provider = (ROOT / "build/dashboard/current/js/providers/aws-backend-provider.js").read_text(
            encoding="utf-8"
        )
        self.assertIn("const RETRYABLE_HTTP_STATUS = new Set([429, 500, 502, 503, 504])", provider)
        self.assertIn("async function fetchWithRetry", provider)
        self.assertIn("250 * (2 ** attempt)", provider)
        self.assertIn("method === 'GET'", provider)

    def test_email_and_sms_status_load_independently(self) -> None:
        app = (ROOT / "build/dashboard/current/js/settings.js").read_text(encoding="utf-8")
        self.assertIn("await Promise.allSettled", app)
        self.assertIn("SMS-Status vorübergehend nicht verfügbar.", app)
        self.assertIn("Ein Teil der Einstellungen ist vorübergehend nicht verfügbar.", app)
        self.assertNotIn("const [preferences, smsStatus] = await Promise.all([", app)

    def test_app_loads_and_saves_for_selected_vehicle(self) -> None:
        app = (ROOT / "build/dashboard/current/js/settings.js").read_text(encoding="utf-8")
        self.assertIn("async function loadPreferences", app)
        self.assertIn("async function savePreferences", app)
        self.assertIn("state.vehicleId", app)
        self.assertIn("getNotificationPreferences", app)
        self.assertIn("saveNotificationPreferences", app)
        self.assertIn("journeyEmailEnabled: $('notification-journey-email-enabled').checked", app)
        self.assertIn("dailySummaryEmailEnabled: $('notification-daily-summary-email-enabled').checked", app)
        self.assertIn("supplyUndervoltageEmailEnabled: $('notification-supply-email-enabled').checked", app)
        self.assertIn("supplyUndervoltageSmsEnabled: $('notification-supply-sms-enabled').checked", app)
        self.assertIn("chargingStopEmailEnabled: $('notification-charging-stop-email-enabled').checked", app)
        self.assertIn("chargingSummaryEmailEnabled: $('notification-charging-summary-email-enabled').checked", app)
        self.assertIn("chargingStopThreshold: Number($('notification-charging-stop-threshold').value)", app)
        self.assertIn("rangeKmAt100: canonicalRangeKm()", app)
        self.assertIn("rangeReserveSoc: Number($('range-reserve-soc').value)", app)
        self.assertIn("unitSystem: $('unit-system').value || 'metric'", app)
        self.assertIn("Für Ladestopp-Meldungen zuerst den E-Mail-Kanal aktivieren.", app)
        self.assertIn("Für Fahrtzusammenfassungen zuerst den E-Mail-Kanal aktivieren.", app)
        self.assertIn("Für Unterspannungs-Meldungen zuerst den E-Mail-Kanal aktivieren.", app)
        self.assertIn("system/supply_voltage", app)
        self.assertIn("system/supply_undervoltage", app)
        html = (ROOT / "build/dashboard/current/settings/index.html").read_text(encoding="utf-8")
        self.assertIn("Pro durchgehend eingesteckter Ladesession", html)
        self.assertIn("Ausstecken und erneutes Einstecken", html)
        self.assertIn("Solar-Nulleinspeisung", html)
        self.assertIn("email.dataset.confirmedEmail", app)
        self.assertIn("help.hidden = stillConfirmed", app)
        self.assertIn("addEventListener('input', updateEmailConfirmationHelp)", app)


class DashboardAdapterInformationTests(unittest.TestCase):
    def test_settings_loads_rev17_adapter_state_for_selected_vehicle(self) -> None:
        html = (ROOT / "build/dashboard/current/settings/index.html").read_text(encoding="utf-8")
        app = (ROOT / "build/dashboard/current/js/settings.js").read_text(encoding="utf-8")
        provider = (ROOT / "build/dashboard/current/js/providers/aws-backend-provider.js").read_text(encoding="utf-8")
        css = (ROOT / "build/dashboard/current/css/dashboard.css").read_text(encoding="utf-8")

        self.assertIn('id="adapter-information"', html)
        self.assertIn('id="adapter-device-id"', html)
        self.assertIn('id="adapter-board"', html)
        self.assertIn('id="adapter-firmware"', html)
        self.assertIn('id="adapter-can1"', html)
        self.assertIn('id="adapter-can2"', html)
        self.assertIn('id="adapter-ip-address"', html)
        self.assertGreater(html.index('id="adapter-information"'), html.index('id="notification-form"'))
        self.assertIn(".settings-page #adapter-information{order:2}", css)
        self.assertIn("async getSnapshot()", provider)
        self.assertIn("/snapshot`);", provider)
        self.assertIn("system/device_id", app)
        self.assertIn("system/board", app)
        self.assertIn("system/firmware_version", app)
        self.assertIn("system/can1_profile", app)
        self.assertIn("system/can2_profile", app)
        self.assertIn("system/ip_address", app)
        self.assertIn("Promise.all([loadPreferences(), loadAdapterInformation()])", app)
        self.assertIn("renderAdapterInformation(null", app)

    def test_sms_save_captures_opt_in_before_busy_render_and_hides_code(self) -> None:
        app = (ROOT / "build/dashboard/current/js/settings.js").read_text(encoding="utf-8")
        html = (ROOT / "build/dashboard/current/settings/index.html").read_text(encoding="utf-8")
        capture = app.index("const requested = {")
        busy = app.index("setBusy(true);", capture)
        self.assertLess(capture, busy)
        self.assertIn("saveNotificationPreferences(requested)", app)
        self.assertIn("state.smsStatus.smsEnabled = result.smsEnabled === true", app)
        self.assertIn("notification-sms-confirmation-fields", html)
        self.assertIn("status?.verificationStatus !== 'PENDING'", app)

    def test_dashboard_still_applies_range_preferences_without_settings_form(self) -> None:
        app = (ROOT / "build/dashboard/current/js/app.js").read_text(encoding="utf-8")
        self.assertIn("if (!$('settings'))", app)
        self.assertIn("state.rangeKmAt100 = Number(preferences.rangeKmAt100", app)
        self.assertIn("state.rangeReserveSoc = Number(preferences.rangeReserveSoc", app)


class DashboardFreshnessTests(unittest.TestCase):
    def test_soc_history_supports_optional_internal_soc(self) -> None:
        history = (ROOT / "build/dashboard/current/js/history/history-chart.js").read_text()
        html = (ROOT / "build/dashboard/current/index.html").read_text()
        self.assertIn('field:"socInternal"', history)
        self.assertIn('label:"Interner SoC"', history)
        self.assertIn("secondaryPoints", history)
        self.assertIn("optionaler interner Standard-CAN-SoC", html)

    def test_live_channel_is_distinct_from_obd2_value_freshness(self) -> None:
        app = (ROOT / "build/dashboard/current/js/app.js").read_text()
        html = (ROOT / "build/dashboard/current/index.html").read_text()
        provider = (ROOT / "build/dashboard/current/js/providers/aws-backend-provider.js").read_text()
        self.assertIn("Live-Kanal", html)
        self.assertIn('id="soc-updated"', html)
        self.assertIn("OBD2_FRESHNESS_KEYS", app)
        self.assertIn("updateObd2Freshness()", app)
        self.assertIn("snapshot.metadata?.[key]", provider)
        self.assertIn("{ receivedAt: message.receivedAt }", provider)
        self.assertIn("Stand: ${relativeTime(receivedAt)} · ${stateLabel}", app)

    def test_adapter_connection_is_distinct_from_fresh_can_telemetry(self) -> None:
        app = (ROOT / "build/dashboard/current/js/app.js").read_text()
        css = (ROOT / "build/dashboard/current/css/dashboard.css").read_text()
        self.assertIn("ADAPTER_FRESHNESS_KEYS", app)
        self.assertIn("state.adapterLastSeenMs", app)
        self.assertIn("Adapter verbunden", app)
        self.assertIn("Sendet Daten", app)
        self.assertIn("dotEl.classList.add('connected')", app)
        self.assertIn(".vehicle-dot.connected", css)

    def test_charging_and_power_card_marks_stale_topic_values(self) -> None:
        app = (ROOT / "build/dashboard/current/js/app.js").read_text()
        html = (ROOT / "build/dashboard/current/index.html").read_text()
        css = (ROOT / "build/dashboard/current/css/dashboard.css").read_text()
        self.assertIn('id="power-updated"', html)
        self.assertIn("CHARGING_FRESHNESS_KEYS", app)
        self.assertIn("POWER_FRESHNESS_KEYS", app)
        self.assertIn("function updatePowerFreshness()", app)
        self.assertIn("Date.now() - receivedAt > VEHICLE_ONLINE_MS", app)
        self.assertIn("Nicht aktuell · letzter Messpunkt ${formatFreshnessTime(receivedAt)}", app)
        self.assertIn("classList.toggle('is-data-stale', stale)", app)
        self.assertIn(".overview-charging.is-data-stale", css)


class DashboardOnboardingTests(unittest.TestCase):
    def test_empty_assignment_exposes_claim_form(self) -> None:
        provider = (ROOT / "build/dashboard/current/js/providers/aws-backend-provider.js").read_text()
        app = (ROOT / "build/dashboard/current/js/app.js").read_text()
        html = (ROOT / "build/dashboard/current/index.html").read_text()
        self.assertIn("callbacks.onOnboardingRequired?.(true)", provider)
        self.assertIn("async claimVehicle(claim)", provider)
        self.assertIn("'/api/onboarding/claim'", provider)
        self.assertIn("onOnboardingRequired: required => renderOnboarding(required)", app)
        self.assertIn('id="onboarding-form"', html)
        self.assertIn('type="password"', html)

    def test_existing_account_can_expand_additional_vehicle_claim_form(self) -> None:
        app = (ROOT / "build/dashboard/current/js/app.js").read_text()
        html = (ROOT / "build/dashboard/current/index.html").read_text()
        self.assertIn('id="vehicle-add"', html)
        self.assertIn("state.onboardingExpanded", app)
        self.assertIn("function toggleOnboarding()", app)
        self.assertIn("Boolean(state.dataProvider?.claimVehicle)", app)
        self.assertIn("Weiteres Fahrzeug hinzufügen", app)
        self.assertIn("Bestehende Fahrzeuge bleiben zugewiesen", app)
        self.assertIn("$('vehicle-add')?.addEventListener('click', toggleOnboarding)", app)

    def test_example_has_separate_onboarding_api(self) -> None:
        source = CONFIG_EXAMPLE.read_text(encoding="utf-8")
        self.assertIn("onboardingApiBaseUrl:", source)

    def test_admin_claim_ui_requires_token_group_and_backend(self) -> None:
        auth = (ROOT / "build/dashboard/current/js/auth/auth-manager.js").read_text()
        app = (ROOT / "build/dashboard/current/js/app.js").read_text()
        html = (ROOT / "build/dashboard/current/index.html").read_text()
        admin_html = (ROOT / "build/dashboard/current/administration/index.html").read_text()
        admin_js = (ROOT / "build/dashboard/current/js/administration.js").read_text()
        self.assertIn("hasGroup(groupName)", auth)
        self.assertIn("auth.hasGroup?.('mot-beta-admins')", app)
        self.assertIn("auth.hasGroup('mot-beta-admins')", admin_js)
        self.assertIn("'/api/onboarding/claims'", admin_js)
        self.assertIn('data-admin-nav hidden', html)
        self.assertNotIn('id="onboarding-admin"', html)
        self.assertIn('id="admin-content"', admin_html)
        self.assertIn('id="admin-claim-output"', admin_html)
        self.assertIn('id="admin-firmware-form"', admin_html)
        self.assertIn('id="admin-firmware-grants"', admin_html)
        self.assertIn('id="admin-password-recovery-grants"', admin_html)
        self.assertIn("request('/api/admin/grants')", admin_js)
        self.assertIn("await loadActiveGrants()", admin_js)
        self.assertIn("document.createElement('td')", admin_js)
        self.assertNotIn("innerHTML", admin_js)
        self.assertIn('id="admin-denied"', admin_html)

    def test_admin_functions_are_not_embedded_in_dashboard(self) -> None:
        html = (ROOT / "build/dashboard/current/index.html").read_text()
        app = (ROOT / "build/dashboard/current/js/app.js").read_text()
        self.assertNotIn('Beta-Onboarding verwalten', html)
        self.assertNotIn('Web-Flasher freigeben', html)
        self.assertNotIn('grantFirmwareAccess', app)
        self.assertNotIn('issueOnboardingClaim', app)
        self.assertNotIn('class="card panel status-panel"', html)


class DashboardRangeForecastTests(unittest.TestCase):
    def test_shared_portal_renders_personal_forecast_and_soc_comparison(self) -> None:
        app = (ROOT / "build/dashboard/current/js/app.js").read_text()
        html = (ROOT / "build/dashboard/current/index.html").read_text()
        history = (ROOT / "build/dashboard/current/js/history/history-chart.js").read_text()
        self.assertIn('id="range-method"', html)
        self.assertIn('id="range-method-reserve"', html)
        self.assertIn('id="range-reserve-label"', html)
        self.assertIn('id="range-zero-main"', html)
        self.assertIn('id="range-forecast-main"', html)
        self.assertIn('id="range-forecast-basis"', html)
        self.assertIn('id="range-soc-comparison"', html)
        self.assertIn("function renderRangeForecast()", app)
        self.assertIn("Persönliche Prognose", app)
        self.assertIn("const rangeToZero", app)
        self.assertIn("setText('range-reserve-label', `bis ${reserveSoc} %`)", app)
        self.assertIn("setText('range-method-reserve', reserveLabel)", app)
        self.assertIn("Basierend auf ${formatDistance(forecast.distanceKm)}", app)
        provider = (ROOT / "build/dashboard/current/js/providers/aws-backend-provider.js").read_text()
        self.assertIn("async function loadRangeForecast", app)
        self.assertIn("state.dataProvider.getRangeForecast", app)
        self.assertIn("/range-forecast", provider)
        self.assertNotIn('new CustomEvent("mot-range-forecast"', history)


class DashboardHistoryPowerSignTests(unittest.TestCase):
    def test_history_uses_vehicle_facing_power_sign_without_rewriting_data(self) -> None:
        history = (ROOT / "build/dashboard/current/js/history/history-chart.js").read_text()
        html = (ROOT / "build/dashboard/current/index.html").read_text()
        self.assertIn("power:historyDisplayPower(signedPower)", history)
        self.assertIn("const value=-Number(signedPower)", history)
        self.assertIn("includeZero:true", history)
        self.assertIn("zeroBaseline:true", history)
        self.assertIn("symmetricAroundZero:true", history)
        self.assertIn('formatSignedPower(value)', history)
        self.assertIn("− Verbrauch · + Laden/Rekuperation", html)
        self.assertNotIn("Positiver Anzeigewert", html)


if __name__ == "__main__":
    unittest.main()
