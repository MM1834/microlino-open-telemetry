# AWS-MQTT-001 — Autorisierte AWS→private-MQTT Fetch-Bridge

> **Status:** Erster vertikaler Repository-Schnitt implementiert; lokale und
> produktive Abnahme offen
>
> **Gestartet:** 2026-09-26
>
> **Priorität:** Hoch

## Ziel und Entscheidung

Ein universeller Dienst auf dem ioBroker-Node holt ausschließlich autorisierte
Fahrzeug-Snapshots über die bestehende Cognito/JWT-geschützte Vehicle API und
publiziert sie an einen privaten TLS-MQTT-Broker. Damit bleibt der Broker von AWS
und dem Internet aus unerreichbar; Broker-Zertifikate und -Passwörter verbleiben
lokal.

Der Dienst leitet das versionierte `telemetry/state/v1`-Envelope unverändert
weiter. Die vorhandene lokale Envelope-Bridge erzeugt bei Bedarf die etablierten
retained Skalarpfade. Diese Komposition ist die Sprintentscheidung, weil sie
Schema-, Duplikat-, Reihenfolge-, Retained- und Löschsemantik an genau einer
Stelle hält und die bestehenden ioBroker-, History-, Grafana- und Flow-Verträge
bewahrt. Direkte Skalarauflösung und AWS-Push sind nicht Teil dieses Schnitts.

Die am 2026-09-26 geprüfte unabhängige Kollegen-Implementierung bestätigt REST-
und WebSocket-Zugriff, schreibt jedoch direkt in eine eigene Telemetrietabelle
sowie optionale GPS- und Fahrt/Laden-Tabellen. AWS-MQTT-001 übernimmt weder diese
Schemas noch `PyMySQL`: MySQL bleibt vollständig Eigentum von ioBroker History
hinter den bestehenden MQTT-Objektpfaden. Der WebSocket-Ansatz bleibt ein späterer
Optimierungskandidat, weil einzelne Live-Events zuerst sicher zu einem
vollständigen Fahrzeugzustand akkumuliert und mit Snapshots versöhnt werden
müssten; ein partielles Envelope würde sonst gültige retained Skalare löschen.

## Sicherheits- und Betriebsvertrag

- Dedizierter Cognito-Benutzer, serverseitige `UserVehicleAccess`-Prüfung und
  zusätzliche lokale Fahrzeug-Allowlist; deny-by-default.
- Lokale Refresh-Token-Erneuerung; weder Access- noch Refresh-Token in Logs oder
  Zustandsdatei. Fahrzeugfreigabe und Refresh-Token sind getrennt widerrufbar.
- Initiale sichere Token-Einschreibung verwendet einmalig Cognito SRP mit
  verdeckter, nicht gespeicherter Passworteingabe und schreibt ausschließlich das
  Refresh-Token atomar in die geschützte Environment-Datei; kopierte kurzlebige
  Access-Tokens sind kein Betriebsmodell. Die physische Abnahme bleibt offen.
- Zielbroker ausschließlich mit geprüfter TLS-Kette/Hostname und dediziertem
  Benutzer/Passwort oder mTLS; keinerlei Wiederverwendung von AWS-IoT-, Adapter-
  oder Administrator-Zugangsdaten.
- QoS 1, retained Envelope, persistente Sequenz/Quellzeit, Unterdrückung
  unveränderter oder älterer Snapshots und Acknowledgement vor Zustandscommit.
- Erfolgreich erkannter Fahrzeug-Widerruf erzeugt einen retained Tombstone. Der
  Entpacker löscht damit alle abgeleiteten Skalarwerte. API-Ausfälle löschen
  nichts.
- Standort standardmäßig ausgeschlossen. Aktivierung verlangt getrennte
  Einwilligung und einen physischen Widerrufs-/Retained-Löschtest.
- Mindestens 15 Sekunden, standardmäßig 60 Sekunden Polling, Fahrzeug-Cap,
  exponentielles Backoff mit Jitter, harte Envelope-Größen-/Typgrenzen.
- Monitoring für Auth/API/Broker-Fehler, Prozessneustarts, Snapshot-Alter,
  Größenablehnung sowie Requests/Publishes pro Fahrzeug. AWS Budget und bestehende
  API-Alarme bleiben Kostenleitplanken.
- Rollback durch lokalen Dienststopp, optionalen Tombstone sowie Entzug von
  Fahrzeugfreigabe und Refresh-Token; keine Firmware- oder AWS-Ingestion-
  Umschaltung.

## Erster vertikaler Schnitt

- `tools/mqtt/aws_snapshot_bridge.py`: Cognito Refresh Grant, autorisierte
  Fahrzeugliste, Snapshot-Fetch, Envelope-Validierung, persistente Reihenfolge,
  QoS-1-Publish, Widerrufslöschung und begrenztes Backoff.
- `tools/mqtt/envelope_bridge.py`: explizite Envelope-Tombstone-Verarbeitung zur
  Löschung aller bekannten retained Skalartopics.
- systemd- und Umgebungsbeispiele ohne produktive Geheimnisse.
- fokussierte Unit-Tests für Token-Erneuerung, 401-Retry, API-/lokale
  Autorisierungsschnittmenge, Location-default-off, Restart/Duplikat,
  Größenbegrenzung und Widerrufstombstone.

## Abnahmegates

1. Sichere initiale Cognito-SRP-Registrierung für den Bridge-Benutzer ausführen;
   Refresh-Token-Dateirechte, Erneuerung und Widerruf demonstrieren.
2. Broker-ACL negativ prüfen: nur Envelope-Publish für Fetcher, nur Envelope-Read
   plus freigegebene Skalar-Publishes für Entpacker; falsche CA, Credentials und
   Namespace müssen scheitern.
3. Ein autorisiertes C6- und ein WiCAN-Fahrzeug nacheinander prüfen; die aktuell
   zeitweise ältere Mess-Firmware darf unverändert weiterlaufen, weil der Fetcher
   den kanonischen API-Snapshot und nicht die Firmwareversion konsumiert.
4. ioBroker-Objektpfade, SQL History, Grafana und bestehende Flows vor/nach
   Umschaltung vergleichen; es wird keine zusätzliche MOT-SQL-Tabelle angelegt.
5. Reconnect, Dienst-/Brokerneustart, ältere/duplizierte Daten, Stale-Anzeige,
   Fahrzeugfreigabe-Entzug und optional Location-Widerruf physisch prüfen.
6. Requests, Lambda-Aufrufe, MQTT-Publishes und Datenalter 24 Stunden messen;
   Pollintervall erst danach verändern.
7. Rollback ohne Änderung an produktiver AWS-Ingestion oder Firmware ausführen.

Produktive AWS-, Cognito- oder Broker-Änderungen benötigen ausdrückliche
Freigabe. Der Benutzer führt die physischen Tests später aus.
