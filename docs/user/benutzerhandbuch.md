# MOT Benutzerhandbuch

> **Status:** Benutzerhandbuch, erster freigegebener Entwurf
>
> **Gültig für:** MOT Adapter C6-N16, MOT Portal und die vier unterstützten
> MOT-Display-Bauformen
>
> **Letzte Prüfung:** 2026-11-08

Dieses Handbuch beschreibt die Bedienung des MOT Adapters, der MOT Displays und
des MOT Portals. Je nach Microlino-Version, Adapterausstattung und aktivierten
Diensten sind einzelne Werte nicht verfügbar. Ein fehlender oder veralteter Wert
wird als `--` oder ausdrücklich als nicht verfügbar angezeigt und nicht geschätzt.

MOT arbeitet passiv und sendet keine Steuerbefehle an das Fahrzeug. Die Anzeigen
sind Zusatzinformationen. Sie ersetzen weder das originale Kombiinstrument noch
Warnleuchten, vorgeschriebene Fahrzeuganzeigen oder eine fachgerechte Diagnose.

## 1. Schnellstart

1. MOT Adapter über USB-C versorgen und am vorgesehenen OBD2-/CAN-Anschluss
   anschliessen.
2. Bei der Erstinstallation mit dem geschützten Setup-WLAN des Adapters verbinden
   und das lokale Setup abschliessen.
3. Im lokalen UI Fahrzeugprofil, WLAN 1 und optional WLAN 2 sowie die gewünschten
   Dienste prüfen.
4. Ein MOT Display in unmittelbarer Nähe des vorgesehenen Adapters einschalten.
   Das Display speichert nach erfolgreicher Kopplung genau diesen Adapter.
5. Falls MOT Cloud verwendet wird, im Portal Fahrzeug, Einheiten, SOC-Reserve und
   optionale Benachrichtigungen prüfen.

## 2. MOT Adapter

### 2.1 Lokales UI öffnen

Das lokale UI funktioniert ohne MOT Cloud. Es ist erreichbar:

- über die aktuelle IP-Adresse des Adapters im Heim- oder Mobil-WLAN; oder
- über das geschützte Setup-/Fallback-WLAN des Adapters, wenn kein bekanntes WLAN
  verfügbar ist.

Nach dem ersten Setup ist die lokale Administration mit dem Admin-Konto
geschützt. Das Gerätepasswort des Setup-WLANs befindet sich auf der zum Adapter
gehörenden Gerätekennzeichnung. Zugangsdaten nicht mit Portal-Zugangsdaten
verwechseln.

Das lokale UI enthält insbesondere:

| Bereich | Zweck |
|---|---|
| Status | Adapter-, Netzwerk-, Cloud-, CAN- und GPS-Zustand auf einen Blick |
| Einstellungen | Fahrzeugprofil, WLAN, optionale Dienste, Einheiten und Geräteparameter |
| Lokale Geräte | 12-V-Batteriemonitor und vier Reifendrucksensoren suchen und zuordnen |
| Laufzeitdiagnose | CAN-Zähler, GPS-Qualität, Speicher, Verbindungs- und Fehlerhinweise |
| Sicherung/Wiederherstellung | Nicht geheime Konfiguration exportieren oder kompatibel wiederherstellen |
| Lokales OTA | Eine freigegebene Adapter-Firmware lokal einspielen |

Passwörter, private Schlüssel, AWS-Zertifikate, ABRP-Token und zwischengespeicherte
Telemetriedaten sind nicht Bestandteil einer normalen Konfigurationssicherung.

### 2.2 Wichtige Einstellungen

- **Fahrzeugprofil:** CAN1 wird passend zur Fahrzeugversion als Pioneer/V1 oder
  V2 konfiguriert. CAN2 ist der Display-CAN.
- **WLAN 1:** bevorzugtes Heimnetz.
- **WLAN 2:** typischerweise Mobil-Hotspot. Der Adapter wechselt selbständig auf
  ein erreichbares konfiguriertes Netz.
- **MOT Cloud:** kann unabhängig von den lokal gespeicherten Geräte-Zertifikaten
  ein- oder ausgeschaltet werden.
- **Lokales MQTT und ABRP:** optionale, voneinander und von MOT Cloud getrennte
  Dienste. Sie benötigen eigene Zugangsdaten.
- **GPS:** kann bei erkanntem Empfänger aktiviert oder deaktiviert werden. Eine
  Änderung wird nach einem Neustart wirksam.
- **Offline History Cache:** standardmässig aktiv; Details siehe unten.

Nach grösseren Änderungen die Statusseite prüfen und eine aktuelle
Konfigurationssicherung erstellen.

### 2.3 LED-Status des C6-N16

| LED | Bedeutung |
|---|---|
| Weiss pulsierend | Lokales Onboarding noch nicht abgeschlossen |
| Magenta pulsierend | Onboarding abgeschlossen, aber kein konfiguriertes WLAN verbunden |
| Blau | WLAN verbunden, weder MOT Cloud noch lokales MQTT verbunden |
| Grün | MOT Cloud/AWS verbunden |
| Cyan | Nur lokales MQTT verbunden |
| Grün mit Blauanteil | MOT Cloud und lokales MQTT verbunden |
| Orange schnell blinkend | Firmware wird heruntergeladen |
| Rot pulsierend | Startfehler der CAN-Schnittstellen; Diagnose öffnen |

Die LED zeigt den Adapterzustand, nicht die Aktualität einzelner Fahrzeugwerte.
Ein grüner Adapter kann beispielsweise ohne aktive Fahrzeugbusse mit MOT Cloud
verbunden sein.

### 2.4 BLE-Geräte: Reifendruck und 12-V-Batteriemonitor

Sensoren werden nie automatisch aus der Umgebung übernommen. Die Zuordnung
erfolgt ausschliesslich im authentifizierten lokalen UI unter **Lokale Geräte**.

#### 12-V-Batteriemonitor

1. Die Smartphone-App des Batteriemonitors vollständig schliessen.
2. Die zeitlich begrenzte Suche starten.
3. Den erkannten BM2-/BM6-kompatiblen Monitor dem einzigen 12-V-Slot zuordnen.
4. Prüfen, ob aktuelle Spannung und bei unterstützter Hardware weitere Werte
   erscheinen.

#### Reifendrucksensoren (TPMS)

1. Suche starten; das Suchfenster läuft ungefähr zwei Minuten.
2. Jeweils nur einen Sensor durch Bewegung beziehungsweise Montage aufwecken.
3. Die erkannte Kennung bewusst **vorne links**, **vorne rechts**,
   **hinten links** oder **hinten rechts** zuordnen.
4. Alle vier Positionen auf Plausibilität prüfen.

Eine Suche allein ändert keine Zuordnung. Ein Sensor kann nicht zwei Radpositionen
belegen. Nach dem Entfernen einer Zuordnung werden zugehörige Live-, Verlaufs- und
Alarmwerte ungültig.

Reifendruckwerte gelten zehn Minuten als aktuell, danach bis zu einer Stunde als
markierter letzter Wert und anschliessend als nicht verfügbar. Nach einem
Adapter-Neustart bleibt ein Rad `--`, bis sein Sensor erneut empfangen wurde.
Die aktuelle Pilotdarstellung verwendet:

- bis einschliesslich 1,70 bar: rot;
- 1,71 bis 2,00 bar: normal;
- über 2,00 bar: dezenter amberfarbener Hinweis.

Diese Schwellen sind MOT-Darstellungswerte und ersetzen nicht die Vorgabe des
Fahrzeug- oder Reifenherstellers.

### 2.5 Lokales Caching

Der Adapter kann während einer Unterbrechung der MOT-Cloud-Verbindung begrenzte
SOC- und Fahrgeschwindigkeitswerte sowie abgeschlossene Fahrtinformationen lokal
zwischenspeichern. Nach erfolgreicher Wiederverbindung werden bestätigte Daten
mit ihrem ursprünglichen Zeitbezug nachgeliefert.

Wichtig:

- Koordinaten, Routen und Höhenwerte werden nicht im Offline-Cache gespeichert.
- Das Caching benötigt eine zuvor vertrauenswürdig gesetzte Uhrzeit, beispielsweise
  durch NTP oder GPS.
- Bei deaktivierter MOT Cloud pausieren Sammlung und Übertragung; vorhandene Daten
  bleiben erhalten.
- Das Deaktivieren des Cache, eine ausdrückliche Bereinigung oder ein Factory
  Reset löscht wartende Cache-Daten.
- Der Cache ist begrenzt und kein dauerhaftes Fahrtenbuch.

### 2.6 GPS

**GPS erkannt** bedeutet nur, dass gültige NMEA-Daten eintreffen. Erst
**GPS-Fix** bedeutet, dass eine verwendbare Position vorliegt. Nach einem
Kaltstart kann der erste Fix im Freien mehrere Minuten dauern.

Position und Höhe werden nur mit ausreichender Aktualität und Qualität
veröffentlicht. Für die Höhenangabe gelten zusätzliche Filter, unter anderem
mindestens sechs Satelliten, ausreichende HDOP-Qualität, Fahrzeugbewegung und
eine Plausibilitätsprüfung aufeinanderfolgender Punkte. Deshalb kann eine
Koordinate bereits sichtbar sein, während die Höhe noch `--` bleibt.

Die Freigabe der Position an lokales MQTT ist eine eigene Einwilligung. Eine
Deaktivierung verhindert neue Veröffentlichungen, kann aber bereits durch andere
Systeme gespeicherte Kopien nicht zurückholen.

### 2.7 Diagnose und Wiederherstellung

Bei Problemen zuerst folgende Punkte prüfen:

1. **WLAN:** aktives Profil, IP-Adresse, Signalstärke und Internetzugang.
2. **Cloud:** MOT Cloud aktiviert, Zertifikate vorhanden, Uhrzeit gültig und AWS
   verbunden.
3. **CAN:** beide Schnittstellen initialisiert, keine Startfehler und bei aktivem
   Fahrzeug steigende Frame-Zähler.
4. **GPS:** Empfänger erkannt, Satellitenzahl, Fix, HDOP und Ablehnungsgrund der
   Höhenfilterung.
5. **BLE:** zugeordnete Display- und Sensoridentitäten sowie Aktualität der Werte.
6. **Cache:** Anzahl wartender und bestätigter Einträge.

Ein Factory Reset löscht die normale Gerätekonfiguration und startet das lokale
Setup neu. Er ist keine Firmware-Neuinstallation. Bei einem nicht mehr startenden
Adapter bleibt USB/WebFlash der vorgesehene Wiederherstellungsweg.

## 3. MOT Display

### 3.1 Unterstützte Displays

| Display | Bedienung | Typischer Einsatz |
|---|---|---|
| 1,28 Zoll rund, non-touch | Drehen/Neigen des Gehäuses | Kompaktes Zusatz- und Fahranzeige-Display |
| 1,85C rund, Touch | Touch und Seitentaste | Rundes Hauptdisplay mit Einstellungen und Tempowarner |
| 1,28 Zoll DualEye Touch | Touch auf beiden Anzeigen und Taste | Fahrt/Laden links, Zusatzseiten rechts |
| LILYGO T-Display-S3 Long | Touch, Tippen und Wischen | Breites, Microlino-ähnliches Menü- und Informationsdisplay |

Alle Displays beziehen Fahrzeugdaten vom gekoppelten MOT Adapter. Das Display
besitzt keine AWS- oder WLAN-Zugangsdaten und speichert kein Fahrtenprofil. Es
verwirft unbekannte Erweiterungen und zeigt fehlende oder veraltete Werte als
nicht verfügbar.

### 3.2 Display mit dem MOT Adapter koppeln

Bei einem neuen oder zurückgesetzten Display:

1. Nur den gewünschten Adapter in unmittelbarer Nähe betreiben.
2. Display einschalten und die Suche abwarten.
3. Nach **MOT verbunden** kontrollieren, ob Werte und Adapterstatus zum richtigen
   Fahrzeug gehören.

Das Display speichert die erste kompatible, verschlüsselte Verbindung. Später
ignoriert es andere MOT Adapter in der Umgebung.

Zum bewussten Wechsel auf einen anderen Adapter die Seite **MOT Status** öffnen
und die angezeigte Kopplungsgeste ungefähr drei Sekunden halten:

- 1,85C und S3 Long: Touch beziehungsweise Taste halten;
- DualEye: Taste oder kontinuierlichen Touch halten;
- 1,28 non-touch: die angezeigte zweistufige Drehgeste ausführen – drei Sekunden
  in eine Richtung, neutral stellen und innerhalb des Bestätigungsfensters drei
  Sekunden in die Gegenrichtung halten.

Dabei werden gespeicherte Adapteradresse und BLE-Bindung gelöscht. Normales
Aus-/Einschalten löst keine neue Kopplung aus.

### 3.3 Gemeinsame Anzeigen und Farben

Je nach Displaygrösse werden folgende Seiten angeboten:

- **Fahrt:** SOC, Leistung, Geschwindigkeit, Restreichweite und Zustand;
- **Aktuelle Fahrt:** Distanz, Dauer, Durchschnittsverbrauch,
  Rekuperationsmaximum und – bei gültigem GPS – Höhe/Höhenmeter;
- **Traktionsbatterie:** unter anderem V2-SOH, Packspannung, Strom und
  Zellspannungsdifferenz, soweit verfügbar;
- **Laden:** aktueller SOC, Ladeleistung, geladene Energie und letzter
  abgeschlossener Ladevorgang;
- **Fahrzeug / 12 V:** Reifendrücke, 12-V-Spannung und auf grösseren Displays ein
  begrenzter Verlauf;
- **Position:** gültige Position und Höhe;
- **MOT Status:** Verbindung, WLAN 1/2, IP/AP, MOT Cloud und Firmwarestand;
- **Tempo:** manuell gewählter Tempowarner;
- **Einstellungen:** Sprache, metrisch/UK, Synchronisationsquelle und Ausrichtung;
- **MOT:** Präsentations-/Spass-Seite.

Die Leistungsdarstellung folgt grundsätzlich diesem Farbschema:

- orange/rot: Verbrauch beziehungsweise Traktion;
- grün/türkis: Rekuperation;
- blau oder grün: Laden beziehungsweise Ladefortschritt;
- grün bei Statuswerten: aktive oder bestätigte Verbindung;
- amber/gelb: Hinweis oder noch nicht kritische Abweichung;
- rot: Alarm, kritischer Wert oder Fehlerzustand.

### 3.4 Normaler Fahrtscreen und Fahranzeige

Der normale Fahrtscreen ist für den Alltag reduziert. Er priorisiert SOC,
Leistung, Geschwindigkeit/Tempowarner, Restreichweite und Fahrtwerte. Zusätzliche
Display-CAN-Symbole können bewusst ausgeblendet sein.

Die erweiterte **Fahranzeige** ist für den Ausfall oder die Diagnose des
originalen Fahrzeugdisplays vorgesehen. Sie kann – abhängig vom Display –
zusätzlich zeigen:

- linken/rechten Blinker und Warnblinker;
- Feststellbremse `(P)`;
- Fahrstufe N/D/R;
- lokal decodierten Lichtzustand;
- Sport/Eco-Kandidat;
- lokale Fahrzeugwarnungen.

Auf dem 1,85C und S3 Long wird die Fahranzeige durch langes Halten im vorgesehenen
Bereich des Fahrtscreens ein- oder ausgeschaltet. Beim S3 Long ist dies der linke
Teil der Fahrtseite, ungefähr fünf Sekunden. Die Anzeige verwendet nur einen
feinen roten Rahmen und **Modus beenden**; sie wird nicht als Ersatz für das
Originalinstrument bezeichnet.

Licht, Fahrstufe und Modus beruhen teilweise auf lokal bestätigten oder noch
begrenzten Display-CAN-Zuordnungen. Fernlicht wird mit der aktuellen Zuordnung
nicht zuverlässig unterschieden. Diese Werte werden nicht als allgemeine
Cloud-Telemetrie verwendet.

### 3.5 Bedienung nach Displaytyp

#### 1,28 Zoll non-touch

- Kurzes Drehen/Neigen nach links oder rechts wechselt die Seite; zuerst wieder
  in die Neutralstellung zurückkehren.
- Normale Seiten springen nach ungefähr 15 Sekunden zur Fahrt- oder Ladeseite
  zurück; MOT Status bleibt für Servicezwecke länger sichtbar.
- Beim Start bestimmt der Bewegungssensor die nächstliegende Ausrichtung
  0/90/180/270 Grad. USB unten ist 0 Grad. Liegt das Display flach oder uneindeutig,
  bleibt die zuletzt gespeicherte Ausrichtung erhalten.
- Die Kopplung wird nur auf MOT Status mit der zweistufigen Bestätigungsgeste
  zurückgesetzt.

#### 1,85C Touch

- Kurzer Touch oder Seitentaste wechselt zur nächsten Seite beziehungsweise
  öffnet die Tempolimit-Auswahl.
- In den Einstellungen muss der Änderungsmodus zuerst länger gehalten und
  entsperrt werden; danach lassen sich Sprache, Einheiten und Quelle ändern.
- Auf der MOT-Seite schaltet ein längeres Halten die Ausrichtung in
  90-Grad-Schritten weiter.
- MOT Status: ungefähr drei Sekunden für neu koppeln; bei angebotener kompatibler
  Firmware ungefähr zehn Sekunden für Display-OTA.
- Während einer akuten Tempoüberschreitung schaltet ein kurzer Touch/Tastendruck
  den Ton bis zur nächsten Warnung stumm; war er bereits stumm, öffnet sich die
  Tempo-Seite. Langes Halten behält die normale Langdruckfunktion.

#### DualEye

- Die Fahrt- oder Ladeseite bleibt auf der linken beziehungsweise oberen Anzeige
  fix. Touch oder Taste wechselt die Zusatzseite der anderen Anzeige.
- Bei aktiver Tempowarnung erscheint rechts automatisch die Tempo-Seite.
- Beide Touchflächen und die Taste können die MOT-Präsentation verlassen.
- Auf MOT Status startet langes Halten die neue Kopplung.
- Auf der MOT-Seite ändert ein ungefähr drei Sekunden langer Touch/Tastendruck die
  gespeicherte Ausrichtung 0/90/180/270 Grad. Fahrt/Laden bleibt physisch links
  oder oben; die Rollen der beiden Anzeigen werden bei Bedarf getauscht.

#### S3 Long

- Die rechte Menüleiste wird horizontal gewischt. Erst das Loslassen nach einer
  ruhigen Berührung gilt als Tippen; ein Wischen soll keine Kachel öffnen.
- Ein Tippen auf eine Kachel öffnet die zugehörige Informationsseite. Tippen auf
  den Menübereich kehrt zur Auswahl zurück.
- **MENU FIX:** Menü bleibt sichtbar.
- **AUTO:** nach kurzer Inaktivität erscheint neben der Fahrtseite automatisch die
  erweiterte Fahrtinformation; die Menüleiste kehrt beim Öffnen an den Anfang
  zurück.
- **FAHRT FIX:** Fahrtinformationen bleiben anstelle des Menüs sichtbar.
- Beim Laden schaltet die linke Hauptanzeige automatisch auf die Ladeseite. Nach
  ungefähr zwei Minuten wird die Hintergrundbeleuchtung gedimmt; der erste Touch
  weckt nur das Display.
- Auf MOT Status startet etwa drei Sekunden Halten die neue Kopplung. Ist eine
  kompatible Aktualisierung bereitgestellt, startet etwa zehn Sekunden Halten das
  Display-OTA.

### 3.6 Sprache, Einheiten und Ausrichtung

Unterstützt werden Deutsch, Englisch, Französisch und Italienisch. **Metrisch**
verwendet km und km/h; **UK** verwendet mi und mph. Leistung und Energie bleiben
in kW und kWh.

Bei Quelle **MOT SYNC** speichert der Adapter Sprache und Einheit und stellt sie
dem jeweils verbundenen Display bereit. **LOCAL** belässt die Einstellung nur auf
dem Display. Diese Synchronisation funktioniert ohne AWS. Das Benutzerprofil im
Portal ist eine zusätzliche Darstellungseinstellung; es ändert die kanonisch in
Kilometern verarbeiteten Fahrzeugdaten nicht.

### 3.7 Restreichweite

Die Restreichweite ist kein direkt vom Microlino übertragener CAN-Wert.

1. **Lokaler Fallback:** Der Adapter berechnet aus aktuellem SOC und der
   konfigurierten Reichweite bei 100 % einen linearen Wert.
2. **Persönliches Fahrprofil:** Wenn MOT Cloud ausreichend gültige Fahrt- und
   SOC-Daten besitzt, erhält der Adapter ein fahrzeugbezogenes, zeitlich begrenztes
   Reichweitenprofil. Er berechnet damit lokal die Reichweite bis zur eingestellten
   SOC-Reserve und bis 0 %.

Das Profil gehört zum Fahrzeug/Adapter und nicht zum Display oder Browser. Ein
anderes gekoppeltes Display erhält deshalb denselben aktuellen Wert. Ist das
Cloudprofil abgelaufen oder nicht vorhanden, verwendet der Adapter automatisch
den lokalen Fallback. Auf unterstützten Anzeigen kennzeichnet feines Grün den
Wert aus dem persönlichen Profil; die lokale Berechnung bleibt neutral.

### 3.8 Display-OTA über Portal und Adapter

Die Erstinstallation beziehungsweise Wiederherstellung erfolgt über USB/WebFlash.
Ein bereits kompatibel installiertes Display kann bei unterstützten Varianten
über den Adapter aktualisiert werden:

1. Im MOT Portal das zum Fahrzeug und zur erkannten Display-Identität passende,
   freigegebene Release auswählen.
2. **Schritt 1:** Firmware vollständig auf den MOT Adapter laden. Anzeige und
   Portalstatus abwarten; Adapter und Display nicht ausschalten.
3. **Schritt 2:** Auf MOT Status die angezeigte Touch-/Tastengeste ungefähr zehn
   Sekunden halten.
4. Fortschritt und anschliessenden Neustart des Displays abwarten.
5. Firmwareversion und erneute MOT-Verbindung prüfen.

Ein Verbindungsabbruch vor dem Schreiben lässt die bisherige Display-Firmware
aktiv. Nach einer Unterbrechung Schritt 1 beziehungsweise 2 erst erneut starten,
wenn Adapter und Display wieder stabil verbunden sind. Nur Releases verwenden,
die das Portal für genau diesen Displaytyp und die installierte Ausgangsversion
anbietet.

## 4. MOT Portal

### 4.1 Anmeldung und Fahrzeugauswahl

Im Portal mit dem persönlichen Konto anmelden und das freigegebene Fahrzeug
auswählen. Fahrzeugrechte, Adapterzuordnung und Benachrichtigungsziele sind
voneinander getrennt. Bei mehreren Fahrzeugen vor Änderungen immer die aktuelle
Auswahl kontrollieren.

### 4.2 Einstellungen

- **Sprache:** Deutsch, Englisch, Französisch oder Italienisch.
- **Einheiten:** metrisch oder UK.
- **Reichweitenbasis:** konfigurierte Vollreichweite von 20 bis 500 km; sie dient
  auch als lokaler Fallback.
- **SOC-Reserve:** 0 bis 50 %. Das Portal und kompatible Displays können
  Reichweite bis zu dieser Reserve und bis 0 % getrennt zeigen.
- **Benachrichtigungen:** pro Fahrzeug und Kanal bewusst aktivieren.
- **GPS-/Standortfreigaben:** getrennt je Dienst behandeln; eine Freigabe für MOT
  Cloud ist nicht automatisch eine Freigabe für lokales MQTT.

### 4.3 E-Mail und SMS bestätigen

#### E-Mail

1. Fahrzeug auswählen und Benachrichtigungseinstellungen öffnen.
2. Gewünschte E-Mail-Hinweise aktivieren und speichern.
3. Falls eine Bestätigungsmail eintrifft, den darin enthaltenen Link öffnen.
4. Seite neu laden und den aktiven Zustand kontrollieren.

#### SMS im Pilotbetrieb

1. Mobilnummer im internationalen Format, beispielsweise `+41...`, erfassen.
2. Bestätigungscode senden, empfangenen Code eingeben und bestätigen.
3. Die im Pilot erforderliche administrative Freigabe abwarten.
4. SMS für das gewählte Fahrzeug aktivieren, speichern und nach Neuladen prüfen.

E-Mail und SMS können SOC-Ziel und einen qualifizierten Ladestopp melden.
Fahrtzusammenfassungen werden per E-Mail, nicht per SMS versendet. Je nach
Freigabe sind zusätzlich tägliche Zusammenfassungen oder ein täglicher
Reifendruckhinweis möglich. Alle Meldungen sind informativ; Zustellung und
Mobilfunkempfang sind nicht garantiert.

### 4.4 Dashboard, GPS und Aktualität

Das Dashboard unterscheidet:

- **Adapter verbunden:** Cloud-Verbindung ist aktuell, aber Fahrzeugdaten fehlen
  oder sind nicht frisch;
- **Daten werden gesendet:** aktuelle CAN-basierte Fahrzeugwerte treffen ein;
- **offline/veraltet:** keine aktuelle Adapter- beziehungsweise Signalzeit.

Eine gespeicherte Position ist eine **letzte bekannte Position**. Sie bleibt nicht
automatisch aktuell, wenn der GPS-Fix verloren geht. Höhe wird nach Ablauf der
Frischegrenze ausdrücklich als letzte Höhe gekennzeichnet.

### 4.5 Statistiken, Fahrt und Reporting

Das Portal bietet je nach Datenlage:

- aktuelle beziehungsweise zuletzt abgeschlossene Fahrt mit Distanz und Dauer;
- Durchschnittsverbrauch und Rekuperationsmaximum;
- SOC-, Geschwindigkeits-, Leistungs- und Ladeverläufe für 24 Stunden, 7 Tage
  oder 30 Tage;
- Höhenmeter `+ / -` einer Fahrt bei ausreichend qualifizierten GPS-Punkten;
- Ladezusammenfassung mit Energie, SOC-Start/-Ende, Dauer und Datenabdeckung;
- **Seit letzter Ladung** mit beobachteter Distanz, SOC-Entwicklung,
  Durchschnittsverbrauch und – nach mindestens 5 km sowie 5 SOC-Punkten –
  Projektion bis Reserve und 0 %;
- persönlichen Langzeit-Reichweitenwert, sobald genügend gültige Fahrten
  vorliegen.

**TRIP** orientiert sich an der im Fahrzeug beziehungsweise Adapter gesetzten
Fahrtgrenze. Ein Reset beginnt eine neue Beobachtung ab dem bestätigten
Resetzeitpunkt. Pausen und Unterbrechungen können je nach Fahrtabschlusslogik in
der verstrichenen Zeit enthalten sein; die Fahrtdauer ist deshalb nicht zwingend
identisch mit reiner Bewegungszeit. Für ein verbindliches Fahrtenbuch ist die
Pilotfunktion nicht vorgesehen.

### 4.6 Fahrzeug- und versionsabhängige Werte

| Wert | Pioneer/V1 | V2 | Hinweis |
|---|---|---|---|
| Display-SOC, Geschwindigkeit, Kilometerstand | Ja, über Display-CAN | Ja, über Display-CAN sofern vorhanden | Display-SOC ist die bevorzugte Portalquelle |
| Packspannung/-strom | Ja | Ja | Stromrichtung bei V2 weiterhin nur mit bestätigter Decodersemantik verwenden |
| SOH | Nein | Ja | V2-spezifisch; bei V1 bleibt `--` |
| Zell-Minimum/-Maximum/-Differenz | V1 nur provisorisches Kandidatenpaar | V2 implementiert | Nur qualifizierte Zusammenfassungen anzeigen |
| Einzelne Zellspannungen | Nein | Nein | Portalbereich **Zellen** ist noch nicht als Benutzerfunktion aktiv |
| Blinker/Warnblinker | Nur lokal zum Display | Nur lokal zum Display | Keine AWS-/MQTT-Weiterleitung |
| Fahrstufe/Licht/Sport-Eco | Lokal begrenzt bestätigt | Fahrzeugabhängig | Nicht als allgemeine Cloud-Telemetrie behandeln |
| Elektronische Verriegelung | Display-CAN | Display-CAN | Während/nach Laden möglicherweise veraltet; kein Beweis physischer Verriegelung |
| Tür offen | Begrenzte Display-CAN-Evidenz | Fahrzeugabhängig | Besonders bei V1/Laden nicht als universell bestätigt ansehen |

Bei nicht unterstützten oder noch nicht bestätigten Feldern zeigt das Portal
`--`, **nicht verfügbar** oder eine entsprechend vorsichtige Beschriftung. Es
sollen keine Werte aus anderen Fahrzeugversionen übertragen oder aus einem
einzelnen Rohbit als bestätigt dargestellt werden.

## 5. Häufige Probleme

| Beobachtung | Prüfen |
|---|---|
| Display bleibt bei **SUCHE MOT** | Adapter eingeschaltet, Abstand klein, Display noch an anderen Adapter gebunden; gegebenenfalls bewusst neu koppeln |
| Display zeigt kurz `--` | Wert noch nicht frisch, CAN/Display-BLE kurz unterbrochen oder Fahrzeug schläft |
| MOT Status zeigt Cloud, aber keine Fahrwerte | Adapter ist online, Fahrzeugbus aber nicht aktiv oder falsches CAN-Profil |
| Portal zeigt alte WLAN-IP | Portalwert kann verzögert sein; aktuelle IP im lokalen UI oder MOT Status verwenden |
| GPS erkannt, aber keine Position/Höhe | Im Freien warten; Satelliten, HDOP, Aktualität und Höhenfilter-Diagnose prüfen |
| TPMS bleibt `--` | Sensor zugeordnet, aufwecken, richtige Radposition und Alter des letzten Empfangs prüfen |
| OTA wird nicht angeboten | Displaytyp, erkannte Displayversion, freigegebene Ausgangsversion und Fahrzeugfreigabe prüfen |
| OTA bricht bei 0 % ab | Stabile BLE-Verbindung, vollständigen Schritt 1, Stromversorgung und Adapter-/Display-Neustart prüfen |
| Admin-Passwort vergessen | Über USB-Konsole bei 115200 Baud den vorgesehenen Admin-Recovery-Ablauf verwenden |

## 6. Weiterführende Dokumentation

- [MOT Display: Produkt und Kompatibilität](../hardware/mot-display.md)
- [Lokale 12-V- und Reifendrucksensoren](../hardware/local-vehicle-sensors.md)
- [Lokales Adapter-UI](../webui/overview.md)
- [Benutzer-, Fahrzeug- und Adapter-Onboarding](onboarding.md)
- [Dashboard und Portal](../dashboard/overview.md)
- [CAN-Signalmatrix und Evidenzstatus](../firmware/can-signal-matrix.md)

