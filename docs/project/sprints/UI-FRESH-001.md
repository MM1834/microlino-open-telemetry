# UI-FRESH-001 — Einheitliche Messwert-Aktualität

> **Status:** Repository candidate — hosted acceptance open
>
> **Started:** 2026-10-23

## Ziel

Dashboard, Fahrt, MOT Lite und MOT Lite Fahrt verwenden für retained Messwerte
eine gemeinsame, sprach- und locale-abhängige Aktualitätsanzeige. Alte Werte
dürfen nach mehr als einem Tag nicht wie ein gleichentägiger Uhrzeitwert wirken.

## Portalstandard

- Grundform: `Stand: <Zeitangabe> · aktuell|veraltet`.
- Unter 24 Stunden wird das Alter relativ dargestellt (`gerade eben`, Sekunden,
  Minuten oder Stunden).
- Ab 24 Stunden wird lokales Datum plus Uhrzeit dargestellt.
- Ohne belastbaren Zeitstempel gilt `Stand: unbekannt`.
- Die vorhandenen fachlichen Frischegrenzen ändern sich nicht; vereinheitlicht
  wird nur deren Darstellung.
- Speed- und Leistungs-History dürfen den Zusatz
  `Stillstand oder offline` weiterhin anhängen.

## MOT-Display-Grenze

Die lokalen MOT-Displays besitzen keinen AWS-Zeitstempel für retained Portalwerte.
Sie validieren den laufenden, verschlüsselten BLE-Datenstrom anhand von
Empfangs- und Quellenalter und verwerfen Telemetrie nach rund 2,5 Sekunden sowie
Statusdaten nach rund 3,5 Sekunden. Daher zeigen sie alte Werte weiterhin als
nicht verfügbar bzw. als Verbindungszustand und erfinden weder Datum noch
Langzeitalter. Eine Portal-ähnliche Datumsanzeige würde eine Erweiterung des
BLE-Vertrags und eine verlässliche Display-Uhr erfordern und ist nicht Teil
dieses Sprints.

## Abnahme

- [x] Gemeinsamer Formatter für relative Zeit, Datum und Status.
- [x] Main Dashboard einschließlich Laden/Leistung, SOC und History umgestellt.
- [x] Fahrt, MOT Lite und MOT Lite Fahrt umgestellt.
- [x] Bestehende Display-Freshness-Grenze geprüft und per Contract-Test geschützt.
- [ ] Hosted Desktop-/Smartphone-Abnahme in allen vier Portalsprachen.
