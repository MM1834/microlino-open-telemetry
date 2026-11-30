# MOT als kostengünstiger, steckbarer Telemetrieadapter

> **Dokumenttyp:** Technisches Positionspapier  
> **Projekt:** Microlino Open Telemetry (MOT)  
> **Stand:** 30. Oktober 2026  
> **Status:** Aktualisierte technische und produktstrategische Positionierung  
> **Vorgänger:** Positionspapier vom 20. September 2026

## Kernaussage

MOT bleibt im Kern ein kostengünstiger, steckbarer und nachweisbar passiver Telemetrieadapter. Er empfängt vorhandene Fahrzeugdaten, verarbeitet sie lokal und stellt sie je nach Produktvariante auf einem lokalen Display, im geschützten Portal oder über klar abgegrenzte Integrationen bereit. MOT sendet im normalen Nutzerbetrieb keine Diagnoseabfragen, Wake-up-Frames, UDS-Kommandos oder Steuertelegramme an das Fahrzeug.

Die ursprüngliche Abgrenzung gegenüber einer teuren proprietären Fahrzeug-TCU bleibt richtig. Der aktuelle Projektstand erweitert dieses Zielbild jedoch von einem einzelnen DIY-Adapter zu einer modularen Produktfamilie:

- **MOT WiFi** als kostengünstige Adapterbasis für WLAN oder persönlichen Hotspot
- **MOT Pro** als optionale Mobilfunkvariante mit eigener SIM oder einem späteren MOT Daten-Abo
- **MOT Lite** als funktional begrenzter Einstieg auf bestehender WiCAN-Hardware
- **MOT Display** als lokale, cloudunabhängige Anzeige
- **Lokale Sensorerweiterungen** für 12-V-Bordnetz und Reifendruck
- **MOT Portal und digitale Services** für Fahrten, Laden, Historie, Berichte und Benachrichtigungen
- **Management- und Betreiberfunktionen** als Voraussetzung für skalierbaren Betrieb und spätere Flottenangebote

Die Produktfamilie verändert die Sicherheitsgrenze nicht. Fahrzeugzugriff, lokale Anzeige, Cloudtransport, Benutzerzugriff und optionale Services bleiben getrennte Schichten mit eigenen Freigaben.

## 1. Ausgangslage und Entwicklung des Projekts

MOT entstand als DIY-Lösung mit sehr niedrigen Hardwarekosten, nachvollziehbarer Firmware und geringer Herstellerbindung. Industrielle Telematikgeräte lösen zwar Gehäuse-, Mobilfunk-, Gerätemanagement- und Zertifizierungsthemen teilweise vor, verschieben das Produkt aber in eine höhere Kosten- und Abhängigkeitsklasse.

Die praktische Erfahrung mit parametrierten Flottentrackern bestätigt diesen Zielkonflikt:

- höhere Geräte- und Betriebskosten
- eingeschränkte eigene Logik oder vertraglich begrenzte Anpassbarkeit
- Abhängigkeit von Hersteller-Cloud, Firmware und Konfigurationswerkzeugen
- mögliche laufende Kosten für SIM, Plattform, FOTA und Gerätemanagement
- Zertifizierungen, die die Bewertung der MOT-Gesamtfunktion und der Installation nicht ersetzen

Seit dem ersten Positionspapier hat sich MOT technisch deutlich weiterentwickelt. Der Projektstand umfasst heute einen kontrollierten Portalbetrieb, mehrere Adapter- und Displayvarianten, lokale Firmwareupdates, optionale Sensorwerte, Benachrichtigungen, ABRP-Integration und einen wachsenden Satz verifizierter Fahrzeugprofile. Damit verschiebt sich die zentrale Frage von der technischen Machbarkeit zur kontrollierten Produktisierung.

### Strategische Konsequenz

Eine klassische Industrie-TCU bleibt als spätere Integrations- oder Sonderplattform denkbar. Sie soll jedoch weder die offene MOT-Architektur noch die kostengünstige Referenzhardware bestimmen. Die bevorzugte Produktstrategie bleibt eine eigene, eng definierte Hardwarefamilie mit klarer Receive-only-Grenze.

## 2. Empfohlenes Zielbild

MOT wird als nachrüstbares System positioniert, das eine Benutzerin oder ein Benutzer ohne dauerhaften Eingriff in das Fahrzeug anschliessen und wieder entfernen kann. Der Adapter empfängt Daten, verarbeitet sie lokal und gibt sie über explizit aktivierte Wege weiter.

| Prinzip | Bedeutung für MOT |
|---|---|
| Steckbar | Keine dauerhafte Fahrzeugmontage. Definierter Kabelsatz oder Adapterstecker mit mechanischer Entlastung. |
| Receive-only | CAN ausschliesslich empfangen. Keine Diagnoseabfragen oder Steuertelegramme im normalen Nutzerbetrieb. |
| Lokal zuerst | Konfiguration, Status, Telemetrie und MOT Display bleiben ohne Hersteller-Cloud nutzbar. |
| Cloud optional | AWS IoT, privates MQTT und weitere Dienste ergänzen die Grundfunktion. |
| Offen | Firmware, Telemetriemodell und Decoderprofile bleiben nachvollziehbar und portierbar. |
| Modular | WiFi, Mobilfunk, Display, Sensoren und digitale Services erhalten getrennte Produkt- und Freigabegrenzen. |
| Minimal | Nur erforderliche Schnittstellen, Funkwege und Daten werden aktiviert. |

### Technische Sicherheitsgrenze

- Beide CAN-Eingänge bleiben hardwareseitig im passiven Empfangsbetrieb.
- Transceiver-TXD bleibt rezessiv oder physisch getrennt.
- Eine Service-Verbindung ist im normalen Nutzerbetrieb nicht zugänglich.
- Ein Firmwarefehler allein darf keine aktive CAN-Übertragung ermöglichen.
- Versorgung und Schnittstellen benötigen Verpol-, Überstrom-, ESD- und Fahrzeugtransientenschutz.
- Eine interne Lithium-Batterie wird nach Möglichkeit vermieden.
- Lokale Sensoren werden nur nach authentifizierter Zuordnung akzeptiert.
- Cloud oder Display dürfen Sensorzuordnungen nicht stillschweigend verändern.

Receive-only darf keine reine Softwareeinstellung sein. Die passive Grenze muss elektrisch, mechanisch und durch Tests nachvollziehbar sein.

## 3. Produktfamilie

### 3.1 MOT WiFi

MOT WiFi ist die kostengünstige Basisvariante. Sie verwendet WLAN am Standort oder einen persönlichen Hotspot für Cloudfunktionen. Lokale Weboberfläche, Diagnose, WebFlash, Recovery und kompatibles MOT Display bleiben unabhängig von einem dauerhaft verfügbaren Cloudzugang.

**Vorgesehener Umfang:**

- passiver Standard- und Display-CAN-Empfang auf geeigneter Hardware
- lokales Setup und lokale Gerätezustände
- Portalzugang bei verfügbarer Netzwerkverbindung
- lokale Displaykopplung über verschlüsseltes BLE
- optionale, explizit zugeordnete 12-V- und TPMS-Sensoren

MOT WiFi bildet die bevorzugte Grundlage für einen günstigen Einstieg und für Fahrzeuge, die regelmässig in Reichweite eines bekannten WLANs oder Hotspots stehen.

### 3.2 MOT Pro

MOT Pro ergänzt den Telemetrieadapter um eine Mobilfunkanbindung. Die Variante adressiert Telemetrie unterwegs ohne Smartphone-Hotspot. GNSS kann eine separate Produktoption bleiben, sofern Nutzen, Datenschutz, Energiebedarf und Zulassungsweg geklärt sind.

Zwei Geschäftsmodelle bleiben möglich:

1. Die Kundschaft stellt SIM, APN und Datenvertrag bereit.
2. MOT bündelt Mobilfunk und Betrieb in einem wiederkehrenden Daten-Abo.

Die zweite Variante erfordert Providervertrag, SIM- oder eSIM-Lifecycle, Roamingregeln, Kostenkontrolle, Supportprozesse und eine klare Trennung zwischen Hardwarekauf und digitalem Service.

LTE/TLS zu AWS IoT ist auf Pilot-Hardware funktional nachgewiesen. Dauerlauf, schwaches Signal, Energiebedarf, Roaming und Recovery bleiben vor einer Produktfreigabe zu qualifizieren.

### 3.3 MOT Lite

MOT Lite verwendet bestehende WiCAN-Hardware und einen bewusst begrenzten Funktionsumfang. Es eignet sich als Einstieg, wenn ein einzelner bestätigter CAN-Pfad und eine reduzierte Portalansicht genügen.

MOT Lite ersetzt nicht die N16-basierte Produktlinie. Display-CAN, MOT Display, lokale Sensorerweiterungen und weitere Hardwarefunktionen bleiben je nach Plattform ausgeschlossen. Diese klare Abgrenzung verhindert, dass die Einstiegslösung ein nicht erfüllbares Vollproduktversprechen erzeugt.

### 3.4 MOT Display

MOT Display bringt die wichtigsten Werte direkt ins Fahrzeug. Die Anzeige erhält verschlüsselte BLE-Daten vom kompatiblen Adapter und benötigt für Livewerte weder WLAN noch Portal noch AWS.

Aktuelle Varianten:

- **1,28-Zoll-Display:** kontrollierte Pilotversion mit SOC, Geschwindigkeit, Leistung, Reichweite, Fahrt, Warnungen sowie kompakter 12-V-/TPMS-Seite
- **1,85-Zoll-Touch:** stabile Produktsoftware ist veröffentlicht. Touch-Navigation, DE/EN/FR/IT, metrische und UK-Einheiten sowie lokale Einstellungen sind umgesetzt. Die abschliessende physische Upgrade- und Feldsequenz bleibt Teil der Freigabe.
- **DualEye:** technisch unterstützte Anzeige für Pilot- und Entwicklungszwecke

Der Adapter kann ein gebondetes 1,85-Zoll-Display lokal aktualisieren. Die Übertragung prüft Datensatz-CRC und vollständigen SHA-256-Digest vor der Aktivierung. Dieser lokale Updatepfad ist ein wichtiger Baustein für Wartbarkeit ohne Austausch des Displays.

### 3.5 Lokale Sensorerweiterungen

MOT kann passive CAN-Telemetrie durch explizit zugeordnete BLE-Sensoren ergänzen.

**12-V-Batteriemonitor:**

- ein lokal zugeordneter BM2/BM6-kompatibler Monitor
- aktueller Spannungswert, begrenztes Minimum/Maximum und Verlauf
- Darstellung auf MOT Display und im geschützten Portal
- qualifizierte Warn- und Benachrichtigungspfade im Pilot

Ein einzelner Spannungswert ist kein verlässlicher Ladezustand der 12-V-Batterie. Montage, Ruhestrom und Alarmgrenzen bleiben Teil der Produktqualifikation.

**Reifendrucksensoren:**

- vier stabile Radpositionen
- zwei externe BLE-Protokollfamilien technisch dekodiert
- Identität, Zuordnung, Frische, Gültigkeit und Druckumrechnung implementiert
- N16-Produktkandidat bleibt ohne explizite Zuordnung inaktiv
- Fahrzeugfahrt, Zubehörmechanik und Langzeitverhalten bleiben offene Qualifikationspunkte

Der Adapter ist Eigentümer der Sensorzuordnung. Portal und Display dürfen keine Zuordnung anlegen oder verändern.

### 3.6 MOT Portal und digitale Services

Das Portal stellt Livewerte, Historie, Fahrten, Laden, Reichweite, Berichte und Benachrichtigungen bereit. Vier Sprachen sowie metrische und UK-Einheiten sind im kontrollierten Pilot verfügbar.

Digitale Services werden getrennt vom Hardwareprodukt behandelt. Dazu gehören beispielsweise Historie, Berichte, E-Mail, SMS, ABRP, Offline-Backfill, Read-only-Fahrzeugfreigaben und spätere Flottenauswertungen.

Für ein skalierbares Angebot muss MOT die administrative Berechtigung eines Services von seiner Konfiguration und Verifikation trennen. Ein Abo darf beispielsweise SMS erlauben, eine Zustellung wird aber erst aktiv, wenn Nummer, Einwilligung, Freigabe und serverseitige Schutzgrenzen vollständig erfüllt sind.

### 3.7 Management- und Betreiberfunktionen

Der kontrollierte Pilot verwendet heute mehrere sichere, aber teilweise getrennte Administrationswege. Vor einer breiten Vermarktung braucht MOT ein einheitliches Management-Portal für:

- Benutzer, Fahrzeuge, Besitz und Read-only-Rollen
- Hardwareinventar, Modellprofil, Firmwareziel und Gerätezustand
- Servicefreigaben, Abos und effektiven Aktivierungsstatus
- Support, Audit, Sperrung, Übergabe und Löschprozesse
- Staging, Freigaben und nachvollziehbare Änderungen

Diese Funktionen sind keine Komfortergänzung. Sie sind eine Voraussetzung für skalierbaren Betrieb und klare Verantwortlichkeiten.

## 4. Architektur und Vertrauensgrenzen

MOT trennt sechs Verantwortungsbereiche:

1. **Fahrzeugzugriff:** passive CAN-Empfangspfade und bestätigte Decoderprofile
2. **Lokale Verarbeitung:** Normalisierung, Gültigkeit, Offline-Puffer und lokale Weboberfläche
3. **Lokale Peripherie:** gebondetes MOT Display und explizit zugeordnete Sensoren
4. **Transport:** WLAN, Mobilfunk, AWS IoT oder privates MQTT
5. **Cloud und Portal:** Speicherung, Auswertung, Benachrichtigungen und Benutzerzugriff
6. **Administration:** Fahrzeugzuordnung, Rollen, Services, Firmwarefreigaben und Audit

Eine Freigabe in einer Schicht hebt die Grenzen einer anderen Schicht nicht auf. Ein Cloud-Abo darf keinen Sensor lokal zuordnen. Ein Display darf keine Fahrzeugberechtigung vergeben. Eine Portalrolle darf keine CAN-Übertragung ermöglichen.

## 5. Fahrzeug- und Decoderstrategie

Microlino Pioneer bleibt das zentrale Referenzfahrzeug. Weitere Fahrzeug-, Batterie- und BMS-Generationen erhalten versionierte Profile mit bestätigten Signalen und Rohdatenevidenz.

Ein Profil hält mindestens Modelljahr, Batterievariante, BMS- oder Antriebsgeneration, Bus, Kennung und Decoder getrennt fest. Unbekannte Fahrzeuge fallen auf einen sicheren Basisumfang zurück. Neue Modelle werden erst nach passiven Vergleichsfahrten und bestätigter Signalqualität freigegeben.

Passive ECU-Softwareversionen für VCU sowie Kandidaten für IPC und BDU sind technisch umgesetzt. Ihre Produktfreigabe folgt derselben Evidenz- und Feldabnahme wie andere Fahrzeugwerte.

## 6. Reifegrad am 30. Oktober 2026

| Bereich | Aktueller Stand | Offene Produktfreigabe |
|---|---|---|
| Portal | Kontrollierter Pilot mit Livewerten, Fahrten, Laden, Berichten, vier Sprachen und Einheitenwahl | Betriebsmodell, Support, Datenschutz- und Vertragsfreigabe |
| N16-Adapter | WebFlash, lokale Updates, AWS, ABRP, lokales MQTT, Display und Sensorpfade technisch umgesetzt | Serienboard, Gehäuse, Kabelsatz, Fertigungsprüfung und Zertifizierung |
| MOT Display 1,28 | Kontrollierte Pilotversion | Serienmechanik und langfristige Feldqualifikation |
| MOT Display 1,85 | Stabile Software veröffentlicht, lokaler OTA-Pfad physisch qualifiziert | abschliessende Upgrade-/Feldsequenz und Produktlabel |
| 12-V-Monitor | Zuordnung, Verlauf, Display, Cloud und Warnpfad im Pilot belegt | Zubehörfreigabe, Montage- und Langzeitqualifikation |
| TPMS | Zuordnung und Datenpfad im N16-Produktkandidat | Fahrt, Mechanik, Genauigkeit und Batterielaufzeit |
| Mobilfunk | LTE/TLS technisch belegt | Hardwarepfad, Provider-/Abo-Modell und Betriebsqualifikation |
| Management | sichere Pilotadministration und erste Read-only-Lifecycle-Evidenz | einheitliches Portal, Staging, Rollen- und Serviceverwaltung |

Der technische Pilot belegt die Kernfunktion. Er ist kein Beleg für eine bereits abgeschlossene Serien- oder Marktfreigabe.

## 7. Stufenweiser Produktpfad

### Stufe 1: DIY und Open Hardware

Bauanleitung, Stückliste, Firmware und reproduzierbare Tests. Nutzer bauen und installieren selbst. Der Fokus liegt auf Lernen, Transparenz und niedrigen Kosten.

### Stufe 2: Kontrollierter Pilotadapter

Vormontierte Geräte für einen begrenzten dokumentierten Nutzerkreis. Definierte Hardwareversion, Kabelsatz, Warnhinweise, Rückverfolgbarkeit, WebFlash, Pilot-Support und Feldbeobachtung.

### Stufe 3: Verkaufspilot

Ein begrenztes Angebot mit klarer Zielgruppe, Preis, Funktionsumfang, Supportgrenze, Datenschutzpaket und messbaren Erfolgskriterien. Nur qualifizierte Hardware- und Servicekombinationen werden angeboten.

### Stufe 4: Kleinserienprodukt

Eigenes Board und Gehäuse, abgesicherte Stromversorgung, garantierte passive CAN-Grenze, formale Konformitätsarbeit, geregelte Fertigung, End-of-line-Test, Seriennummern, Rückverfolgbarkeit und Lifecycle-Prozesse.

## 8. Hardware-Finish und Zertifizierungsweg

Eine spätere MOT-Trägerplatine soll folgende Merkmale besitzen:

- ESP32-C6-N16 oder funktional gleichwertige Plattform
- zwei getrennte CAN-Empfangspfade
- hardwareseitig sichergestelltes Receive-only-Verhalten
- automotive-taugliche 12-V-Versorgung mit Verpol-, Surge- und Load-Dump-Schutz
- definiertes Sleep/Wake- und Ruhestromverhalten
- flammhemmendes geschlossenes Gehäuse
- mechanisch entlasteter Fahrzeuganschluss
- definierte Antennenposition und Servicegrenze
- prüfbare Seriennummer, Firmwareidentität und End-of-line-Test

Steckbar und passiv bedeutet nicht automatisch zertifizierungsfrei. Für das vollständige Produkt sind insbesondere Produktsicherheit, EMV, Funk, Umwelt- und Kennzeichnungspflichten sowie die konkrete Einordnung im Fahrzeugkontext zu prüfen. Die Zertifizierungsroute hängt von finaler Hardware, Funkmodul, Stromversorgung, Einbauart und Zielmärkten ab.

Dieses Positionspapier ist keine Rechts- oder Konformitätsberatung. Vor dem Vertrieb vormontierter Geräte ist eine qualifizierte fachliche und rechtliche Bewertung erforderlich.

## 9. Datenschutz und Produktbetrieb

Vor einem öffentlichen Go-live müssen mindestens folgende Punkte freigegeben sein:

- Datenschutzerklärung mit Zwecken, Datenkategorien, Empfängern, Speicherorten, Fristen und Betroffenenrechten
- Einwilligungsmodell für optionale Auswertungen und Kontaktkanäle
- Nutzungsbedingungen, Supportumfang, Verfügbarkeit und Haftungsgrenzen
- Fahrzeugübergabe, Deaktivierung, Kontolöschung, Datenlöschung und Zertifikatswiderruf
- getrennte Staging-Umgebung für Rollen, Services, Benachrichtigungen und Migrationen
- Monitoring, Kostenkontrolle, Incident-Prozess, Recovery und Rollback

Standort-, Mobilfunk- und Flottendaten erhalten nur dann einen Produktstatus, wenn Zweck, Rechtsgrundlage, Zugriff, Aufbewahrung und Widerruf nachvollziehbar geregelt sind.

## 10. Angebots- und Betriebsmodelle

Eine mögliche Struktur besteht aus:

| Angebot | Hardware | Digitale Services | Betriebsmodell |
|---|---|---|---|
| MOT WiFi | WiFi-only-Adapter | Basisportal, lokale Funktionen, optionales Display | Hardwarekauf plus definierter Basisbetrieb |
| MOT Connected | WiFi-Hardware | Historie, Berichte und Benachrichtigungen | wiederkehrender Service pro Fahrzeug |
| MOT Pro | Mobilnetz-Hardware | Connected-Funktionen, optional GNSS | eigene SIM oder MOT Daten-Abo |
| MOT Fleet | qualifizierte Adaptervarianten | Rollen, Verwaltung und aggregierte Auswertung | Pilotflotten- oder Betreiberangebot |

Diese Namen und Pakete bleiben Arbeitshypothesen. Preis, Gewährleistung, Datenvolumen, Länderabdeckung, Servicegrenzen und Supportumfang brauchen einen Managemententscheid.

## 11. Go-live-Gates

Ein öffentlicher Go-live erfolgt erst nach gemeinsamer Freigabe dieser sechs Bereiche:

1. **Produkt:** Zielgruppe, Angebot, Funktionsumfang und Pilotfeedback sind beschlossen.
2. **Portal und Management:** Staging, Rollen-, Fahrzeug- und Serviceisolation sind abgenommen.
3. **Hardware:** Serienstand, Fertigungsprüfung und Zertifizierungsweg sind definiert.
4. **Datenschutz und Verträge:** Erklärung, Einwilligung, Widerruf, Löschung und Verträge sind freigegeben.
5. **Betrieb:** Monitoring, Kosten, Support, Incident, Recovery und Rollback sind getestet.
6. **Release:** Ein exakter Release-Kandidat hat produktive Smoke-Tests und einen dokumentierten Freigabeentscheid.

Bis diese Gates erfüllt sind, bleibt der kontrollierte Pilot der angemessene Betriebsrahmen.

## 12. Empfehlung

MOT soll seine Differenzierung nicht durch eine teure Standard-TCU aufgeben. Der priorisierte Weg bleibt ein günstiger, offener und nachweisbar passiver Steckadapter. Die heutige Produktfamilie erweitert diesen Kern gezielt:

- MOT WiFi hält die lokale Basis günstig.
- MOT Pro ergänzt Mobilfunk nur dort, wo der Nutzen die zusätzlichen Pflichten rechtfertigt.
- MOT Display schafft lokalen Mehrwert ohne Cloudabhängigkeit.
- Sensorerweiterungen bleiben explizit zugeordnet und qualifiziert.
- Digitale Services erhalten eigene Berechtigungs-, Datenschutz- und Betriebsgrenzen.
- Management-Portal, Serienhardware und Konformitätsarbeit bilden den Weg vom Pilot zum Produkt.

Professionelle TCUs bleiben eine optionale Portierungsplattform für spätere Sonderfälle. Sie sind nicht die Basis der offenen MOT-Produktlinie.

## Interne Referenzen

- `docs/reference/mot-produkt-und-funktionskatalog.md`
- `docs/governance/CURRENT_STATUS.md`
- `docs/governance/WORK_ORDER.md`
- `docs/governance/ENGINEERING_BACKLOG.md`
- `docs/hardware/overview.md`
- `docs/hardware/mot-display.md`
- `docs/hardware/local-vehicle-sensors.md`
- `docs/architecture/overview.md`
- `docs/architecture/service-entitlements.md`
- `docs/architecture/remote-device-management.md`
- `docs/development/release-process.md`

