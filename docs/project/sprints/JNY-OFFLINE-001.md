# JNY-OFFLINE-001 — Offline-Fahrtenjournal und nachträgliche Verarbeitung

> **Status:** Aktiv — Umsetzung freigegeben, Repository-Arbeit gestartet
>
> **Datum:** 2026-09-24

## Ziel

Qualifizierte Fahrten dürfen nicht verloren gehen, wenn der C6-Adapter während
der Fahrt keine Internetverbindung hat oder beim Wechsel vom mobilen Hotspot ins
Heim-WLAN vorübergehend offline ist. Die Firmware speichert dafür einen kompakten
Fahrtdatensatz lokal und überträgt ihn nach Wiederverbindung. AWS validiert und
verarbeitet den Datensatz idempotent für:

- die einzelne Fahrten-E-Mail;
- die Tageszusammenfassung einschließlich eines kontrollierten Nachtrags;
- die seit-Ladung-Aggregate und Fahrzeugstatistik;
- persönliche und anonymisierte Monats-/Flotteneffizienz;
- die letzte Fahrt im geschützten Fahrt-Portal.

Der bestehende `CACHE-001`-Pfad bleibt ein reiner SOC/Speed-History-Backfill. Er
wird weder erweitert noch als Eingang der Fahrterkennung zweckentfremdet.

## Auslöser und nachgewiesene Lücke

Bei `ml-pilot-024` waren Benachrichtigungskanal, Fahrten-E-Mail und
Tagesübersicht aktiv und bestätigt. Lade- und Tages-E-Mails wurden erfolgreich
versendet. Während mehrerer realer Fahrten erreichten AWS jedoch nur einzelne
Speed-Fragmente; der Kilometerstand stieg später insgesamt um rund 49 km. Ohne
zusammenhängende Start-/Endwerte konnte AWS weder einzelne Fahrten rekonstruieren
noch Fahrten-E-Mails oder Statistik erzeugen.

REV7+ speichert bereits SOC und aktive Ein-Minuten-Speedwerte für History. Dieser
Cache enthält bewusst keinen Kilometerstand, keine vollständige Fahrtgrenze und
keine fertige Fahrtenzusammenfassung. Neuere Firmware allein schließt diese Lücke
daher nicht ohne den hier spezifizierten End-to-End-Pfad.

## Produkt- und Datenschutzgrenze

- Priorität 1 ist `nanoESP32-C6-N16`; XIAO ist nur eine nicht blockierende
  Kompatibilitätsprüfung und darf wegen seiner kleineren Flash-Reserve ohne das
  lokale Fahrtenjournal gebaut werden.
- Es werden keine GPS-Koordinaten, Routen, WLAN-Namen, IP-Adressen,
  Kontaktadressen oder Zugangsdaten gespeichert oder nachgesendet.
- Gespeichert werden ausschließlich die für Zusammenfassung, Plausibilisierung
  und Statistik nötigen Fahrtendpunkte und Energietotale.
- Der aktuelle Benutzer- und Fahrzeugzugriff sowie die aktuelle, bestätigte
  Benachrichtigungspräferenz gelten beim Nachlauf. Eine inzwischen deaktivierte
  E-Mail-Option darf durch einen alten lokalen Datensatz nicht umgangen werden.
- Maximal 31 Tage alte Fahrten werden automatisch verarbeitet. Ältere Datensätze
  werden quittiert und mit einem datenschutzneutralen Ablehnungsgrund verworfen.
- Ein Benutzer- oder Fahrzeugentzug stoppt E-Mail und Statistik fail-closed.

## Lokaler Firmware-Datensatz

Jeder Datensatz besitzt mindestens:

```text
schemaVersion
deviceId
vehicleId
journeyId
startedAtUtc
endedAtUtc
completionReason
startOdometerKm
endOdometerKm
startSoc
endSoc
durationSeconds
energyDrawnWh
energyRegenWh
energyNetWh
powerSampleCoverageSeconds
odometerAnomalyCount
firmwareVersion
checksum
```

`journeyId` ist pro Adapter und Fahrt stabil. Der vorhandene
`journey/energy_counter_id` wird zur gemeinsamen logischen Identität für Live-
und Offline-Verarbeitung weiterentwickelt. Er darf sich durch MQTT-Retries,
WLAN-Wechsel oder einen normalen Wiederverbindungsversuch nicht ändern.

Fehlende optionale Energiewerte bleiben `null`; die Firmware darf sie nicht aus
SOC oder Batterie-Nennkapazität erfinden. Start-/Endkilometer, SOC und UTC müssen
jeweils ihre Herkunft und Gültigkeit behalten.

## Lokales Zustands- und Speicherverhalten

1. Bewegung über 1 km/h startet oder setzt eine Fahrt fort.
2. Ein frischer Standard-CAN-Lade-/Plug-Zustand oder zehn Minuten Stillstand
   schließt die Fahrt lokal nach denselben Grundsemantiken wie `JNY-001` ab.
3. Der aktive Datensatz wird spätestens alle 60 Sekunden sowie bei relevanten
   Änderungen von Kilometerstand, SOC oder Fahrtgrenze atomar gecheckpointet.
   Dadurch bleibt ein Stromverlust am Fahrtende begrenzt rekonstruierbar.
4. Nach einem Neustart wird ein nicht sauber geschlossener Datensatz nur dann als
   `telemetry_loss` abgeschlossen, wenn monotone Kilometer- und plausible
   Zeitendpunkte vorhanden sind. Sonst bleibt er diagnostisch verworfen.
5. Finalisierte Datensätze liegen in einem separaten, versionierten und
   checksummierten LittleFS-Journal; das bestehende History-Journal wird nicht
   vermischt.
6. Zielgrenze: höchstens 32 finalisierte Fahrten und höchstens 64 KiB. Vor der
   Umsetzung ist das gemeinsame N16-Flashbudget mit dem 256-KiB-History-Cache
   explizit zu bestätigen.
7. Bei voller Grenze werden keine bestätigten Datensätze überschrieben. Neue
   Einträge werden gezählt verworfen, bis quittierte Datensätze gelöscht werden.
8. Lokal gelöscht wird erst nach authentifizierter, zur Batch-ID passender AWS-
   Bestätigung. Reconnect und Neustart dürfen einen unquittierten Datensatz nicht
   verlieren.
9. Ohne vertrauenswürdige UTC wird keine automatisch zustellbare Fahrt erzeugt.
   Diagnosezähler machen diesen Fall sichtbar; nachträgliche Zeitraten sind
   verboten.

Schreibfrequenz und Wear-Leveling müssen gemessen werden. Eine Implementierung,
die hochfrequente CAN-Samples direkt in LittleFS schreibt, ist nicht zulässig.

## MQTT- und Bestätigungsprotokoll

Vorgesehene versionierte Topics:

```text
mot/<vehicleId>/journey/backfill/v1
mot/<vehicleId>/journey/backfill/ack/v1
```

Der Upload verwendet begrenzte Batches mit stabiler `batchId` und höchstens fünf
Fahrten. Eine Fahrt darf maximal einmal je Batch enthalten sein. AWS bestätigt
erst nach dauerhafter Annahme jedes Datensatzes und liefert je Fahrt einen Status:

- `accepted`;
- `duplicate`;
- `rejected_invalid`;
- `rejected_too_old`;
- `rejected_vehicle_mismatch`;
- `quarantined_ambiguous_overlap`.

Die Geräte-Policy erlaubt Publish/Subscribe nur für die eigene Fahrzeug-ID und
die zwei exakten Backfill-Topics. Payload-Größe, Batchanzahl, Schema, Zeitfenster,
Zahlenbereiche, Monotonie und Topic-/Payload-Fahrzeugidentität werden serverseitig
erneut geprüft.

Das bestehende lokale Flag `offlineCacheEnabled` ist die einzige
Geräteeinstellung. Es aktiviert oder deaktiviert sowohl den bisherigen
SOC/Speed-History-Cache als auch das neue, intern getrennte Fahrtenjournal. Beim
expliziten Deaktivieren werden beide Journale entsprechend der heutigen
Cache-Semantik gelöscht. Es wird kein zweites Benutzer-Flag eingeführt.

## AWS-Verarbeitung

### Getrennter Eingang

Ein eigener IoT-Rule-/Lambda-Eingang validiert Offline-Fahrten. Alte Samples
werden nicht als künstliche Live-Telemetrie in die vorhandene Notification Rule
eingespeist. Dadurch können verspätete Zeitstempel den aktuellen Fahrzeugzustand
nicht zurückdrehen.

Der erste Implementierungsschnitt verwendet bewusst die vorhandene, bereits
verschlüsselte und TTL-begrenzte Notification-Event-Tabelle statt einer neuen
DynamoDB-Tabelle. Pro Fahrt wird dort ein kanonischer
`OFFLINE_JOURNEY_MARKER` gespeichert mit:

- `vehicleId` und `journeyId` als Schlüssel;
- Originalzeitraum, validierte Zusammenfassung und Schema-Version;
- Geräte-/Firmware-Herkunft und Datenqualitätsflags;
- Verarbeitungsstatus und optimistische Version;
- `receivedAt`, `appliedAt`, Ablehnungsgrund und TTL.

Die bestehende Event-TTL von höchstens 31 Tagen entspricht dem maximalen
Backfill-Alter und vermeidet eine zusätzliche Ressource sowie zusätzliche
Grundkosten. Roh-Batches werden nicht zusätzlich dauerhaft gespeichert. Sollte
die Feldabnahme längere Geräte-Retries verlangen, ist vor einer Verlängerung
erneut über eine separate Tabelle zu entscheiden.

### Idempotenz und Live-Korrelation

- `(vehicleId, journeyId)` ist die globale genau-einmal-Identität.
- Live-Journey und späterer Offline-Upload verwenden dieselbe Firmware-
  `journeyId`, sobald diese verfügbar ist.
- Bereits live verarbeitete Fahrten werden als `duplicate` bestätigt und lösen
  weder zweite E-Mail noch zweite Statistikbuchung aus.
- Für ältere Live-Fahrten ohne gemeinsame ID ist nur ein konservativer Abgleich
  über überlappenden Zeitraum sowie identische Kilometer-/SOC-Endpunkte erlaubt.
  Ein mehrdeutiger Treffer wird quarantänisiert statt doppelt gezählt.
- Eine AWS-Bestätigung bedeutet dauerhafte Annahme, nicht zwingend bereits
  erfolgreichen E-Mail-Versand. Nachfolgende Verarbeitung und Versand besitzen
  eigene wiederholbare Zustände.

### Qualifikation

Die nachgelagerte fachliche Verarbeitung verwendet dieselben Regeln wie
`JNY-001`, insbesondere:

- mindestens 3 km;
- mindestens ein verbrauchter SOC-Punkt;
- monotone und plausible Kilometerwerte;
- plausible Dauer, SOC- und Energiewerte;
- keine bestätigte Ladeaktivität innerhalb der Fahrt;
- gleiche Energiequellen- und Datenqualitätskennzeichnung.

Ein technisch gültiger, aber nicht qualifizierter Datensatz wird dauerhaft als
verarbeitet markiert und mit seinem fachlichen Ausschlussgrund quittiert. Er darf
nicht durch spätere Retries doch noch eine E-Mail auslösen.

## E-Mail- und Statistikverhalten

### Fahrten-E-Mail

- Bei aktueller aktivierter und bestätigter `journeyEmailEnabled`-Präferenz wird
  nach erfolgreicher Qualifikation genau eine Fahrten-E-Mail versendet.
- Betreff und Text kennzeichnen die Fahrt lokalisiert als **nachträglich vom
  Adapter übertragen** und zeigen ursprünglichen Fahrtbeginn und Fahrtende.
- Versandzeit darf nicht als Fahrtende erscheinen.
- Die aktuelle Benachrichtigungssprache gilt; bestehende DE/EN/FR/IT-Templates
  werden erweitert.

### Tageszusammenfassung

- Die Fahrt wird dem ursprünglichen Kalendertag in `Europe/Zurich` zugeordnet.
- Ist dessen Tagesübersicht noch nicht versendet, wird sie normal einbezogen.
- Ist sie bereits versendet, erzeugt der erste neue Offline-Batch höchstens einen
  idempotenten **Nachtrag zur Tagesübersicht** mit vollständig neu berechneten
  Fahrtentotalen dieses Tages. Weitere Fahrten desselben Batchs werden gebündelt.
- Eine deaktivierte Tagesübersicht erzeugt keinen Nachtrag.

### Aggregate und Portal

- `driveSinceCharge` wird nur aktualisiert, wenn die verspätete Fahrt zeitlich
  nach der zugehörigen Lade-Referenz liegt. Eine spätere reale Ladung darf nicht
  rückwirkend aufgehoben werden.
- Monatswerte für persönliche und anonymisierte Flotteneffizienz werden mit der
  globalen Fahrt-ID genau einmal ergänzt.
- Das Fahrt-Portal übernimmt die verspätete Fahrt nur als `Letzte Fahrt`, wenn
  ihr ursprüngliches Ende neuer ist als die bereits gespeicherte letzte Fahrt.
- Aktive Live-Fahrt und aktuelle Fahrzeug-State-Werte werden nie durch Backfill
  überschrieben.

## Diagnose und Betrieb

`cache status` beziehungsweise `support status` werden um einen getrennten
`journeyBackfill`-Block erweitert:

```text
enabled, active, pending, usedBytes, oldestAgeSec,
dropped, corrupt, replayed, duplicates, rejected,
quarantined, waitingForAck, lastReplayResult
```

AWS erhält Metriken und Alarme für Annahme, Duplikate, Ablehnung, Quarantäne,
Verarbeitungsfehler, E-Mail-Fehler und älteste unverarbeitete Fahrt. Logs enthalten
Vehicle-/Journey-Korrelation und Reason Codes, aber keine E-Mail-Adresse, Route
oder WLAN-Daten.

## Umsetzungsschnitte

| Slice | Ergebnis |
|---|---|
| JNY-OFFLINE-001.A | Gemeinsame versionierte Journey-ID und lokaler Zustandsautomat |
| JNY-OFFLINE-001.B | Begrenztes LittleFS-Journal, Recovery, Diagnose und Wear-Test |
| JNY-OFFLINE-001.C | Separater AWS-Eingang, Event-Marker, Validierung und ACK |
| JNY-OFFLINE-001.D | Idempotente Integration in Journey-E-Mail und Tagesnachtrag |
| JNY-OFFLINE-001.E | Seit-Ladung-, Portal-, Monats- und Flottenaggregate |
| JNY-OFFLINE-001.F | Gestufter Pilot, Ausfall-/Retry-Tests und Feldabnahme |

## Aktueller Umsetzungsstand

- **A/B repository-complete:** REV33 besitzt eine stabile Firmware-Journey-ID,
  atomare aktive Checkpoints, ein separates checksummiertes Journal mit maximal
  32 Fahrten sowie Diagnose-, Purge-, Replay- und ACK-Verhalten. Das bestehende
  Cache-Flag steuert beide Journale.
- **C repository-complete:** Der Notification-Stack enthält das getrennte
  versionierte Topic, strikte Validierung, globale default-off Aktivierung,
  kanonische Event-Marker und ACK. State und WebSocket isolieren beide
  Backfill-Arten.
- **D/E repository-complete für den ersten Feldschnitt:** Akzeptierte Datensätze
  speisen idempotente Fahrten-E-Mails, Tagesnachträge, seit-Ladung-Totale, letzte
  Fahrt und die bestehende Event-Stream-basierte Effizienzstatistik. Verspätete
  Fahrten-E-Mails sind in DE/EN/FR/IT gekennzeichnet.
- **Pilot aktiv:** AWS-Topic, ACK-IAM und Verarbeitung sind aktiviert. Die
  produktiven Geräte-Policies wurden bewusst nur für `pioneer` und
  `ml-pilot-024` erweitert; weitere Adapter werden weiterhin über das
  Firmware-/Policy-Rollout gestaffelt.
- **Noch offen:** physischer Offline-/Restart-/Retry-Test, Kosten-/Logkontrolle
  und Feldabnahme. Der globale Kill-Switch steht für den Pilotbetrieb auf
  `true` und bleibt als sofortiger Rollback-Pfad erhalten.

### Rückwärtskompatibles AWS-Staging vom 2026-09-24

Der geprüfte Notification-Code wurde als verschlüsseltes Artefakt mit SHA-256
`a50bd01c069eb9704d0b5f21cbe70cae745146edfd198dd0f2771900cd7ee5a9`
in den bestehenden privaten Artifact Bucket geladen und code-only auf die
bestehende Lambda `mot-dev-notifications` ausgerollt. Der neue
`JOURNEY_BACKFILL_ENABLED`-Schalter ist explizit `false`; die bestehende
Notification Rule empfängt das neue fünfstufige Topic deshalb noch nicht und
produktive Geräte-Policies wurden nicht verändert.

Ein zuerst erzeugtes CloudFormation Change Set wurde ungeöffnet gelöscht, weil
CloudFormation neben den drei beabsichtigten Ressourcen mehrere dynamische
Folgeänderungen bis zu einer bedingten Permission-Änderung auswies. Das enge
Code-Staging ließ den Stack auf `UPDATE_COMPLETE`; die Lambda ist
`Active`/`Successful`, und ein sendefreier Unsupported-Topic-Smoke-Test antwortete
mit `accepted=true, relevant=false`. Die eigentliche Backfill-Aktivierung bleibt
damit eine getrennte, prüfbare Deployment-Stufe.

### Aktivierter AWS-Pilot vom 2026-09-24

Vor dem Einschalten wurde `mot-dev-state-ingest` so aktualisiert, dass Journey-
wie History-Backfill weder den aktuellen Fahrzeugzustand noch den WebSocket-
Livepfad beeinflusst. Anschliessend wurden die bestehende Notification Rule um
`mot/+/journey/backfill/v1`, die Notification-Rolle um das eng begrenzte
ACK-Publish-Recht und die Geräte-Policies von `pioneer` und `ml-pilot-024` um
deren jeweiliges Journey-ACK-Topic erweitert. Erst danach wurde
`JOURNEY_BACKFILL_ENABLED=true` gesetzt.

Die beiden Lambdas waren nach dem Rollout `Active`/`Successful`. Ein
nicht-versandwirksamer Negativtest mit leerer Fahrtliste wurde erwartungsgemäss
mit `accepted=false` und `invalid_journey_count` quittiert; damit sind Eingang,
Handler und ACK-Publish-Pfad geprüft, ohne eine Fahrt oder Benachrichtigung zu
erzeugen.

## Pflichtprüfungen

### Firmware

- Offline-Fahrt über mindestens 3 km und 1 SOC-Punkt, danach Wiederverbindung;
- mehrere Fahrten ohne Internet in einem Journal und geordneter Batch-Nachlauf;
- WLAN-Wechsel, MQTT-Retry, Neustart vor ACK und mehrfaches identisches ACK;
- Stromverlust während Fahrt, nach Stillstand und nach Finalisierung;
- volles Journal, beschädigter letzter Record und atomare Recovery;
- ungültige oder fehlende UTC;
- N16 Flash/RAM/Heap sowie Schreibvolumen und CAN-Timing;
- unveränderte CACHE-001-History-Funktion;
- XIAO-Build mit dokumentiertem Aktivierungs- oder Stub-Entscheid.

### AWS

- gültige Annahme, ACK und exakt eine Verarbeitung;
- identischer Batch, neue Batch-ID mit gleicher Fahrt und Live/Offline-Duplikat;
- fremde Fahrzeug-ID, falsches Schema, zu alte oder unplausible Fahrt;
- keine Änderung von Live State oder WebSocket durch Backfill;
- aktueller Benutzerzugriff und aktuelle E-Mail-Präferenz fail-closed;
- Fahrten-E-Mail in DE/EN/FR/IT mit Originalzeit und Nachlaufhinweis;
- Tagesnachtrag vor/nach regulärem Tagesversand und mehrere Fahrten je Batch;
- genau-einmal-Updates aller Aggregate unter Lambda-Retry und Parallelität;
- Quarantäne statt Doppelzählung bei mehrdeutiger Legacy-Korrelation;
- Kosten-, TTL-, Alarm-, Least-Privilege- und Rollback-Prüfung.

### Feldabnahme

1. Pilotfahrzeug mit aktivem Journey-Backfill und bestätigter E-Mail auswählen.
2. Internetzugang trennen, Fahrzeug mindestens 5 km bewegen und kontrolliert
   abstellen; Adapter eingeschaltet lassen.
3. Sicherstellen, dass vor Wiederverbindung weder Fahrt noch E-Mail in AWS
   entstanden ist.
4. Internet wiederherstellen und genau eine markierte Fahrten-E-Mail prüfen.
5. Distanz, Dauer, SOC, Energie und ursprüngliche Zeiten mit Fahrzeug/Portal
   vergleichen.
6. Dashboard, Tagesnachtrag, seit-Ladung- und Monatsstatistik prüfen.
7. Adapter nochmals neu verbinden und nachweisen, dass kein zweites Ereignis
   entsteht.

## Rollout- und Sicherheitsgrenzen

- Start nur nach expliziter Freigabe dieses Sprints.
- Zuerst separater Test-Root und Testtabelle ohne reale Empfänger.
- Der gestaffelte Fahrzeug-Rollout erfolgt ausschließlich durch die Verteilung
  der neuen Firmware. Ältere Firmware sendet das neue Topic nicht.
- AWS unterscheidet History- und Journey-Backfill über getrennte Topics und die
  jeweilige `schemaVersion`; der Firmware-String dient nur Diagnose und
  Kompatibilitätsanalyse, nicht als Berechtigung oder Sicherheitsgrenze.
- Ein globaler, standardmäßig deaktivierter AWS-Kill-Switch steuert die Annahme
  des neuen Journey-Backfills. Eine zusätzliche Fahrzeug-Allowlist wird nicht
  eingeführt.
- Kein breit aktivierter IoT-Rule-Pfad vor erfolgreicher Duplikat-, Fremdfahrzeug-
  und E-Mail-Isolationsprüfung.
- Cloud-Rollback deaktiviert die Annahme, ohne unquittierte lokale Datensätze zu
  löschen. Firmware-Rollback muss das neue Journal entweder kompatibel lesen oder
  unangetastet lassen.

## Nicht Bestandteil

- GPS- oder Routennachlauf;
- Rekonstruktion historisch bereits verlorener Fahrten;
- Abrechnung oder fahrtenbuchrechtliche Genauigkeit;
- Änderung der 3-km-/1-SOC-Qualifikationsgrenzen;
- native Smartphone-App oder Push-Benachrichtigung;
- Cloud-Fernsteuerung der lokalen Cache-Einstellung.

## Startentscheidung

Der Sprint ist am 2026-09-24 zur Umsetzung freigegeben. Der zusätzliche lokale
Flash-Bereich, der versionierte IoT-/AWS-Pfad und der Versand kontrollierter
Tagesnachträge werden in den beschriebenen Schnitten implementiert. Eine
Produktivaktivierung des globalen AWS-Kill-Switches bleibt eine getrennte
Deployment-Entscheidung.
