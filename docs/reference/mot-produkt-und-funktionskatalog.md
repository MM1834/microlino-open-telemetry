# MOT Produkt-, Funktions- und Wertekatalog

> **Stand:** 30. Oktober 2026
>
> **Status:** Zentrale Produktreferenz; Produktfreigaben bleiben in den Governance- und Release-Dokumenten verbindlich
>
> **Zielgruppe:** Produktmanagement, Verkauf, Pilotbetreuung, Entwicklung und Betrieb

## Zweck und Leselogik

Dieses Dokument beschreibt die Funktionen und verfügbaren Werte der aktuellen
MOT-Produkte, Zubehörteile und digitalen Services. Es dient als gemeinsame
Grundlage für Produktpräsentationen, Angebote, Pilotvereinbarungen, Roadmaps und
spätere Produktblätter.

Die Einträge verwenden folgende Reifegradkennzeichen:

| Kennzeichen | Bedeutung |
|---|---|
| **V** | Verfügbar und im aktuellen Referenzstand umgesetzt |
| **P** | Kontrollierter Pilot oder technisch qualifizierter Kandidat |
| **G** | Geplant oder Zielarchitektur; noch nicht als Produkt verfügbar |
| **N** | Nicht vorgesehen oder für diese Produktvariante bewusst ausgeschlossen |
| **A** | Abhängig von Fahrzeug, Decoderprofil, Zubehör, Freigabe oder Datenquelle |

`V` bedeutet nicht automatisch, dass Hardware, Cloud-Service oder Zubehör bereits
für einen öffentlichen Verkauf freigegeben sind. Massgebend bleiben die aktuelle
Governance, der Release-Status und die jeweilige Pilot- oder Produktfreigabe.

## 1. Produktfamilie im Überblick

| Produkt oder Service | Hauptzweck | Konnektivität | Aktueller Stand |
|---|---|---|---|
| **MOT WiFi** | Vollwertiger, passiver Dual-CAN-Telemetrieadapter | WiFi, BLE, optional lokales MQTT | N16 Referenzhardware im kontrollierten Pilot; Produkt-Hardware offen |
| **MOT Pro** | Mobile Telemetrie ohne Smartphone-Hotspot | WiFi, Mobilfunk/LTE, BLE, GNSS | Funktions- und Build-Kandidat; Hardware- und Betriebsqualifikation offen |
| **MOT Lite** | Kostengünstiger Standard-CAN-Einstieg | WiFi, lokales/AWS MQTT | WiCAN-Port mit bewusst reduziertem Funktionsumfang |
| **MOT Display 1.28** | Kompakte lokale Fahrzeuganzeige | verschlüsseltes BLE zum Adapter | Kontrollierte Pilotversion |
| **MOT Display Touch 1.85** | Grössere lokale Touch-Anzeige | verschlüsseltes BLE zum Adapter | Software 0.4.1 publiziert; finale Upgrade-Feldsequenz offen |
| **MOT Display DualEye** | Entwicklungs- und Pilotanzeige | verschlüsseltes BLE zum Adapter | Technisch unterstützt, kein freigegebenes Serienprodukt |
| **12-V-Batteriemonitor** | Separates Bordnetz-Monitoring | explizit zugeordnetes BLE | BM2/BM6-Familie im kontrollierten Pilot validiert |
| **Reifendrucksensoren** | Druckwerte für vier Radpositionen | explizit zugeordnetes BLE | Zwei Sensorfamilien dekodiert; Fahr- und Langzeitqualifikation offen |
| **MOT Portal** | Livewerte, Historie, Fahrten, Einstellungen | Browser, AWS-Backend | Kontrollierter produktiver Pilot |
| **MOT Cloud** | Geräteidentität, Zustand, Historie und Echtzeitverteilung | AWS IoT, REST, WebSocket | Kontrollierter produktiver Pilot |
| **Benachrichtigungen** | E-Mail- und SMS-Meldungen sowie Zusammenfassungen | E-Mail, SMS | Mehrere Pfade pilotiert; Freigabe pro Nutzer/Fahrzeug erforderlich |
| **Management-Portal** | Benutzer-, Fahrzeug-, Geräte- und Serviceverwaltung | Browser, zentrale APIs | Zielarchitektur; vereinheitlichte Umsetzung offen |
| **Service-Abos/Entitlements** | Paketierung und Freigabe optionaler Services | Backend/Portal | Zielarchitektur; noch nicht implementiert |
| **ABRP-Integration** | Übergabe ausgewählter Fahrzeugwerte an ABRP | fahrzeuggebundener Cloud-Bridge | Fahrzeugbezogener Spezialpilot, kein allgemeiner Basisservice |

## 2. Funktionen pro Adapterprodukt

### 2.1 MOT WiFi

**Referenzziel:** nanoESP32-C6-N16 mit zwei passiven CAN-Empfangspfaden.

| Funktionsbereich | Funktion | Reifegrad | Hinweise |
|---|---|---:|---|
| Fahrzeugzugang | Standard-CAN passiv empfangen | V | Listen-only; keine Diagnoseabfragen |
| Fahrzeugzugang | Display-CAN passiv empfangen | V | Zweiter getrennter Empfangspfad |
| Sicherheit | Hardwareseitig abgesicherte Receive-only-Grenze | P | Produktplatine und formale Serienprüfung offen |
| Fahrzeugprofile | Versionierte Decoderprofile | V | Profilabhängige Werte und Freigaben |
| Lokal | Authentifizierte Weboberfläche | V | Setup, Status, Diagnose und lokale Administration |
| Lokal | WiFi-Konfiguration und persönlicher Hotspot | V | Cloudzugang nur bei verfügbarer Verbindung |
| Lokal | USB/WebFlash und lokale OTA | V | Recovery- und Freigabegrenzen beachten |
| Lokal | Konfiguration sichern/wiederherstellen | V | Geheimnisse und Identitäten bleiben geschützt |
| Display | Bonding und verschlüsselte BLE-Telemetrie | V | Liveanzeige ohne Cloud möglich |
| Display | Lokales Update des 1.85-Displays durch den Adapter | P | Transport physisch qualifiziert; finale stabile Feldsequenz offen |
| Sensorik | 12-V-Monitor suchen, zuordnen und entfernen | P | Genau ein explizit zugeordnetes Gerät |
| Sensorik | Vier TPMS-Radpositionen zuordnen | P | Nur während begrenzter Suche beobachtete Identitäten |
| Cloud | AWS IoT TLS, Status und Telemetrie | V | Im kontrollierten Pilot |
| Integration | Lokales MQTT | V | Versionierter Zustandsumschlag; separates Intervall |
| Offline | Lokaler History- und Fahrtenpuffer | P | Freigabe und lokale Aktivierung erforderlich |
| GNSS | Position, Geschwindigkeit, Höhe und Satelliten | A | Nur mit kompatiblem, validiertem GNSS-Modul |
| Verwaltung | Remote OTA und Remote-Konfiguration | G | Zielarchitektur, nicht produktiv implementiert |

### 2.2 MOT Pro

**Referenzziel:** LilyGO T-SIM7670G-S3 N16R2 mit WiFi, LTE und integriertem GNSS.

MOT Pro übernimmt grundsätzlich den Funktionsumfang von MOT WiFi und ergänzt
folgende produktspezifische Eigenschaften:

| Funktionsbereich | Funktion | Reifegrad | Hinweise |
|---|---|---:|---|
| Mobilfunk | LTE/TLS-Verbindung zu AWS IoT | P | Funktionaler Pilotpfad; Dauerlauf und schwaches Signal offen |
| Mobilfunk | WiFi bevorzugt, LTE als mobiler Transport | P | Transportwechsel und Recovery weiter zu qualifizieren |
| GNSS | Integrierte Positions- und Zeitquelle | P | Hardwareabhängige Antennen- und Einbauprüfung erforderlich |
| Angebot | Betrieb mit kundeneigener SIM/APN | G | Support- und Kompatibilitätsmodell offen |
| Angebot | MOT Daten-Abo inklusive SIM/eSIM | G | Provider, Roaming, Kosten und Datenschutz offen |
| Betrieb | Datenvolumen- und Kostenkontrolle | G | Voraussetzung für ein skalierbares Angebot |
| Updates | Remote OTA über WiFi | G | Erst nach Umsetzung der gemeinsamen Managementarchitektur |
| Updates | Remote OTA über LTE | G | Separate Daten-, Unterbruch- und Recovery-Freigabe erforderlich |

### 2.3 MOT Lite

**Referenzziel:** originaler MeatPi WiCAN ESP32-C3 mit 4 MB Flash.

| Funktionsbereich | Funktion | Reifegrad | Hinweise |
|---|---|---:|---|
| Fahrzeugzugang | Pioneer Standard-CAN V1 passiv empfangen | V | Ein CAN-Pfad, softwareseitig listen-only |
| Fahrzeugzugang | Display-CAN | N | Hardware- und Produktgrenze |
| Fahrzeugzugang | Standard-CAN V2 | N | Nicht Teil des bestätigten Lite-Profils |
| Lokal | WiCAN-basierte lokale Oberfläche | V | Reduzierter Produktumfang |
| Cloud | WiFi/AWS Telemetrie | V | Skalare Altgerätepfade bzw. aktueller Lite-Vertrag |
| Portal | Eigene MOT-Lite-Übersicht | V | Nur tatsächlich verfügbare Werte |
| Portal | MOT Lite Fahrt | V | Fokus auf Leistung, Laden und BMS-Werte |
| Bordnetz | Adaptereigene 12-V-Messung | P | Quelle `adapter_adc`; eigene Gültigkeitsregeln |
| ECU-Version | Passive VCU-Softwareversion | P | REV14 umgesetzt; physische Cloud-Abnahme offen |
| GNSS | Standortdaten | N | Für das aktuelle Lite-Produkt nicht vorgesehen |
| Display | MOT Display über verschlüsseltes BLE | N | Nicht Teil der Lite-Produktaussage |
| Sensorik | Externer 12-V-Monitor oder TPMS | N | Nicht Teil des aktuellen Lite-Umfangs |
| Remote Management | Ziel für spätere Remote OTA | G | Eigene Flash-, ESP32-C3- und Recovery-Freigabe nötig |

## 3. MOT Display und lokale Anzeige

| Funktion oder Wertgruppe | 1.28 | Touch 1.85 | DualEye | Hinweise |
|---|---:|---:|---:|---|
| Fahrzeug-SOC | V | V | V | Vom gebondeten Adapter |
| Geschwindigkeit | V | V | V | Frische Livewerte; danach nicht verfügbar |
| Fahrzeugleistung und Energiefluss | V | V | V | Verbrauch, Rekuperation, Laden |
| Reichweite | V | V | V | Decoder-/Adapterwert |
| Fahrtstatus und Warnungen | V | V | V | Variantenabhängige Darstellung |
| Lade- und Kabelstatus | V | V | V | Nur mit gültiger Quelle |
| 12-V-Spannung | P | P | P | Nur bei zugeordnetem Monitor bzw. qualifizierter Quelle |
| 12-V-Minimum/Maximum | P | P | P | Im verschlüsselten Bordnetz-Snapshot |
| Vier Reifendruckwerte | P | P | P | `--` ohne frische zugeordnete Sensorwerte |
| 12-V-Verlauf | N | V | V | 1.28 zeigt kompakte Seite ohne Verlauf |
| Touch-Navigation | N | V | A | Hardwareabhängig |
| Lokale Einstellungen | A | V | A | Produktvariante beachten |
| Firmware-Update via Adapter | N | P | N | Aktuell nur für die 1.85-Produktlinie aktiviert |
| Cloud für Liveanzeige erforderlich | N | N | N | Anzeige arbeitet lokal über BLE |

Die Display-Verbindung verfällt lokal nach wenigen Sekunden ohne frische
BLE-Telemetrie. Ein älterer Wert wird deshalb nicht als aktueller Livewert
dargestellt. Display-Ziel und tatsächlich laufende Display-Firmware können vom
N16-Adapter als optionaler Systemzustand an die Cloud gemeldet werden.

## 4. Lokale Sensorprodukte

### 4.1 12-V-Batteriemonitor

| Funktion oder Wert | Reifegrad | Einheit/Format | Hinweise |
|---|---:|---|---|
| Sensoridentität und Protokoll | P | normalisierte Geräteidentität | Lokal und explizit zugeordnet |
| Aktuelle Bordnetzspannung | P | V | Kein zuverlässiger Batterie-SOC |
| Begrenztes Minimum und Maximum | P | V | Lokaler Zeitraum/Monitorverlauf |
| Zeitlicher Spannungsverlauf | P | V über Zeit | Lokal und im Portal, wenn freigegeben |
| Quellenkennzeichnung | V | `bm2_ble` | Abgrenzung zur Lite-ADC-Messung |
| Alter, gültig und veraltet | V | Sekunden/Boolean | Verhindert aktuelle Darstellung alter Werte |
| Unterspannungszustand | P | Boolean | Qualifizierte GEL-Grenzen |
| Überspannungszustand | A | Boolean | Nur bei unterstützter/qualifizierter Quelle |
| E-Mail-/SMS-Warnung | P | Ereignis | Opt-in, verifizierte Ziele und Freigaben nötig |

### 4.2 Reifendrucksensoren

| Funktion oder Wert | Reifegrad | Einheit/Format | Hinweise |
|---|---:|---|---|
| Vorne links/rechts, hinten links/rechts | P | vier feste Positionen | Jede Position besitzt eine explizite Identität |
| Druck | P | bar | Zwei BLE-Protokollfamilien dekodiert |
| Technische Temperaturbeobachtung | P | °C | Noch kein allgemeines Produktversprechen |
| Identität und Protokoll | P | normalisierte Kennung | Nur lokal administrierbar |
| Alter, gültig und veraltet | V | Sekunden/Boolean | Aktuell 10 min, letzter Wert bis 1 h, danach `--` |
| Niederdruckalarm | P | `<= 1.70 bar` | Rot; optional tägliche E-Mail im Pilot |
| Normalbereich | P | `1.71–2.00 bar` | Normale Darstellung |
| Erhöhter Druck | P | `> 2.00 bar` | Dezente Warnfarbe, keine Pilot-E-Mail |
| Automatische Zuordnung naher Sensoren | N | – | Bewusst ausgeschlossen |

## 5. MOT Portal

### 5.1 Seiten und Benutzerfunktionen

| Portalbereich | Funktionen | Reifegrad |
|---|---|---:|
| Dashboard | Livezustand, Kernwerte, Reichweite, Batterie, Verbindung, Fahrzeugzugang, Softwareversionen | V/P je Datenquelle |
| Fahrt | Fahrrelevante Werte, Energiefluss, Strecke, Verbrauch, Höhenmeter, Rekuperationsspitze | V/P je Firmware und Evidenz |
| Historie | SOC, Geschwindigkeit, Leistung, Laden/Kabel, 12-V-Verlauf; 24 h/7 d/30 d | V/P |
| MOT Lite | Begrenzte Standard-CAN- und Adapterwerte | V |
| MOT Lite Fahrt | Leistung, SOC, Laden, Spannung/Strom und Frische | V |
| Einstellungen | Sprache, Einheitensystem, Fahrzeugwerte, Benachrichtigungspräferenzen | V/P |
| Fahrzeugauswahl | Autorisierte Fahrzeuge, letzte Auswahl, sichere Validierung | V |
| Layout | Desktop-/Mobilreihenfolge pro Browser anpassen und zurücksetzen | V |
| Read-only-Freigabe | Zusätzlicher `VIEWER` neben genau einem `OWNER` | P |
| Administration | Bestehende Pilotfunktionen über getrennte sichere Pfade | P |
| Zentrales Management | Einheitliche Benutzer-, Geräte-, Service- und Lifecycle-Verwaltung | G |

### 5.2 Darstellung und Personalisierung

| Funktion | Verfügbarkeit | Hinweise |
|---|---:|---|
| Deutsch, Englisch, Französisch, Italienisch | V | Deutsch ist Standard und Fallback |
| Metrische Einheiten | V | km, km/h, kWh/100 km |
| UK-Einheiten | V/P | mi, mph, mi/kWh; einzelne Hosted-Abnahmen offen |
| Gemeinsame Frischeanzeige | V | `Stand: … · aktuell/veraltet` |
| Persönliche Reichweitenprognose | V | Aus gültigen Fahrten, mit konservativem Fallback |
| Konfigurierbare SOC-Reserve | V | Reichweite bis Reserve und bis 0 % |
| Fahrt-Seite mit hellem Tagesmodus | V | Browserlokal für Smartphone |
| Bildschirm-Wachhaltung auf Fahrt-Seiten | V | Explizite Benutzeraktion |
| Desktop-/Mobil-Layouts | V | Responsive Darstellung |

## 6. MOT Cloud und Datenservices

| Service | Funktion | Reifegrad | Produktgrenze |
|---|---|---:|---|
| Geräteidentität | Fahrzeug, Adapter, Firmware, Board und Decoderprofile | V | Nur autorisierte Zuordnung |
| Live State | Aktueller normalisierter Fahrzeug- und Gerätezustand | V | Retention ist nicht automatisch Frische |
| WebSocket | Autorisierte Live-Aktualisierung im Portal | V | Nutzer-/Fahrzeugisolation |
| History | Zeitreihen für freigegebene Signale | V/P | Servicefreigabe erforderlich |
| Fahrten | Beginn, Ende, Strecke, Energie, Rekuperation und Evidenz | V/P | Firmware- und Backendstand abhängig |
| Ladevorgänge | Ladeereignisse, Energie und Abdeckung | V/P | Fehlende Evidenz bleibt sichtbar |
| Offline History Backfill | Nachreichen begrenzter SOC-/Speed-/12-V-Daten | P | Lokaler Cache plus Cloudfreigabe |
| Offline Fahrten Backfill | Nachreichen abgeschlossener kompakter Fahrten | P | Separates Journal und Acknowledgement |
| Berichte | Fahrt-, Lade- und Tageszusammenfassungen | P | E-Mail-Kanal und Präferenz nötig |
| Benachrichtigungen | Ereignisbasierte E-Mail und SMS | P | Verifikation, Opt-in, Freigabe und Limits |
| ABRP Bridge | SOC, Ladezustand und Leistung für ein freigegebenes Fahrzeug | P | Isolierter Spezialservice |
| Remote OTA | Gesteuerte, signierte Geräteupdates | G | Nicht produktiv implementiert |
| Remote-Konfiguration | Versionierter Desired/Applied/Reported-Vertrag | G | Nicht produktiv implementiert |

## 7. Management und optionale Services

### 7.1 Geplantes Management-Portal

| Managementfunktion | Zielstatus |
|---|---:|
| Benutzer, Rollen und Fahrzeugzugriffe anzeigen | G |
| Genau einen `OWNER` und kontrollierte `VIEWER` verwalten | G/P |
| Fahrzeug-, Adapter- und Hardwareinventar verwalten | G |
| Modellprofil, Firmwareziel und Gerätezustand anzeigen | G |
| Services und Abos freigeben, sperren und widerrufen | G |
| Voraussetzungen getrennt anzeigen | G |
| Support-, Austausch-, Übergabe- und Löschprozesse | G |
| Änderungen zuerst prüfen, danach explizit anwenden | G |
| Datenschutzkonformes Audit jeder Mutation | G |
| Staging, Canary-Gruppen, Rollback und Incident-Unterstützung | G |

### 7.2 Geplante Service-Entitlements

Ein Service wird künftig nicht allein durch ein Paketlabel aktiv. Er benötigt
getrennte Zustände für Berechtigung, Konfiguration, Verifikation und effektive
Laufzeitaktivierung.

| Optionaler Service | Mögliche Voraussetzung | Zielstatus |
|---|---|---:|
| Live-Telemetrie | aktiver Fahrzeugzugriff und gültige Geräteidentität | G, heute Pilotlogik |
| History | History-Berechtigung | G, heute Allowlist |
| Offline Backfill | Berechtigung, Gerätepolicy, lokaler Cache aktiv | G, heute Pilotlogik |
| E-Mail | Berechtigung, bestätigte Adresse, Fahrzeugpräferenz | G, heute Pilotlogik |
| Berichte | aktiver E-Mail-Kanal und gewählte Berichte | G, heute Pilotlogik |
| SMS | Berechtigung, verifizierte Nummer, Land/Tier, Limits und Opt-in | G, heute Pilotlogik |
| Mobilfunk-Datenabo | freigegebene Pro-Hardware, Providervertrag und aktive SIM/eSIM | G |

## 8. Technischer Wertekatalog

### 8.1 Fahrzeug- und Fahrwerte

| Wert | Kanonischer Schlüssel | Einheit/Typ | MOT WiFi/Pro | MOT Lite | Display | Portal |
|---|---|---|---:|---:|---:|---:|
| Fahrzeug-SOC | `display/soc` | % | V | N | V | V |
| Lite Display-SOC | `bms/soc_display` | % | A | V | N | V |
| Interner SOC-Kandidat | `bms/soc_internal` | % | A | A | N | P |
| Standard-SOC V2 | `bms/standard_soc` | % | A | N | A | P |
| Batteriezustand V2 | `bms/soh_percent` | % | A | N | A | P |
| Geschwindigkeit | `display/speed_kmh` | km/h | V | N | V | V |
| Kilometerstand | `display/odometer_km` | km | V | N | V | V |
| Feste geschätzte Reichweite | `display/estimated_range_km` | km | V | N | V | V |
| Persönliche Reichweite | Backend-Ableitung | km/mi | A | N | N | V |
| Fahrzeugleistung | `bms/vehicle_power_w` | W | A | V | V | V |
| Packleistung | `bms/pack_power_w` | W | A | V | A | V |
| Packspannung | `bms/pack_voltage` | V | A | V | A | V |
| Packstrom | `bms/pack_current` | A | A | V | A | V |
| Rekuperation aktiv | `bms/is_regenerating` | Boolean | A | V | V | V |
| Entladung aktiv | `bms/is_discharging` | Boolean | A | V | A | V |
| Zellminimum-Kandidat | `bms/cell_min_mv` | mV | A | V | N | P |
| Zellmaximum-Kandidat | `bms/cell_max_mv` | mV | A | V | N | P |
| Zelldifferenz-Kandidat | `bms/cell_delta_mv` | mV | A | V | N | P |
| Energie bezogen | `journey/energy_drawn_wh` | Wh | V | N | A | V |
| Energie rekuperiert | `journey/energy_regen_wh` | Wh | V | N | A | V |
| Rekuperationsspitze | `journey/regen_peak_w` | W | V | N | A | V |
| Fahrtenkennung | `journey/energy_counter_id` | Text | V | N | N | V |

### 8.2 Lade- und Fahrzeugzugangswerte

| Wert | Kanonischer Schlüssel | Typ/Einheit | Verfügbarkeit und Grenze |
|---|---|---|---|
| Lädt | `charging/is_charging` | Boolean | Decoderabhängig |
| Kabel eingesteckt | `charging/plugged` | Boolean | Nur mit gültigem Standard-CAN-Status |
| Lade-/Leistungsanzeigewert | `charging/power_display` | Integer | Decoderwert |
| Vorzeichenbehaftete Leistung | `charging/power_signed` | 0.1 kW | Verbrauch positiv, Laden/Rekuperation negativ |
| Elektronischer Schlosswert gültig | `access/central_lock_valid` | Boolean | Beim Laden bewusst ungültig |
| Elektronisch verriegelt | `access/central_locked` | Boolean | Kein Beweis für mechanische Verriegelung |
| Tür offen | `access/door_open` | Boolean | Elektronisch beobachteter Display-CAN-Zustand |

### 8.3 Standortwerte

| Wert | Kanonischer Schlüssel | Einheit | Hinweise |
|---|---|---|---|
| Breitengrad | `location/latitude` | Grad | Nur bei gültigem GNSS-Fix |
| Längengrad | `location/longitude` | Grad | Nur bei gültigem GNSS-Fix |
| GNSS-Geschwindigkeit | `location/speed_kmph` | km/h | Historische Schreibweise ist Vertragsbestandteil |
| Höhe | `location/altitude_m` | m | Rohwert; Backend filtert Höhenmeter separat |
| Satelliten | `location/satellites` | Anzahl | Hardwareabhängig |
| Horizontale Genauigkeit | `location/hdop` | Zahl | Nicht auf allen Zielplattformen |
| Alter des Fixes | `location/age_ms` | ms | Nicht auf allen Zielplattformen |
| Positive/negative Höhenmeter | Backend-Fahrtenwert | m | Nur bei ausreichender gefilterter Evidenz |

### 8.4 Geräte- und Systemwerte

| Wert | Kanonischer Schlüssel | Typ | Hinweise |
|---|---|---|---|
| Geräte-ID | `system/device_id` | Text | Autorisierte Geräteidentität |
| Gerätename | `system/device_name` | Text | Konfigurierter Name |
| Firmwareversion | `system/firmware_version` | Text | Releaseidentität beachten |
| Board | `system/board` | Text | Build-/Hardwareziel |
| CAN1-Profil | `system/can1_profile` | Text | Versionierter Decoderkey |
| CAN2-Profil | `system/can2_profile` | Text | `disabled`, wenn nicht verfügbar |
| IP-Adresse | `system/ip_address` | Text | Datenschutz- und Supportgrenze beachten |
| Netzwerkmodus | `system/network_mode` | Text | WiFi/LTE abhängig vom Produkt |
| MQTT-Transport | `system/mqtt_transport` | Text | Aktiver Telemetrietransport |
| WiFi-Signal | `system/wifi_rssi` | dBm | Nur bei WiFi |
| Laufzeit | `system/uptime_sec` | s | Seit letztem Start |
| Letzte Sichtung | `system/last_seen_utc` | UTC | Nicht mit Signalfrische verwechseln |
| Online-Status | `status/online` | Boolean | Last Will und Birth |
| Bootgrund | `system/boot_reason` | Text | Diagnosewert |
| Heartbeat | `system/heartbeat` | JSON | Nicht retained |
| Display-Ziel | `system/display_target` | Text | Optional; nur kompatible N16-Paare |
| Display-Firmware | `system/display_firmware_version` | Text | Tatsächlich vom Display gemeldet |
| VCU-Software | `vehicle/vcu_software_version` | Version | Passiv empfangen; VCU bestätigt |
| IPC-Software | `vehicle/ipc_software_version` | Version | Kandidat, produktabhängig |
| BDU-Software | `vehicle/bdu_software_version` | Version | Kandidat, produktabhängig |

### 8.5 12-V- und Reifenwerte

| Wert | Kanonischer Schlüssel | Einheit/Typ | Hinweise |
|---|---|---|---|
| Bordnetzspannung | `system/supply_voltage` | V | Quelle separat auswerten |
| Spannung gültig | `system/supply_voltage_valid` | Boolean | `false` nach Start und nach Ablauf |
| Spannung veraltet | `system/supply_voltage_stale` | Boolean | Altersgrenzen quellenabhängig |
| Spannungsquelle | `system/supply_voltage_source` | Text | `bm2_ble` (externer BM2/BM6-Monitor) oder `adapter_adc` |
| Quellenalter | `system/supply_voltage_source_age_s` | s | Alter beim Erstellen des Zustands |
| Unterspannung | `system/supply_undervoltage` | Boolean | Nur qualifizierte Quelle |
| Überspannung | `system/supply_overvoltage` | Boolean | Wenn von Quelle unterstützt |
| Reifendruck je Position | `vehicle/tyre_pressure_<position>` | bar | `front_left`, `front_right`, `rear_left`, `rear_right` |
| Reifendruck gültig | `..._valid` | Boolean | Alte Zahl ignorieren, wenn `false` |
| Reifendruck veraltet | `..._stale` | Boolean | Ab 10 Minuten bis 1 Stunde |
| Alter je Position | `..._age_s` | s | Alter der letzten Beobachtung |
| Niederdruckalarm | `vehicle/tyre_pressure_alarm` | Boolean | Mindestens ein retained Wert `<= 1.70 bar` |

## 9. Bewusste Produktgrenzen

- MOT sendet im normalen Nutzerbetrieb keine Diagnoseabfragen, Wake-up-Frames,
  UDS-Kommandos oder Steuertelegramme an das Fahrzeug.
- Unbestätigte Werte werden nicht allein aufgrund technischer Dekodierbarkeit als
  Produktfunktion beworben.
- Ein einzelner 12-V-Spannungswert ist kein verlässlicher Batterie-Ladezustand.
- Elektronische Schlossdaten sind kein Nachweis der physischen Fahrzeugsicherung.
- Retained Cloudwerte sind nicht automatisch aktuell; Gültigkeit, Alter und
  Empfangszeit müssen gemeinsam betrachtet werden.
- Ein Cloud-Abo darf keine lokalen Sensoren zuordnen oder Fahrzeugrechte vergeben.
- MOT Lite erhält keine stillschweigenden Funktionen der N16- oder Pro-Linie.
- Remote OTA, Remote-Konfiguration, Service-Entitlements und das zentrale
  Management-Portal bleiben geplante Produktelemente, bis ihre eigenen
  Sicherheits-, Staging- und Freigabegates erfüllt sind.

## 10. Verwendung für Produktunterlagen

Für externe Unterlagen sollte aus diesem Katalog jeweils ein begrenzter,
zielgruppengerechter Ausschnitt verwendet werden:

- **Fahrerpräsentation:** Nutzen, lokale Anzeige, Portal, Kernwerte und klare
  Pilotgrenzen.
- **Produktpräsentation:** Produktfamilie, Variantenvergleich, Services,
  Zubehör und Optionen.
- **Managementpräsentation:** Reifegrad, Geschäftsmodelle, Go-live-Gates,
  Risiken und notwendige Sprints.
- **Technisches Datenblatt:** freigegebene Hardware, Schnittstellen, Signalwerte,
  Einheiten, Update- und Betriebsgrenzen.

Geplante Funktionen dürfen erst nach einer formalen Produktfreigabe aus der
Kategorie `G` in ein verfügbares Verkaufsversprechen übernommen werden.

## Verbindliche Referenzen

- `docs/governance/CURRENT_STATUS.md`
- `docs/governance/WORK_ORDER.md`
- `docs/governance/ENGINEERING_BACKLOG.md`
- `docs/hardware/overview.md`
- `docs/hardware/mot-display.md`
- `docs/hardware/local-vehicle-sensors.md`
- `docs/dashboard/overview.md`
- `docs/api/mqtt-topics.md`
- `docs/architecture/remote-device-management.md`
- `docs/architecture/service-entitlements.md`
- `docs/hardware/mot-steckadapter-positionspapier.md`
