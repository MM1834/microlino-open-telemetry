# TEL-ENV-001 — Gebündelter Telemetriezustand und adaptive Übertragung

> **Status:** Backend deployed; REV36 local-envelope/ioBroker pilot accepted
>
> **Datum:** 2026-09-26

## Ziel

Die C6-Firmware ersetzt periodische Skalarbursts bei AWS und lokalem MQTT durch
je genau eine versionierte Zustandsmeldung. Eine gemeinsame adaptive
Zustandsmaschine reduziert zusätzlich die Sendefrequenz beim Laden und Parken.
Das senkt insbesondere im Roaming die Zahl der MQTT-Publishes, Bytes sowie der
externen IoT-Rule- und Lambda-Aufrufe, ohne den fachlichen Vertrag für Portal,
API, History, Live-Daten oder Benachrichtigungen zu ändern.

## Vertrag und Migration

- Neues exaktes Topic: `mot/<vehicleId>/telemetry/state/v1`.
- Maximal 4096 serialisierte Bytes; Schema-Version 1, Fahrzeug- und Geräte-ID,
  Sequenz, UTC-Samplezeit und kanonische Werte unter `values`.
- REV35 sendet periodische AWS- und lokale MQTT-Telemetrie ausschließlich in
  diesem Format. Es
  gibt keinen produktiven Dual-Publish- oder Skalar-Fallback-Modus.
- Ältere Firmware sendet unverändert Skalartopics. AWS erkennt das Format am
  Topic; eine manuelle Umschaltung pro Fahrzeug ist nicht nötig.
- Lokal nutzt die Firmware dasselbe Suffix unter dem konfigurierten Namespace,
  also standardmäßig `mot/<vehicleId>/telemetry/state/v1`. Der lokale
  `vehicleId` und das lokale Intervall bleiben unabhängig von AWS konfigurierbar.
- Birth, Last Will, AWS-Heartbeat, History- und Journey-Backfill bleiben getrennte
  Nachrichten mit ihren bisherigen Semantiken.
- Beim ersten lokalen Verbindungsaufbau nach dem Upgrade löscht REV35 einmalig
  retained Skalarwerte älterer Firmware. Das sind ausschließlich MQTT-
  Tombstones zur Migration, kein Skalar-Kompatibilitätsmodus.
- Ein passender ioBroker-Entpacker ist bewusst ein separates Folgepaket. Vor
  dem REV35-Upgrade eines lokalen MQTT-Adapters muss dessen Consumer das
  Envelope verstehen oder lokales MQTT deaktiviert werden.

## Adaptive Kadenz

AWS und lokales MQTT verwenden dieselbe erkannte Fahrzeugaktivität, aber
unabhängige Grundintervalle. Standard sind 5 Sekunden für AWS und 60 Sekunden
für lokales MQTT. Ein größer konfiguriertes Grundintervall wird durch den
Automat nie verkürzt.

| Zustand | Effektives Mindestintervall |
|---|---:|
| Fahrt / erste 10 Minuten nach Stillstand | konfiguriertes Grundintervall |
| Laden | 30 Sekunden |
| 10 bis 30 Minuten ohne Bewegung | 5 Minuten |
| ab 30 Minuten ohne Bewegung | 10 Minuten |

Beginn/Ende von Bewegung oder Laden sowie Änderungen von Stecker, Tür und
elektronischem Verriegelungszustand lösen sofort eine neue Zustandsmeldung aus.
Stecker-, Lade-, Tür-, Verriegelungs- und Leistungsspitzenereignisse halten den
aktiven Modus zusätzlich 60 Sekunden wach. Als vorläufige Leistungsspitze gilt
das Überschreiten von 12 kW Betrag; nur der Eintritt in diesen Bereich weckt.
Normale Schwankungen von Spannung, Strom, Leistung, SOC und GPS lösen keine
Sofortmeldung aus. Reconnect sendet unabhängig davon sofort den aktuellen Stand.

## AWS-Verarbeitung

Foundation State Ingest und Notification Rule/Handler akzeptieren das neue
Topic zusätzlich. Beide validieren Größe, Identität, Version, Sequenz,
Zeitstempel, Schlüssel-Allowlist und Typen fail-closed. Erst danach werden die
Werte intern über die bestehenden Skalarpfade verarbeitet. Dadurch bleiben:

- die generischen DynamoDB-State-Zeilen;
- ausgewählte History-Buckets;
- einzelne WebSocket-Live-Events;
- Lade-, Fahrt- und Tageslogik;
- das autorisierte Vehicle-REST-JSON

unverändert. Dieser erste Schnitt reduziert noch nicht die Zahl der internen
DynamoDB-State-Schreibvorgänge; das wird erst nach realer Verkehrs- und
Kostenmessung als separater Speicherumbau entschieden.

## Rollout

1. ~~AWS-Änderungen deployen und synthetisch prüfen.~~ Abgeschlossen 2026-09-26.
2. ~~Altes Skalarformat parallel zum neuen Backend prüfen.~~ Synthetischer
   produktiver IoT-Test abgeschlossen; reale Bestandsadapter laufen unverändert.
3. ~~REV35/REV36 nur auf einem kontrollierten Adapter installieren und Envelope,
   Portal/API sowie lokalen Empfang prüfen.~~ REV36/Pioneer und der lokale
   ioBroker-Entpacker wurden am 2026-10-02 physisch bestätigt; AWS History und
   Benachrichtigungen bleiben Teil der breiteren Freigabe.
4. ~~Vor dem lokalen Rollout den separaten ioBroker-Entpacker bereitstellen.~~
   Danach B027 aktualisieren und Providerbytes gegen `publishCount`,
   `payloadBytes` und `mqttPublishBytes` messen.
5. Weitere Adapter innerhalb des geplanten Firmwarefensters aktualisieren.
6. Skalarannahme erst entfernen, wenn die aktive Geräteinventur keine alte
   Firmware mehr ausweist.

Rollback erfolgt durch Installation der vorherigen Firmware. Weil AWS beide
Topics akzeptiert, braucht es dafür keine Backend-Umschaltung.

## Aktueller Nachweis

- 201 fokussierte Foundation-, Notification- und ursprüngliche Envelope-Tests
  sowie 72 aktuelle Firmware-Vertrags-/Regressionstests: bestanden.
- `nanoesp32c6-n16`: REV35-Build bestanden, 27.5% Flash, 18.2% RAM.
- `xiao-esp32c6`: REV35-Kompatibilitätsbuild bestanden, 83.3% Flash, 17.9% RAM.
- `git diff --check` und Python-Syntaxprüfung: bestanden.

## Backend-Rollout 2026-09-26

Die beiden CloudFormation Change Sets wurden vor Ausführung verworfen, weil der
bestehende Stack-/Provider-Drift zusätzliche Cognito-, Scheduler-, EventBridge-
und Permission-Änderungen angezeigt hätte. Stattdessen wurden ausschließlich
`mot-dev-state-ingest`, `mot-dev-notifications` und die SQL-Definition von
`mot_dev_notifications` direkt aktualisiert. Beide Lambdas sind
`Active/Successful`; die Rule bleibt aktiv und filtert weiterhin fachlich,
verwendet wegen des fünfteiligen Envelope-Topics nun aber `mot/+/#`.

Der produktive Smoke-Test bestätigte:

- gültiges Envelope wird angenommen und in den bisherigen kanonischen
  `access/central_lock_valid`-State normalisiert;
- falsche Payload-/Topic-Fahrzeugidentität wird fail-closed abgelehnt;
- Notification validiert dasselbe Envelope, löst für den Access-Testwert aber
  erwartungsgemäß keine Zustandsänderung oder Zustellung aus;
- ein nachfolgendes Legacy-Skalarpublish aktualisiert denselben State-Eintrag;
- beide Lambda-Logs blieben fehlerfrei; der isolierte Test-State wurde gelöscht.

Verschlüsselte, versionierte Rollback-Artefakte liegen im Deployment-Bucket
unter `tel-env-001/rollback/` für beide vorherigen Lambda-ZIPs, die vollständige
Notification Rule und das vorherige Foundation-Template. Der direkte, engere
Rollout erzeugt absichtlich CloudFormation-Code-/Rule-Drift; der nächste
Foundation-/Notification-Stack-Change muss die bereits im Repository enthaltene
TEL-ENV-001-Definition übernehmen und diesen Drift kontrolliert auflösen.

Die AWS-Envelope-Publikation wurde mit Pioneer (neue Firmware) und einem
Bestandsadapter (Legacy-Skalarformat) real bestätigt. Offen sind der physische
Test der adaptiven Kadenz, AWS History/Notification unter natürlicher Fahrt,
Migrationstombstones auf einem standards-compliant Broker sowie der gemessene
Roamingvergleich.

## Lokaler ioBroker-Nachweis 2026-10-02

Pioneer mit REV36 publizierte das Version-1-Envelope über verifiziertes TLS an
den privaten ioBroker-MQTT-Server. Der als systemd-Dienst installierte Entpacker
expandierte jedes neue Envelope in 31 retained Skalartopics, erkannte die von
ioBroker beim Verbindungsaufbau nochmals gelieferte gleiche Sequenz als
`duplicate` und lief nach Neustart weiter. Entscheidend war die ioBroker-Option
**Send states (ack=true) too**: Ohne sie aktualisierte ioBroker zwar sein
`telemetry/state/v1`-Objekt, leitete spätere Firmwarewerte aber nicht an den
bereits verbundenen Bridge-Client weiter.

Zwei alte Fahrzeugzustände (`be07`, `ml-pilot-027`) zeigten zusätzlich eine
ioBroker-spezifische Abweichung. Leere retained MQTT-Löschmeldungen wurden als
dreistelliges Payload `NaN` in der States DB gespeichert und erneut publiziert.
Das Entfernen der exakten alten Envelope-Objekte in ioBroker bereinigte den
Eingang. Automatische Retained-Tombstones bleiben deshalb auf dem eingebetteten
ioBroker-Server nicht qualifiziert; die vollständige Cleanup-Garantie erfordert
einen standards-compliant Broker. Normale Expansion, Allowlist, systemd-Start,
Reconnect und fortlaufende Objektaktualisierung sind physisch akzeptiert.
