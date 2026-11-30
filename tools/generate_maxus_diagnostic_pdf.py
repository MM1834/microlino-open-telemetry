#!/usr/bin/env python3
from pathlib import Path

from reportlab.lib import colors
from reportlab.lib.enums import TA_CENTER
from reportlab.lib.pagesizes import A4
from reportlab.lib.styles import ParagraphStyle, getSampleStyleSheet
from reportlab.lib.units import mm
from reportlab.pdfbase import pdfmetrics
from reportlab.pdfbase.ttfonts import TTFont
from reportlab.platypus import (
    BaseDocTemplate, Frame, PageTemplate, Paragraph, Spacer, Table, TableStyle,
    PageBreak, KeepTogether, ListFlowable, ListItem,
)

ROOT = Path(__file__).resolve().parents[1]
OUT = ROOT / "output/pdf/maxus-edeliver7-diagnose-und-testplan.pdf"

FONT_REGULAR = "/System/Library/Fonts/Supplemental/Arial.ttf"
FONT_BOLD = "/System/Library/Fonts/Supplemental/Arial Bold.ttf"
pdfmetrics.registerFont(TTFont("MOT", FONT_REGULAR))
pdfmetrics.registerFont(TTFont("MOT-Bold", FONT_BOLD))

NAVY = colors.HexColor("#12324A")
BLUE = colors.HexColor("#1677A3")
TEAL = colors.HexColor("#0D8B7A")
PALE = colors.HexColor("#EAF4F7")
LIGHT = colors.HexColor("#F4F6F8")
INK = colors.HexColor("#1D2830")
MUTED = colors.HexColor("#5C6B75")
AMBER = colors.HexColor("#FFF2CC")
RED = colors.HexColor("#FCE8E6")

styles = getSampleStyleSheet()
styles.add(ParagraphStyle(name="TitleM", fontName="MOT-Bold", fontSize=25, leading=30,
                          textColor=NAVY, spaceAfter=8))
styles.add(ParagraphStyle(name="SubtitleM", fontName="MOT", fontSize=12, leading=17,
                          textColor=MUTED, spaceAfter=10))
styles.add(ParagraphStyle(name="H1M", fontName="MOT-Bold", fontSize=17, leading=21,
                          textColor=NAVY, spaceBefore=8, spaceAfter=8))
styles.add(ParagraphStyle(name="H2M", fontName="MOT-Bold", fontSize=12, leading=15,
                          textColor=BLUE, spaceBefore=7, spaceAfter=5))
styles.add(ParagraphStyle(name="BodyM", fontName="MOT", fontSize=9.3, leading=13.2,
                          textColor=INK, spaceAfter=6))
styles.add(ParagraphStyle(name="SmallM", fontName="MOT", fontSize=7.7, leading=10.4,
                          textColor=INK))
styles.add(ParagraphStyle(name="CodeM", fontName="Courier", fontSize=7.7, leading=10.2,
                          textColor=INK, backColor=LIGHT, borderPadding=6, spaceAfter=6))
styles.add(ParagraphStyle(name="CalloutM", fontName="MOT-Bold", fontSize=9.2, leading=13,
                          textColor=NAVY, backColor=PALE, borderPadding=8, spaceAfter=8))
styles.add(ParagraphStyle(name="WarnM", fontName="MOT-Bold", fontSize=9.2, leading=13,
                          textColor=colors.HexColor("#6A4100"), backColor=AMBER,
                          borderPadding=8, spaceAfter=8))
styles.add(ParagraphStyle(name="CenterM", fontName="MOT", fontSize=8, leading=11,
                          textColor=MUTED, alignment=TA_CENTER))


def footer(canvas, doc):
    canvas.saveState()
    canvas.setStrokeColor(colors.HexColor("#CCD6DC"))
    canvas.line(18 * mm, 15 * mm, 192 * mm, 15 * mm)
    canvas.setFont("MOT", 7.5)
    canvas.setFillColor(MUTED)
    canvas.drawString(18 * mm, 10 * mm, "MOT - Maxus eDeliver 7 Diagnose")
    canvas.drawRightString(192 * mm, 10 * mm, f"12. Oktober 2026  |  Seite {doc.page}")
    canvas.restoreState()


class Doc(BaseDocTemplate):
    def __init__(self, path):
        super().__init__(str(path), pagesize=A4, rightMargin=18*mm, leftMargin=18*mm,
                         topMargin=17*mm, bottomMargin=20*mm,
                         title="Maxus eDeliver 7 - Diagnose, Adapter und Testplan",
                         author="Microlino Open Telemetry")
        frame = Frame(self.leftMargin, self.bottomMargin, self.width, self.height, id="main")
        self.addPageTemplates(PageTemplate(id="all", frames=[frame], onPage=footer))


def P(text, style="BodyM"):
    return Paragraph(text, styles[style])


def bullets(items):
    return ListFlowable([ListItem(P(item), leftIndent=5) for item in items],
                        bulletType="bullet", leftIndent=16, bulletFontName="MOT",
                        bulletFontSize=8, spaceAfter=6)


def table(rows, widths, header=True, font=7.8):
    data = [[P(str(cell), "SmallM") for cell in row] for row in rows]
    t = Table(data, colWidths=widths, repeatRows=1 if header else 0, hAlign="LEFT")
    cmds = [
        ("FONTNAME", (0, 0), (-1, -1), "MOT"),
        ("FONTSIZE", (0, 0), (-1, -1), font),
        ("VALIGN", (0, 0), (-1, -1), "TOP"),
        ("GRID", (0, 0), (-1, -1), 0.35, colors.HexColor("#BCC9D0")),
        ("LEFTPADDING", (0, 0), (-1, -1), 5),
        ("RIGHTPADDING", (0, 0), (-1, -1), 5),
        ("TOPPADDING", (0, 0), (-1, -1), 5),
        ("BOTTOMPADDING", (0, 0), (-1, -1), 5),
    ]
    if header:
        cmds += [("BACKGROUND", (0, 0), (-1, 0), NAVY),
                 ("TEXTCOLOR", (0, 0), (-1, 0), colors.white),
                 ("FONTNAME", (0, 0), (-1, 0), "MOT-Bold")]
    for i in range(1 if header else 0, len(rows)):
        if i % 2 == 0:
            cmds.append(("BACKGROUND", (0, i), (-1, i), LIGHT))
    t.setStyle(TableStyle(cmds))
    return t


story = []
story += [Spacer(1, 13*mm), P("MAXUS eDELIVER 7", "TitleM"),
          P("Diagnosekonzept, passiver Scan, Read-only-UDS und auswärtiger Testplan", "SubtitleM"),
          Spacer(1, 4*mm),
          P("Zweck", "H2M"),
          P("Dieses Dokument hält die erste technische Einschätzung, die Trennung vom produktiven Microlino-Pfad, den vorbereiteten Ein-CAN-Testadapter und einen reproduzierbaren Feldtest fest. Es ist eine Arbeitsunterlage für passive CAN-Discovery; es ist keine Fahrzeugfreigabe."),
          P("Aktueller Lieferstand", "H2M"),
          table([
              ["Artefakt", "Stand"],
              ["Firmware", "MOT MAXUS DIAGNOSTIC 0.2"],
              ["Zielboard", "nanoESP32-C6-N16"],
              ["CAN", "CAN1, 500 kbit/s, accept-all, listen-only"],
              ["Isolation", "Kein WLAN, AWS, MQTT, ABRP oder Microlino-Decoder; UDS-TX nur nach CLI-Freigabe"],
              ["Build", "Erfolgreich; passiver Start und dormant eingebauter Read-only-UDS-Modus"],
              ["SHA-256 Anwendung", "4a9845e76fcfa428bda51f33d42e7deef438e06134709b771c15749c028a9a61"],
              ["SHA-256 Factory", "683093fb8d5d188e26136289133bf83a16041a330447a25960f9e9e806828e9f"],
          ], [42*mm, 127*mm]),
          Spacer(1, 4*mm),
          P("Sicherheitsgrenze: Der Build startet immer listen-only. CAN-Senden wird erst nach der exakten zweistufigen CLI-Freigabe aktiviert und ist auf UDS-Service 0x22, zwei feste ECU-Paare und eine feste DID-Whitelist begrenzt.", "CalloutM"),
          Spacer(1, 15*mm),
          P("Microlino Open Telemetry (MOT)  |  Engineering note  |  12.10.2026", "CenterM"),
          PageBreak()]

story += [P("1. Erste Analyse und Einschätzung", "H1M"),
          P("Für den eDeliver 7 existiert im öffentlich zugänglichen OVMS-Bestand noch kein eigenes Fahrzeugmodul. Die vorhandenen Maxus-Module für eDeliver 3, Euniq 5/6 und T90 EV sind dennoch starke Ausgangspunkte, weil sie wiederkehrende SAIC/Maxus-Diagnoseadressen und ähnliche Fahrzeugdaten zeigen."),
          P("Was die Vergleichsmodelle zeigen", "H2M"),
          table([
              ["Quelle", "Passiv sichtbare Beispiele", "Aktive Diagnose"],
              ["eDeliver 3 / Euniq 5", "0x540 Kilometerstand; weitere Broadcasts", "VCU 0x7E3/0x7EB, BMS 0x748/0x7C8; proprietäre DIDs"],
              ["Euniq 6", "0x540 Odometer, 0x6F0 Speed, 0x6F1 Zustand, 0x6F2 SOC/Leistungskandidat", "BMS-Abfragen für Strom, Spannung und SOC"],
              ["T90 EV", "0x281 Lock, 0x375 Türen/Licht, 0x510 HVAC, 0x540 Odometer", "SOC D117/E002, SOH E003, Strom B105, Spannung B11E, Temperaturen B110"],
          ], [31*mm, 70*mm, 68*mm]),
          P("Erwartung für den eDeliver 7", "H2M"),
          table([
              ["Messwert", "Nur passiv auf OBD 6/14", "Spätere aktive UDS-Abfrage"],
              ["SOC", "Möglich, aber nicht gesichert", "Gute Chance"],
              ["SOH", "Eher unwahrscheinlich", "Gute Chance"],
              ["Spannung / Strom", "Ungewiss", "Gute Chance"],
              ["Momentanleistung", "Möglicher Broadcastwert", "Aus Spannung x Strom ableitbar"],
              ["Verbrauch", "Nur bei Leistung plus Distanz", "Durch Integration ableitbar"],
              ["Kilometerstand / Body", "Relativ gute Chance", "Zusätzlich diagnostisch möglich"],
          ], [42*mm, 63*mm, 64*mm]),
          P("Die Standard-OBD-Pins 6/14 sind der begründete erste Anschluss. Für 1/9 oder 12/13 liegt derzeit keine belastbare eDeliver-7-Belegung vor. Alternative Paare werden nicht geraten und mit diesem Ein-CAN-Aufbau vor Ort nicht umgeklemmt.", "WarnM"),
          PageBreak()]

story += [P("2. Architektur und Trennung vom MOT-Pfad", "H1M"),
          P("Der Diagnose-Build ist als eigenständiges PlatformIO-Ziel implementiert. Er kompiliert nur <font name='Courier'>maxus_passive_main.cpp</font>. Die normale C6-Anwendung und ihre Cloud-, Journey-, Display- und Decoderkomponenten werden nicht eingebunden. Der UDS-Lesemodus ist dormant enthalten, wird nie automatisch aktiviert und ist nach jedem Neustart wieder aus."),
          table([
              ["Ebene", "Maxus-Diagnose", "Produktiver MOT-Pfad"],
              ["Firmware-Ziel", "nanoesp32c6-n16-maxus-diagnostic", "nanoesp32c6-n16 und freigegebene Varianten"],
              ["CAN-Verhalten", "CAN1 startet listen-only; UDS read-only manuell", "Dual-CAN plus Microlino-Decoder"],
              ["Telemetrie", "Nur USB-Serial", "Lokale und kontrollierte Cloud-Verarbeitung"],
              ["Persistenz", "Keine Fahrzeugdaten im Flash", "Konfiguration und freigegebene Journale"],
              ["Netzwerk", "Nicht initialisiert", "Optional WiFi/AWS/MQTT/ABRP"],
              ["Decoderzustand", "Eigene ID-Statistik", "Kanonische MOT-Werte"],
          ], [38*mm, 65*mm, 66*mm]),
          P("Aktueller Funktionsumfang", "H2M"),
          bullets([
              "Erfassung von 11-Bit- und 29-Bit-Identifiern auf CAN1 bei 500 kbit/s.",
              "Bis zu 192 unterschiedliche Identifier pro Boot/Capture.",
              "Frameanzahl, DLC, erste/letzte Nutzdaten, Byte-Minimum/-Maximum und Änderungsmaske.",
              "Manuelle Zeitmarken für Zündung, Fahrt, Laden und andere Zustandswechsel.",
              "Optionaler vollständiger Rohdatenstrom über USB-Serial.",
              "Automatische Statuszeile alle fünf Sekunden.",
          ]),
          P("Bewusste Grenzen des ersten Builds", "H2M"),
          bullets([
              "Kein automatisches Polling; UDS-Abfragen erfolgen einzeln und manuell.",
              "Keine Speicherung nach Neustart oder Stromverlust.",
              "Keine automatische Signalinterpretation.",
              "Nur ein physisch verkabeltes CAN-Modul.",
              "Keine Weboberfläche oder Funkübertragung; für die Aufnahme muss USB-Serial mitlaufen.",
          ]),
          P("Diese Grenzen passen zum auswärtigen Ersttest: Der passive Teil wird zuerst vollständig abgeschlossen. Danach kann derselbe Build ohne Flashen für einzelne freigegebene Leseabfragen aktiviert und mit 'uds passive' sofort wieder zurückgeschaltet werden.", "CalloutM"),
          PageBreak()]

story += [P("3. Adaptervorbereitung vor der Abreise", "H1M"),
          P("Die folgenden Punkte müssen vor Übergabe vollständig geprüft werden. Vor Ort sollen keine Löt-, Pin- oder Firmwareänderungen erforderlich sein."),
          P("Verdrahtung", "H2M"),
          table([
              ["Funktion", "Adapter", "Fahrzeug / Hinweis"],
              ["CAN RX", "GPIO0 zum RXD des Transceivers", "CAN1"],
              ["CAN TX", "GPIO1 über dokumentierte Freigabe mit TXD", "Für späteren UDS-Test erforderlich; Schalter empfohlen"],
              ["CAN High", "CAN1-H", "OBD Pin 6"],
              ["CAN Low", "CAN1-L", "OBD Pin 14"],
              ["Masse", "Gemeinsame Signalmasse", "Freigegebenen OBD-Massepin verwenden"],
              ["Versorgung", "USB-C", "Keine parallele Einspeisung über OBD Pin 16"],
              ["Terminierung", "120 Ohm am Adapter aus", "Fahrzeugbus nicht zusätzlich terminieren"],
          ], [37*mm, 63*mm, 69*mm]),
          P("Werkstatt-Abnahme", "H2M"),
          bullets([
              "Sichtprüfung, Zugentlastung und Verpolschutz dokumentieren.",
              "Transceiver-TXD mit ungefähr 10 kOhm an 3,3 V rezessiv halten; CAN1-TX vor Abreise kontrolliert verbinden. Ein von außen bedienbarer TX-Schalter ist die bevorzugte zusätzliche Sicherung.",
              "Adapter ohne Fahrzeug über USB starten; Banner muss 'MOT MAXUS DIAGNOSTIC 0.2' anzeigen.",
              "Befehl 'status' muss mode=passive, tx=disabled und bus=CAN1 melden.",
              "OBD-Kabel beidseitig durchmessen: ausschließlich 6/14 plus der freigegebene Massepfad.",
              "CAN-H/CAN-L dürfen nicht vertauscht sein; keine Verbindung zu 1/9 oder 12/13.",
              "Firmware-Binärdatei und SHA-256 zusammen mit dem Testpaket ablegen.",
          ]),
          P("Abbruch vor Fahrzeuganschluss", "H2M"),
          P("Nicht anschließen bei unklarer OBD-Belegung, undokumentierter TX-Verkabelung, aktivem 120-Ohm-Abschluss, fehlender rezessiver TXD-Vorspannung, beschädigter Isolation, Erwärmung, Geruch oder instabiler USB-Versorgung.", "WarnM"),
          PageBreak()]

story += [P("4. Bedienung des Diagnose-Builds", "H1M"),
          P("USB-Serial mit 115200 Baud öffnen und die komplette Sitzung in eine Textdatei mitschneiden. Zeilenenden CR, LF oder CRLF werden akzeptiert."),
          table([
              ["Befehl", "Wirkung"],
              ["status", "Busmodus, Frame-/ID-Zähler, Fehler, verworfene IDs und Alter des letzten Frames"],
              ["reset", "Löscht die RAM-Aufzeichnung und startet eine neue Messphase"],
              ["ids", "Kompakte, nach Identifier sortierte Liste"],
              ["dump", "Vollständige Statistik aller gesehenen Identifier"],
              ["stream on", "Gibt jeden empfangenen Frame als MAXUS RAW aus"],
              ["stream off", "Stoppt nur die Rohdatenausgabe; Statistik läuft weiter"],
              ["mark <label>", "Schreibt eine beschriftete Millisekunden-Zeitmarke in das Protokoll"],
              ["uds arm read-only", "Öffnet ein 30-Sekunden-Fenster für die zweite Freigabestufe"],
              ["uds enable", "Wechselt nur innerhalb des Arm-Fensters in den Whitelist-UDS-Modus"],
              ["uds list", "Zeigt feste ECU-Paare und zulässige DIDs"],
              ["uds read <ziel> <did>", "Sendet genau eine freigegebene ReadDataByIdentifier-Anfrage"],
              ["uds passive", "Beendet TX sofort und installiert CAN1 wieder listen-only"],
          ], [38*mm, 131*mm]),
          P("Beispiel", "H2M"),
          P("reset<br/>mark ignition-off<br/>stream on<br/>mark ignition-on<br/>mark drive-start<br/>mark drive-stop<br/>mark charge-connect<br/>stream off<br/>status<br/>ids<br/>dump", "CodeM"),
          P("Rohdatenformat", "H2M"),
          P("MAXUS RAW &lt;Millisekunden&gt; &lt;STD|EXT&gt; &lt;CAN-ID&gt; &lt;DLC&gt; &lt;Bytes&gt;", "CodeM"),
          P("Interpretation der Statuswerte", "H2M"),
          bullets([
              "frames=0 nach Aktivierung des Fahrzeugs: Verbindung, Pins, Masse oder Bitrate prüfen; nicht umverdrahten.",
              "rxErrors steigend: Test abbrechen und Verbindung dokumentieren.",
              "droppedIds größer 0: mehr als 192 unterschiedliche IDs; Rohstream ist dann zwingend erforderlich.",
              "changed=0x00: Nutzdaten waren konstant; gesetzte Bits zeigen veränderte Bytepositionen.",
              "Der Recorder ist flüchtig. Vor Reset, USB-Trennung oder Fahrzeugwechsel immer ids und dump sichern.",
          ]),
          PageBreak()]

story += [P("5. Auswärtiger Testplan", "H1M"),
          P("Ziel 1 ist ein vollständiger, zeitlich markierter Mitschnitt auf OBD 6/14. Erst wenn dieser Teil fehlerfrei abgeschlossen ist, folgt Ziel 2 mit einzelnen whitelisted Read-only-UDS-Anfragen. Es werden vor Ort keine Pins gewechselt."),
          table([
              ["Phase", "Aktion", "Marke / Nachweis", "Dauer"],
              ["A", "Fahrzeug aus, Adapter per USB starten", "Banner, status", "2 min"],
              ["B", "OBD verbinden, Fahrzeug weiter aus", "reset; mark vehicle-off", "2 min"],
              ["C", "Entriegeln, Türen einzeln öffnen/schliessen", "mark unlock / door-*", "3 min"],
              ["D", "Zündung/Fahrbereitschaft einschalten", "mark ignition-on / ready", "2 min"],
              ["E", "Standbedienung: Licht, Lüftung, Bremse, Fahrstufe", "je Aktion eigene mark-Zeile", "4 min"],
              ["F", "Kurze Fahrt mit Stillstand, Beschleunigen, Rollen, Rekuperation", "mark drive-start / drive-stop", "10-15 min"],
              ["G", "Fahrzeug aus, verriegeln", "mark ignition-off / lock", "3 min"],
              ["H", "AC-Ladekabel anstecken, Laden starten", "mark plug / charge-start", "5 min"],
              ["I", "Laden stoppen, Kabel angesteckt lassen, dann ausstecken", "mark charge-stop / unplug", "5 min"],
              ["J", "stream off; status; ids; dump", "Logdatei speichern", "2 min"],
              ["K", "Nur nach passivem Erfolg: UDS zweistufig aktivieren", "status muss uds-read-only zeigen", "1 min"],
              ["L", "uds list; einzelne freigegebene Reads", "jede TX-/Response-Zeile sichern", "5 min"],
              ["M", "uds passive; status", "mode=passive, tx=disabled", "1 min"],
          ], [12*mm, 68*mm, 64*mm, 25*mm]),
          P("SOC-Vergleich", "H2M"),
          P("Zu Beginn, nach der Fahrt und während des Ladens den im Fahrzeug angezeigten SOC zusammen mit der Uhrzeit notieren. Ideal sind mindestens zwei Änderungen um 1 Prozentpunkt oder mehr. Falls möglich zusätzlich Kilometerstand und angezeigte Reichweite protokollieren."),
          P("Rohstream", "H2M"),
          P("stream on vor der ersten Zustandsänderung einschalten und bis zum Ende laufen lassen. Wenn das Terminal Daten verliert oder der Rechner überfordert ist, stream off verwenden, die jeweilige Phase wiederholen und zumindest ids/dump sichern."),
          PageBreak()]

story += [P("6. Abbruchkriterien und Fehlerbehandlung", "H1M"),
          P("Sofort abbrechen, USB und danach OBD trennen, wenn eines der folgenden Ereignisse eintritt:", "WarnM"),
          bullets([
              "Warnlampen, Fehlermeldungen oder verändertes Fahrzeugverhalten nach Anschluss.",
              "CAN-Empfangsfehler steigen fortlaufend oder der Controller meldet einen Startfehler.",
              "Adapter, Kabel, Transceiver oder Spannungsversorgung werden ungewöhnlich warm.",
              "Rauch, Geruch, Neustartschleifen oder instabile USB-Verbindung.",
              "CAN-H/CAN-L-Spannungen oder Widerstandsmessungen sind unplausibel.",
              "Das Startbanner nennt nicht eindeutig 'MOT MAXUS DIAGNOSTIC 0.2' oder der Startstatus meldet nicht mode=passive und tx=disabled.",
          ]),
          P("Keine Massnahmen vor Ort", "H2M"),
          bullets([
              "TX-Verkabelung oder einen vorhandenen TX-Schalter nicht verändern; nur nach Testplan bedienen.",
              "Keine andere Firmware flashen.",
              "Keine OBD-Pins umstecken oder alternative Paare ausprobieren.",
              "Keine 120-Ohm-Terminierung zuschalten.",
              "Keine unbekannten Terminalbefehle oder CAN-Injection-Werkzeuge verwenden.",
          ]),
          P("Fehlerbericht", "H2M"),
          table([
              ["Pflichtangabe", "Beispiel / Inhalt"],
              ["Zeit und Testphase", "14:32, Phase F, leichte Rekuperation"],
              ["Fahrzeugzustand", "READY, 63 Prozent SOC, keine Ladung"],
              ["Letzte Terminalzeilen", "Mindestens 30 Sekunden vor dem Ereignis"],
              ["status-Ausgabe", "Frames, IDs, rxErrors, droppedIds"],
              ["Foto", "Adapter, OBD-Stecker und Fahrzeuganzeige"],
              ["Verhalten nach Trennung", "Warnung verschwunden / weiterhin vorhanden"],
          ], [42*mm, 127*mm]),
          PageBreak()]

story += [P("7. Auswertung und nächster Entwicklungsschritt", "H1M"),
          P("Die Auswertung korreliert Zeitmarken, Fahrzeuganzeige und Byteänderungen. Priorität haben bekannte Vergleichs-IDs und wiederholbare Zustandswechsel; einzelne Korrelationen werden nicht sofort als Signaldefinition übernommen."),
          table([
              ["Kandidat", "Prüfung"],
              ["0x540", "Odometer-Änderung und mögliche Byteordnung/Skalierung"],
              ["0x6F0", "Geschwindigkeit gegen Fahrphasen"],
              ["0x6F1", "Zündung, READY und Wachzustand"],
              ["0x6F2", "SOC- und Leistungskandidaten gegen Anzeige/Fahrt"],
              ["0x281", "Verriegelung"],
              ["0x375", "Türen und Licht"],
              ["0x510", "Lüftung/HVAC"],
              ["0x7C8 / 0x7EB", "Nur vorhandene Diagnoseantworten beobachten; keine Anfrage im Build 0.1"],
          ], [38*mm, 131*mm]),
          P("Freigabekriterium für den aktiven Modus", "H2M"),
          P("Der aktive Read-only-Modus ist bereits im Diagnosebuild enthalten. Er darf erst aktiviert werden, wenn der passive Bus stabil empfangen wurde, Bitrate und OBD-Paar bestätigt sind und keine Fahrzeugstörung auftrat. Nach jedem Neustart ist er wieder passiv."),
          P("Vorgesehene aktive Grenze", "H2M"),
          bullets([
              "Nur CAN1; CAN2 bleibt physisch und logisch passiv.",
              "Nur physisch adressierte VCU-/BMS-Ziele 0x7E3/0x7EB und 0x748/0x7C8.",
              "Nur UDS ReadDataByIdentifier (Service 0x22) mit fester DID-Whitelist.",
              "Keine Broadcastsuche über 0x7DF, keine Session-Umschaltung, kein Security Access und keine Schreib-/Steuerdienste.",
              "Eine Anfrage gleichzeitig, nur manuell, vollständiges TX-Protokoll und sofortiger Abbruch bei Fehlern.",
          ]),
          P("CLI-Aktivierung", "H2M"),
          P("uds arm read-only<br/>uds enable<br/>uds list<br/>uds read bms d117<br/>uds passive", "CodeM"),
          P("Erste DID-Kandidaten: VCU E002, E003, E015, E018, E019, E025, F190; BMS D117, B105, B11E und B110. Diese Liste ist ein Testkandidat aus verwandten Maxus-Modellen, keine bestätigte eDeliver-7-Spezifikation.", "CalloutM"),
          PageBreak()]

story += [P("8. Rückgabe-Checkliste", "H1M"),
          P("Nach dem Test werden folgende Dateien und Angaben gemeinsam zurückgegeben:"),
          bullets([
              "Vollständiges USB-Serial-Protokoll vom Startbanner bis zum abschliessenden dump.",
              "Separates Kurzprotokoll mit Uhrzeit, SOC, Kilometerstand und den ausgeführten Phasen.",
              "Fotos der Adapterverdrahtung, des OBD-Steckers und relevanter Fahrzeuganzeigen.",
              "Angabe, ob Warnlampen, Kommunikationsfehler oder ungewöhnliches Verhalten auftraten.",
              "Bestätigung, dass keine Verdrahtungs- oder Firmwareänderung vorgenommen wurde.",
          ]),
          P("Dateinamenschema", "H2M"),
          P("YYYY-MM-DD_edeliver7_<fahrzeugkuerzel>_passive-can1_<inhalt>.txt", "CodeM"),
          P("Quellenbasis", "H2M"),
          bullets([
              "MOT Repository: aktuelle Governance-, CAN-, Hardware- und Receive-only-Unterlagen.",
              "Open Vehicle Monitoring System 3: öffentliche Maxus-Module eDeliver 3, Euniq 5/6 und T90 EV, Quellstand geprüft am 12.10.2026.",
              "OVMS-Dokumentation: Maxus T90 EV und allgemeine CAN-Logging-Unterlagen.",
          ]),
          P("Referenzen", "H2M"),
          P("https://github.com/openvehicles/Open-Vehicle-Monitoring-System-3<br/>https://docs.openvehicles.com/en/latest/components/vehicle_maxus_t90/docs/index.html<br/>https://docs.openvehicles.com/en/latest/crtd/can_logging.html", "SmallM"),
          Spacer(1, 8*mm),
          P("Ergebnis des ersten Arbeitspakets", "H2M"),
          P("Der Adapter kann vor der Abreise vollständig vorbereitet, geprüft und mit einem unveränderlichen Diagnosebuild versehen werden. Der Feldtest benötigt nur Fahrzeug, USB-Rechner, Terminalaufzeichnung und diese Anleitung. Passive Discovery und eng begrenzte Read-only-UDS-Tests sind ohne erneutes Flashen möglich.", "CalloutM")]

OUT.parent.mkdir(parents=True, exist_ok=True)
Doc(OUT).build(story)
print(OUT)
