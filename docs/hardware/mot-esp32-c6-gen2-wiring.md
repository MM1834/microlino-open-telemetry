# MOT ESP32-C6 Gen.2 – Pilot-Aufbau

> **Status:** Aufbauunterlage für hardwareaffine Pilotnutzer; keine
> Serienfreigabe oder fahrzeugseitige Zulassung
>
> **Zielhardware:** nanoESP32-C6-N16 mit zwei 3,3-V-CAN-Transceivern und
> optionalem DA37+DA10-GNSS-Modul

Diese Anleitung ist so ausgelegt, dass ein Pilot den Adapter auch ohne Betreuung
vor Ort aufbauen und elektrisch vorprüfen kann. Sie setzt sicheres Löten,
Multimeterkenntnisse und einen sorgfältigen Umgang mit der Fahrzeugelektrik
voraus. Bei Unsicherheit den Adapter nicht mit dem Fahrzeug verbinden.

> **Wichtig:** Der Plan endet bewusst an `CAN1 bus`, `CAN2 bus` und
> `Fahrzeug-Signalmasse`. Die fahrzeugseitige Stecker-/OBD-Pinbelegung muss für
> Fahrzeugmodell und Adapterkabel separat freigegeben werden. Niemals eine
> vermutete OBD-Belegung anhand dieses Plans anschließen.

![MOT ESP32-C6 Gen.2 wiring](../assets/images/diagrams/mot-esp32-c6-gen2-wiring.svg)

[Druckfähiges Dual-TWAI-Verdrahtungsdiagramm (PDF)](../assets/pdfs/hardware/nanoesp32-c6-n16-dual-twai-verkabelung.pdf)

## Benötigte Teile

| Anzahl | Bauteil | Mindestanforderung |
|---:|---|---|
| 1 | nanoESP32-C6-N16 | 16 MB Flash, USB-C |
| 2 | CAN-Transceivermodul | 3,3 V, z. B. SN65HVD230; 120 Ω entfernbar/abschaltbar |
| 1 | GPS/GNSS-Modul, optional | Bevorzugt DA37+DA10, 3,3 V, UART/NMEA 9600 Baud, separate Antenne |
| 3 | Keramikkondensator | 100 nF, mindestens 10 V |
| 1 | Stützkondensator CAN | 10 µF, mindestens 6,3 V |
| 1 | Stützkondensator GPS | 47 µF, mindestens 6,3 V |
| 1 | Zentraler Pufferkondensator | ungefähr 220 µF, mindestens 6,3 V |
| 1 | 12-V-Step-down, optional | Automotive-tauglich, 5 V stabilisiert, mindestens 1 A |
| 1 | Eingangssicherung, optional | 0,5–1 A, nahe an der 12-V-Abzweigung |
| 1 | Eingangsschutz, optional | Verpolschutz und geeigneter Fahrzeug-Transientenschutz |
| — | Leitungen/Steckverbinder | CAN paarweise verdrillt, zugentlastet, berührungssicher |

Elektrolytkondensatoren sind gepolt: Plus an 3V3, Minus an GND. Die
Spannungsfestigkeit allein macht einen Step-down noch nicht automotive-tauglich.

## Pin-zu-Pin-Verdrahtung

| Funktion | Anschluss N16 | Anschluss Modul |
|---|---:|---|
| CAN1 empfangen | GPIO0 | CAN1 RXD |
| CAN1 senden, optional | GPIO1 | Über offenen TX-Enable-Jumper an CAN1 TXD |
| CAN2 empfangen | GPIO2 | CAN2 RXD |
| CAN2 senden, optional | GPIO3 | Über offenen TX-Enable-Jumper an CAN2 TXD |
| GPS empfangen | GPIO20 | GPS TX |
| GPS senden | GPIO21 | GPS RX |
| GPS-Zeitimpuls | nicht anschließen | GPS PPS offen lassen |
| Versorgung | 3V3 | VCC beider CAN-Module und GPS VCC |
| Fahrzeugversorgung, optional | 5V | Ausgang des geschützten 12-V→5-V-Wandlers |
| Bezugsmasse | GND | GND beider CAN-Module, GPS und Fahrzeug-Signalmasse |

RX und TX werden nur beim GPS gekreuzt: N16-RX erhält GPS-TX und N16-TX geht an
GPS-RX. CAN-RXD wird direkt mit dem jeweiligen N16-RX verbunden. CAN-TXD bleibt
im normalen Pilotbetrieb vom N16 getrennt, wird am Transceiver definiert auf 3,3 V
gehalten und darf nur über einen bewusst geschlossenen TX-Enable-Jumper mit dem
jeweiligen N16-TX verbunden werden. Details und Bauteilwerte stehen in
[CAN receive-only hardware design](can-receive-only-design.md).

Nur 3,3-V-CAN-Transceiver wie SN65HVD230 oder nachweislich gleichwertige Module
verwenden. Übliche 5-V-TJA1050-/MCP2551-Breakouts sind kein direkter Ersatz.

Die Standardkonfiguration ist CAN1 = Standard-CAN V1 Pioneer und CAN2 =
Display-CAN. Die Firmware kann grundsätzlich jeden registrierten Decoder einem
der beiden Controller zuweisen.

### As-built-Abweichung der aktuellen Nano-C6-Pilotadapter

**Festgehalten am 2026-10-14:** Bei den aktuell aufgebauten MOT-Adaptern auf
Basis des nanoESP32-C6-N16 ist die gemeinsame GND-Schiene der nicht isolierten
SN65HVD230-Transceiver nicht über den vorgesehenen Fahrzeug-/OBD-Pin mit der
Fahrzeug-Signalmasse verbunden. Diese Abweichung wurde beim Aufbau bewusst
gewählt, um mögliche Kriech- beziehungsweise Ausgleichsströme über eine zweite
Masseverbindung zu vermeiden. Sie ersetzt die Sollverdrahtung in der Tabelle
oben nicht.

Der direkt am OBD-Anschluss montierte und über einen Fahrzeug-USB-Anschluss
versorgte Pilotaufbau funktioniert damit im bisherigen Betrieb. Daraus folgt
jedoch keine allgemeine Freigabe: CAN-H/CAN-L übertragen zwar ein
differenzielles Signal, der nicht isolierte Transceiver muss mit seiner
Common-Mode-Spannung dennoch innerhalb des zulässigen Bereichs bleiben. Bei
OBD-Verlängerungen, zusätzlichen Adaptern, längeren Stichleitungen oder einer
anders bezogenen USB-Versorgung können fehlender Massebezug und eingekoppelte
Störungen den Empfang am MOT beeinflussen und potentiell auch den Fahrzeugbus
belasten.

Vor einer Serien- oder Nutzerfreigabe ist deshalb eine Hardwareprüfung offen:

- verwendetes SN65HVD230-Modul und dessen tatsächliche Terminierung erfassen;
- Massepotential zwischen USB-GND, Adapter-GND und Fahrzeug-Signalmasse in den
  vorgesehenen Versorgungsvarianten messen;
- CAN-Common-Mode und Empfang mit direktem Anschluss sowie der vorgesehenen
  Verlängerung prüfen;
- anschließend ausdrücklich zwischen gemeinsamem Fahrzeug-GND und einem
  galvanisch isolierten CAN-Aufbau entscheiden.

Eine Schaltplan-Sichtung vom 2026-10-14 zeigt drei unterschiedlich geführte
Massebezüge am untersuchten Fahrzeuganschluss. `Pin 5` ist als GND zur VCU.01
geführt; da die VCU.01 mit den drei CAN-Bussen verbunden ist, ist dieser Pin der
plausibelste Kandidat für die CAN-Signalmasse. `Pin 4` erscheint als allgemeiner
GND mit einer dazwischenliegenden Sicherungs-/Steckverbindung zur Fahrzeugmasse.
`Pin 12` ist als Logic GND bei einer RX/TX-Verbindung zu PWT.01 eingezeichnet und
ist derzeit nicht als CAN-Bezug zu behandeln. Diese Zuordnung ist
Schaltplan-Evidenz, noch keine Anschlussfreigabe. Pin 4 und Pin 5 dürfen durch
den MOT-Aufbau insbesondere nicht ungeprüft gebrückt werden.

Vor einer Verbindung von Pin 5 sind am konkreten Fahrzeug bei ausgeschaltetem
und eingeschaltetem System dessen Bezug zu VCU/CAN, die Potentialdifferenz zu
USB-GND sowie die resultierende CAN-Common-Mode-Spannung zu prüfen. Widerstands-
oder Durchgangsmessungen erfolgen nur am spannungsfreien Fahrzeuganschluss.

DA37+DA10 ist das bevorzugte C6-Pilot-GPS. Die getrennte Antenne kann außerhalb
des Gehäuses mit geeigneter Himmelsicht platziert werden, während Empfänger und
Backup-Batterie geschützt im Gehäuse bleiben. PPS wird von MOT nicht benötigt.

### Sicherheitsauflage für DA37+DA10-Antennenanschluss

Bei der eingesetzten DA37+DA10-Breakout-Ausführung wurde ein reproduzierbares
mechanisches Kurzschlussrisiko festgestellt: Der kabelseitige Metallschirm des
u.FL-Steckers ist im Übergang zum Koaxialkabel nicht vollständig isoliert. Wird
das Kabel im engen Gehäuse zur Zugentlastung gedreht, kann dieser Schirm die
Metallkante der unmittelbar benachbarten Backup-Batterie berühren. Das führte
bei Pilotaufbauten zu starker Erwärmung des GNSS-Moduls. Dies ist ein
Hardware-/Montagefehler und kann nicht durch Firmware erkannt oder behoben
werden.

Für alle Adapter mit dieser Modulausführung gilt deshalb verbindlich:

- Batterieoberseite **und die zum u.FL-Anschluss gerichtete Metallkante** mit
  mindestens zwei sauber anliegenden Lagen elektrisch isolierendem
  Polyimid-/Kaptonband abdecken;
- den freiliegenden metallischen Kabelabgang des u.FL-Steckers zusätzlich mit
  dünnem Schrumpfschlauch isolieren, ohne den Steckmechanismus zu behindern;
- das Koaxialkabel spannungsfrei und mit Zugentlastung fixieren, sodass sich der
  Stecker weder zur Batterie drehen noch von der Buchse abheben kann;
- bei ausgeschaltetem Adapter durch Sichtprüfung und vorsichtige Bewegung des
  Kabels sicherstellen, dass in keiner zulässigen Lage Metallkontakt möglich ist;
- den fertigen, geschlossenen Aufbau mindestens 30 Minuten betreiben und auf
  ungewöhnliche Erwärmung kontrollieren.

Ein bereits stark erhitztes GNSS-Modul oder eine thermisch belastete
Backup-Batterie wird nicht in einem Pilotgerät weiterverwendet. Kaptonband allein
auf der Batterieoberseite genügt nicht, weil der kritische Kontakt an der
seitlichen Metallkante entstehen kann. Schrumpfschlauch allein ersetzt keine
Zugentlastung.

Diese Sicherheitsauflage muss in jede zukünftige MOT-Verkabelungsanleitung und
jedes Wiring-Diagramm übernommen werden, solange das verwendete GNSS-Modul eine
ungeschützte Backup-Batterie neben dem u.FL-Anschluss besitzt. Eine spätere
Hardware-Revision soll stattdessen konstruktiven Abstand, eine definierte
Kabelabgangsrichtung und Berührungsschutz vorsehen oder ein anderes GNSS-Modul
verwenden.

### GNSS-Antenne ausrichten

Keramische GNSS-Patchantennen sind gerichtet. Im normalen Fahrzeugeinbau liegt
die Antennenfläche parallel zum Horizont. Die freie Patch-/Keramikfläche zeigt
nach oben zum Himmel; die Grundflächen-, PCB-, Kabel- oder vorgesehene
Klebeseite zeigt nach unten zum Befestigungspunkt. Eine graue Klebefläche auf der
Unterseite ist daher kein Hinweis, dass diese Fläche zum Himmel zeigen soll,
sondern üblicherweise gerade zur Montage auf Kunststoff oder einer geeigneten
Grundfläche vorgesehen.

Nicht allein nach Farbe oder einem nachträglich aufgebrachten Klebepad montieren:
Bei jeder neuen Antennencharge Herstellerzeichnung und Aufbau prüfen. Ist die
aktive Seite nicht eindeutig identifizierbar, vor dem Verkleben im Freien beide
Orientierungen unter gleichen Bedingungen vergleichen und Zeit bis zum Fix,
Satellitenzahl und Empfangsqualität protokollieren. Die endgültige Pilotmontage
muss die Patchfläche frei von Metall, Leiterplatten, Akkus und Kabelbündeln zum
Himmel orientieren. Dünner, nicht metallisierter Kunststoff oberhalb der Antenne
ist zulässig; Aluminium, metallisierte Folien und leitfähige Beschichtungen sind
zu vermeiden.

## CAN-Abschluss – vor dem Einbau zwingend prüfen

Der MOT-Adapter wird als kurzer Stich an Fahrzeugbusse angeschlossen, die an den
beiden physischen Enden bereits terminiert sind. Fest montierte
120-Ω-Widerstände günstiger CAN-Breakouts müssen daher normalerweise auf
**beiden** Transceivermodulen entfernt oder deaktiviert werden.

Bei ausgeschaltetem Fahrzeug und vor Anschluss des MOT misst ein korrekt an zwei
Enden terminierter Bus zwischen CAN-H und CAN-L üblicherweise ungefähr 60 Ω. Ein
dritter 120-Ω-Widerstand würde den Wert auf ungefähr 40 Ω reduzieren. Diese
Messung ist ein Plausibilitätscheck, keine universelle Fahrzeugfreigabe. Niemals
bei versorgtem Bus Widerstände ein- oder auslöten.

CAN-H und CAN-L jedes Busses als Paar verdrillen und den Stich möglichst kurz
halten. CAN1 und CAN2 dürfen außer der gemeinsamen Bezugsmasse nicht miteinander
verbunden werden. CAN-H und CAN-L nicht zwischen den beiden Bussen vertauschen.

## Stützkondensatoren und Versorgung

- Je 100 nF direkt zwischen VCC und GND jedes CAN-Transceivers platzieren.
- Einen gemeinsamen 10-µF-Kondensator nahe bei den zwei CAN-Modulen ergänzen.
- Am GPS-Stecker 100 nF parallel zu 47 µF vorsehen.
- Am zentralen 3,3-V-Verteiler ungefähr 220 µF plus 100 nF vorsehen; dabei die
  Stabilitäts- und Kapazitätsgrenzen des gewählten Reglers einhalten.
- 3V3 und GND sternförmig verteilen. Den GPS-Strom nicht durch ein CAN-Modul
  führen.

## Betriebsart der Stromversorgung auswählen

Für Aufbau und Pilotbetrieb kann USB-C den N16 über dessen Onboard-Regler speisen.
Für einen Festeinbau ist ein abgesicherter, verpolungs- und transientengeschützter
Automotive-Wandler von 12 V auf 5 V mit mindestens 1 A vorgesehen. Dessen Ausgang
wird über einen Schalter an den `5V`-Eingang des N16 geführt. Der interne Regler
des N16 erzeugt daraus die gemeinsame 3,3-V-Versorgung für ESP32, beide
CAN-Module und GPS. Nicht direkt vom Fahrzeug-Step-down in `3V3` einspeisen.
Ein unbeaufsichtigter Betrieb an Dauerplus mit Schlaf-/Wecklogik und
12-V-Batterieüberwachung ist eine noch zu qualifizierende Option; Anforderungen
und Abnahmekriterien stehen in
[Vehicle board-network power and 12-V battery monitoring](vehicle-board-power.md).

**Externes 5V und USB-VBUS bis zur abgeschlossenen Rückstromprüfung niemals direkt
parallel speisen.** Auch nominell gleiche 5-V-Quellen können gegeneinander oder
zum USB-Host zurückspeisen. Genau eine Quelle verwenden:

- **USB-Betrieb:** Externen 5-V-Wandler ausschalten oder physisch trennen.
- **12-V-Betrieb:** USB abziehen.
- **12-V-Betrieb mit USB-Daten:** Erst nach separater Freigabe; dafür einen
  geprüften VBUS-Blocker/Datenadapter oder eine konstruierte
  Power-Mux-/Ideal-Dioden-Schaltung verwenden.

Die 12-V-Eingangsstufe muss den tatsächlichen Spannungsbereich und die Transienten
des Fahrzeugnetzes vertragen. Ein generischer Indoor-Buck ist nicht automatisch
automotive-tauglich.

## Prüfung vor dem ersten Fahrzeuganschluss

Alle Prüfungen zunächst ohne Verbindung zu CAN1, CAN2 oder Fahrzeug-12-V:

1. Sichtprüfung auf Lötbrücken, lose Litzen, falsche Polarität und fehlende
   Zugentlastung durchführen. Beim DA37+DA10 zusätzlich die Isolation zwischen
   u.FL-Kabelabgang und Oberseite/Seitenkante der Backup-Batterie in allen
   möglichen Kabellagen prüfen.
2. Im spannungslosen Adapter zwischen 3V3 und GND auf Kurzschluss prüfen. Ein
   kurzer Ladeeffekt der Kondensatoren ist möglich; ein dauerhaft annähernd
   null Ohm messender Pfad ist nicht zulässig.
3. Den Adapter nur über USB einschalten. Prüfen, dass N16, beide CAN-Module und
   optional GPS versorgt werden und nichts ungewöhnlich warm wird. Einen
   DA37+DA10-Aufbau nach geschlossenem Gehäuse mindestens 30 Minuten beobachten;
   bei Erwärmung sofort spannungslos machen.
4. 3V3 gegen GND messen. Erwartet werden ungefähr 3,3 V; bei deutlich
   abweichendem Wert sofort trennen.
5. Fahrzeug vollständig ausschalten. Jeden vorgesehenen CAN-Bus getrennt
   zwischen CAN-H und CAN-L messen und den ungefähr 60-Ω-Plausibilitätswert
   dokumentieren.
6. Zuerst GND und genau einen CAN-Bus verbinden. Fahrzeug/Bus aktivieren und in
   der lokalen MOT-Diagnose den Empfang kontrollieren. Danach ausschalten und
   erst den zweiten Bus ergänzen.
7. GPS-Antenne mit freier Patchfläche zum Himmel ausrichten und im Freien testen.
   `detected` bestätigt nur die UART-Erkennung; gültige Koordinaten setzen einen
   Satelliten-Fix voraus. Zeit bis zum ersten Fix und Satellitenzahl dokumentieren.
8. Erst nach bestandenem USB-Test die optionale 12-V→5-V-Versorgung separat am
   `5V`-Eingang testen. Vor erneutem Anschluss von USB muss der externe 5-V-Pfad
   getrennt sein.

## Rückmeldung bei einem entfernten Pilotaufbau

Vor der ersten Fahrt sollten mindestens folgende Nachweise festgehalten werden:

- Foto der Ober- und Unterseite des fertigen Aufbaus;
- Foto oder Bestätigung der entfernten/deaktivierten 120-Ω-Widerstände;
- gemessene 3V3-Spannung;
- Widerstand CAN-H gegen CAN-L für CAN1 und CAN2 bei ausgeschaltetem Fahrzeug;
- lokale Diagnose mit CAN1-/CAN2-Zähler sowie GPS-Status;
- verwendete Versorgungsart und genaue Bezeichnung des Step-down-Moduls.

Bei Rauch, Geruch, ungewöhnlicher Erwärmung, Neustartschleifen, CAN-Fehlern oder
einem Widerstandswert deutlich außerhalb der Erwartung: sofort spannungslos
machen, nicht weiterfahren und Fotos sowie Messwerte zur Prüfung weitergeben.
