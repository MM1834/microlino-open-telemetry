import types
import unittest

from email_templates import (
    charging_stop, charging_summary, daily_correction, daily_summary, journey_summary, language,
    sms_charging_stop, sms_soc_target, sms_supply_undervoltage, sms_supply_overvoltage,
    sms_tyre_pressure_alarm, soc_target, supply_undervoltage, supply_overvoltage,
    tyre_pressure_alarm,
)


class EmailTemplateTests(unittest.TestCase):
    def test_missing_and_unknown_language_fall_back_to_german(self):
        self.assertEqual("de", language({}))
        self.assertEqual("de", language({"notificationLanguage": "xx"}))
        subject, body = soc_target({}, "pioneer", "Pioneer", 80, 81)
        self.assertIn("erreicht", subject)
        self.assertIn("keine Ladesteuerung", body)

    def test_all_languages_cover_all_email_types(self):
        state = types.SimpleNamespace(start_soc=20, last_soc=40, energy_kwh=2.34)
        journey = types.SimpleNamespace(
            distance_km=12.3, duration_minutes=20, soc_used=8,
            energy_drawn_kwh=1.4, energy_regen_kwh=.2,
            energy_net_kwh=1.2, net_kwh_per_100_km=9.8,
            completion_trigger="speed_zero", source_flag="Firmware counter",
            altitude_ascent_m=123, altitude_descent_m=98,
            odometer_anomaly_count=1,
        )
        daily = {
            "journeyCount": 2, "distanceKm": 22.2, "journeyDurationMinutes": 40,
            "energyDrawnKwh": 2.5, "energyRegenKwh": .4, "energyNetKwh": 2.1,
            "netKwhPer100Km": 9.5, "chargingCount": 1,
            "chargingDurationMinutes": 60, "energyChargedKwh": 2.3,
            "chargingSocDelta": 20,
            "altitudeJourneyCount": 2, "altitudeAscentM": 180,
            "altitudeDescentM": 150,
            "odometerAnomalyJourneyCount": 1,
        }
        for lang in ("de", "en", "fr", "it"):
            preference = {"notificationLanguage": lang, "vehicleId": "pioneer"}
            messages = [
                soc_target(preference, "pioneer", "Pioneer", 80, 81),
                charging_stop(preference, "pioneer", "Pioneer", 70, 80),
                supply_overvoltage(preference, "pioneer", "Pioneer", 14.6, 0),
                charging_summary(preference, "pioneer", "Pioneer", state, 60, "unplugged",
                                 capacity_kwh=10.5, coverage_percent=88,
                                 soc_estimate_kwh=2.1),
                journey_summary(preference, "pioneer", "Pioneer", journey),
                daily_summary(preference, "2026-09-10", daily, False),
                supply_undervoltage(preference, "pioneer", "Pioneer", 11.72, 1780000000000),
                tyre_pressure_alarm(preference, "pioneer", "Pioneer", {
                    "frontLeft": 1.4, "frontRight": 1.9,
                    "rearLeft": 1.8, "rearRight": 1.7,
                }, 1780000000000),
            ]
            for subject, body in messages:
                self.assertTrue(subject.startswith("MOT -"))
                self.assertTrue(body.startswith("MOT" ) or body.startswith("Résumé") or body.startswith("Riepilogo"))
                self.assertLessEqual(len(subject), 100)
            charging_body = messages[3][1]
            self.assertIn("88", charging_body)
            self.assertIn("2", charging_body)
            self.assertIn({
                "de": "Datenqualität", "en": "Data-quality",
                "fr": "qualité des données", "it": "qualità dei dati",
            }[lang], messages[4][1])
            self.assertIn({
                "de": "Datenqualität", "en": "Data-quality",
                "fr": "qualité des données", "it": "qualità dei dati",
            }[lang], messages[5][1])
            sms_messages = (
                sms_soc_target(preference, "pioneer", 81, 80),
                sms_charging_stop(preference, "pioneer", 70, 80),
                sms_supply_undervoltage(preference, "pioneer", 11.72),
                sms_supply_overvoltage(preference, "pioneer", 14.6),
                sms_tyre_pressure_alarm(preference, "pioneer", {
                    "frontLeft": 1.4, "frontRight": 1.9,
                    "rearLeft": 1.8, "rearRight": 1.7,
                }),
            )
            for message in sms_messages:
                self.assertLessEqual(len(message), 160)
            self.assertTrue(message.isascii())

    def test_daily_summary_includes_supply_only_when_present(self):
        summary = {
            "journeyCount": 1, "distanceKm": 12, "journeyDurationMinutes": 20,
            "energyDrawnKwh": 1.4, "energyRegenKwh": .2,
            "energyNetKwh": 1.2, "netKwhPer100Km": 10,
            "chargingCount": 0, "chargingDurationMinutes": 0,
            "energyChargedKwh": 0, "chargingSocDelta": 0,
        }
        _, absent = daily_summary(
            {"notificationLanguage": "de", "vehicleId": "pioneer"},
            "2026-09-24", summary, False,
        )
        self.assertNotIn("Bordnetzspannung", absent)
        _, present = daily_summary(
            {"notificationLanguage": "de", "vehicleId": "pioneer"},
            "2026-09-24", {**summary, "supplyVoltage": 12.34}, False,
        )
        self.assertIn("12-V-Bordnetzspannung: 12,34 V (MOT Lite)", present)

    def test_tyre_email_uses_shared_red_threshold_and_daily_wording(self):
        subject, body = tyre_pressure_alarm(
            {"notificationLanguage": "de"}, "ml-pilot-025", "Microlino",
            {"frontLeft": 1.69, "frontRight": 1.95,
             "rearLeft": 1.92, "rearRight": 1.88},
            1793220000000,
        )
        self.assertIn("Reifendruckalarm", subject)
        self.assertIn("heute", body)
        self.assertIn("höchstens 1,70 bar", body)
        self.assertIn("über 2,00 bar", body)
        self.assertNotIn("2,50", body)

    def test_daily_charging_duration_label_explains_vehicle_signal(self):
        summary = {
            "journeyCount": 0, "distanceKm": 0, "journeyDurationMinutes": 0,
            "energyDrawnKwh": 0, "energyRegenKwh": 0,
            "energyNetKwh": 0, "netKwhPer100Km": None,
            "chargingCount": 3, "chargingDurationMinutes": 426,
            "energyChargedKwh": 4.92, "chargingSocDelta": 82,
        }
        labels = {
            "de": "Ladezeit laut Fahrzeug inkl. Regel- und Nachladephasen",
            "en": "Charging time reported by the vehicle incl. regulation and top-up phases",
            "fr": "Temps de recharge signalé par le véhicule, phases de régulation et d’appoint incluses",
            "it": "Tempo di ricarica segnalato dal veicolo, incluse le fasi di regolazione e rabbocco",
        }
        for lang, label in labels.items():
            _, body = daily_summary(
                {"notificationLanguage": lang, "vehicleId": "pioneer"},
                "2026-10-04", summary, False,
            )
            self.assertIn(f"{label}: 426 min", body)

    def test_journey_and_daily_distance_use_whole_kilometres(self):
        journey = types.SimpleNamespace(
            distance_km=12.3, duration_minutes=20, soc_used=8,
            energy_drawn_kwh=1.4, energy_regen_kwh=.2,
            energy_net_kwh=1.2, net_kwh_per_100_km=9.8,
            completion_trigger="speed_zero", source_flag="Firmware counter",
        )
        daily = {
            "journeyCount": 1, "distanceKm": 12.3,
            "journeyDurationMinutes": 20, "energyDrawnKwh": 1.4,
            "energyRegenKwh": .2, "energyNetKwh": 1.2,
            "netKwhPer100Km": 9.8, "chargingCount": 0,
            "chargingDurationMinutes": 0, "energyChargedKwh": 0,
            "chargingSocDelta": 0,
        }
        for lang in ("de", "en", "fr", "it"):
            preference = {"notificationLanguage": lang, "vehicleId": "pioneer"}
            subject, body = journey_summary(
                preference, "pioneer", "Pioneer", journey
            )
            self.assertIn("12 km", subject)
            self.assertIn("12 km", body)
            self.assertNotIn("12.3 km", subject + body)
            self.assertNotIn("12,3 km", subject + body)
            _, daily_body = daily_summary(
                preference, "2026-09-14", daily, False
            )
            self.assertIn("12 km", daily_body)

    def test_uk_units_apply_to_journey_and_daily_summaries(self):
        preference = {
            "notificationLanguage": "en", "unitSystem": "uk", "vehicleId": "pioneer",
        }
        journey = types.SimpleNamespace(
            distance_km=100, duration_minutes=60, soc_used=8,
            energy_drawn_kwh=11, energy_regen_kwh=1,
            energy_net_kwh=10, net_kwh_per_100_km=10,
            completion_trigger="speed_zero", source_flag="Firmware counter",
        )
        daily = {
            "journeyCount": 1, "distanceKm": 100,
            "journeyDurationMinutes": 60, "energyDrawnKwh": 11,
            "energyRegenKwh": 1, "energyNetKwh": 10,
            "netKwhPer100Km": 10, "chargingCount": 0,
            "chargingDurationMinutes": 0, "energyChargedKwh": 0,
            "chargingSocDelta": 0,
        }
        subject, body = journey_summary(preference, "pioneer", "Pioneer", journey)
        self.assertIn("62 mi", subject)
        self.assertIn("62 mi", body)
        self.assertIn("6.2 mi/kWh", body)
        _, daily_body = daily_summary(preference, "2026-09-29", daily, False)
        self.assertIn("62 mi", daily_body)
        self.assertIn("6.2 mi/kWh", daily_body)

    def test_delayed_journey_is_marked_in_every_language(self):
        journey = types.SimpleNamespace(
            distance_km=12.3, duration_minutes=20, soc_used=8,
            energy_drawn_kwh=1.4, energy_regen_kwh=.2,
            energy_net_kwh=1.2, net_kwh_per_100_km=9.8,
            completion_trigger="offline_backfill", source_flag="Firmware-Zähler",
        )
        expected = {
            "de": "nachträglich", "en": "uploaded later",
            "fr": "ultérieurement", "it": "successivamente",
        }
        for lang, marker in expected.items():
            _, body = journey_summary(
                {"notificationLanguage": lang}, "pioneer", "Pioneer", journey
            )
            self.assertIn(marker, body)

    def test_daily_correction_is_localized(self):
        summary = {
            "journeyCount": 1, "distanceKm": 12, "journeyDurationMinutes": 20,
            "energyDrawnKwh": 1.4, "energyRegenKwh": .2,
            "energyNetKwh": 1.2, "netKwhPer100Km": 10,
            "chargingCount": 0, "chargingDurationMinutes": 0,
            "energyChargedKwh": 0, "chargingSocDelta": 0,
            "altitudeJourneyCount": 0, "altitudeAscentM": 0,
            "altitudeDescentM": 0, "odometerAnomalyJourneyCount": 0,
        }
        expected = {
            "de": "Nachtrag", "en": "update",
            "fr": "Complément", "it": "Aggiornamento",
        }
        for lang, marker in expected.items():
            subject, body = daily_correction(
                {"notificationLanguage": lang, "vehicleId": "pioneer"},
                "2026-09-24", summary,
            )
            self.assertIn(marker, subject)
            self.assertIn(marker, body)


if __name__ == "__main__":
    unittest.main()
