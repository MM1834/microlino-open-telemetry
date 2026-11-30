"""Localized MOT notification email subjects and plain-text bodies."""

from datetime import datetime, timezone

SUPPORTED_LANGUAGES = {"de", "en", "fr", "it"}
DEFAULT_LANGUAGE = "de"
KM_TO_MILES = 0.621371192237334


def language(preference):
    value = str((preference or {}).get("notificationLanguage") or DEFAULT_LANGUAGE).lower()
    return value if value in SUPPORTED_LANGUAGES else DEFAULT_LANGUAGE


def number(value, digits=1, lang="de"):
    rendered = f"{float(value):.{digits}f}"
    return rendered.replace(".", ",") if lang in {"de", "fr", "it"} else rendered


def unit_system(preference):
    return "uk" if str((preference or {}).get("unitSystem", "")).lower() == "uk" else "metric"


def distance_text(value_km, preference, lang, digits=0):
    if unit_system(preference) == "uk":
        return f"{number(float(value_km) * KM_TO_MILES, digits, lang)} mi"
    return f"{number(value_km, digits, lang)} km"


def efficiency_text(value_kwh_per_100_km, preference, lang, digits=1):
    if value_kwh_per_100_km is None:
        return "--"
    value = float(value_kwh_per_100_km)
    if unit_system(preference) == "uk":
        return "-- mi/kWh" if value <= 0 else f"{number(100 * KM_TO_MILES / value, digits, lang)} mi/kWh"
    return f"{number(value, digits, lang)} kWh/100 km"


def _unknown(lang):
    return {"de": "unbekannt", "en": "unknown", "fr": "inconnu", "it": "sconosciuto"}[lang]


def soc_target(preference, vehicle_id, vehicle_name, threshold, reached_soc):
    lang = language(preference)
    values = {
        "de": (f"MOT - {vehicle_id} hat {threshold:g}% erreicht", f"MOT: {vehicle_name} ({vehicle_id}) hat beim Laden {reached_soc:g}% SOC erreicht (Ziel {threshold:g}%). Info, keine Ladesteuerung."),
        "en": (f"MOT - {vehicle_id} reached {threshold:g}%", f"MOT: {vehicle_name} ({vehicle_id}) reached {reached_soc:g}% SOC while charging (target {threshold:g}%). Information only; no charging control."),
        "fr": (f"MOT - {vehicle_id} a atteint {threshold:g} %", f"MOT : {vehicle_name} ({vehicle_id}) a atteint {reached_soc:g} % de SOC pendant la recharge (objectif {threshold:g} %). Information uniquement ; aucune commande de recharge."),
        "it": (f"MOT - {vehicle_id} ha raggiunto il {threshold:g}%", f"MOT: {vehicle_name} ({vehicle_id}) ha raggiunto il {reached_soc:g}% di SOC durante la ricarica (obiettivo {threshold:g}%). Solo informazione; nessun controllo della ricarica."),
    }
    return values[lang]


def charging_stop(preference, vehicle_id, vehicle_name, stopped_soc, threshold):
    lang = language(preference)
    values = {
        "de": (f"MOT - Ladestopp bei {stopped_soc:g}% ({vehicle_id})", f"MOT: Der Ladevorgang von {vehicle_name} ({vehicle_id}) ist bei {stopped_soc:g}% SOC seit mindestens 60 Sekunden gestoppt (Ladestopp-Ziel {threshold:g}%). Das Fahrzeug ist weiterhin eingesteckt. Dies kann auch ein manueller Stopp oder externes Lastmanagement sein. Info, keine Ladesteuerung."),
        "en": (f"MOT - Charging stopped at {stopped_soc:g}% ({vehicle_id})", f"MOT: Charging of {vehicle_name} ({vehicle_id}) has been stopped at {stopped_soc:g}% SOC for at least 60 seconds (target {threshold:g}%). The vehicle remains plugged in. This may also be a manual stop or external load management. Information only; no charging control."),
        "fr": (f"MOT - Recharge arrêtée à {stopped_soc:g} % ({vehicle_id})", f"MOT : la recharge de {vehicle_name} ({vehicle_id}) est arrêtée à {stopped_soc:g} % de SOC depuis au moins 60 secondes (objectif {threshold:g} %). Le véhicule reste branché. Il peut aussi s'agir d'un arrêt manuel ou d'une gestion de charge externe. Information uniquement ; aucune commande de recharge."),
        "it": (f"MOT - Ricarica interrotta al {stopped_soc:g}% ({vehicle_id})", f"MOT: la ricarica di {vehicle_name} ({vehicle_id}) è ferma al {stopped_soc:g}% di SOC da almeno 60 secondi (obiettivo {threshold:g}%). Il veicolo è ancora collegato. Può trattarsi anche di un arresto manuale o di gestione esterna del carico. Solo informazione; nessun controllo della ricarica."),
    }
    return values[lang]


def sms_soc_target(preference, vehicle_id, reached_soc, threshold):
    lang = language(preference)
    return {
        "de": f"MOT: {vehicle_id} hat beim Laden {reached_soc:g}% SOC erreicht (Ziel {threshold:g}%). Info, keine Ladesteuerung.",
        "en": f"MOT: {vehicle_id} reached {reached_soc:g}% SOC while charging (target {threshold:g}%). Information only; no charging control.",
        "fr": f"MOT: {vehicle_id} a atteint {reached_soc:g}% SOC en recharge (objectif {threshold:g}%). Information uniquement; aucune commande de recharge.",
        "it": f"MOT: {vehicle_id} ha raggiunto {reached_soc:g}% SOC in ricarica (obiettivo {threshold:g}%). Solo informazione; nessun controllo ricarica.",
    }[lang]


def sms_charging_stop(preference, vehicle_id, stopped_soc, threshold):
    lang = language(preference)
    return {
        "de": f"MOT: {vehicle_id} Ladestopp bei {stopped_soc:g}% (Ziel {threshold:g}%). Seit 60s nicht am Laden, weiterhin eingesteckt. Info, keine Ladesteuerung.",
        "en": f"MOT: {vehicle_id} charging stopped at {stopped_soc:g}% (target {threshold:g}%). Not charging for 60s, still plugged in. Information only.",
        "fr": f"MOT: recharge de {vehicle_id} arretee a {stopped_soc:g}% (objectif {threshold:g}%). Sans recharge depuis 60s, vehicule branche. Information uniquement.",
        "it": f"MOT: ricarica di {vehicle_id} ferma al {stopped_soc:g}% (obiettivo {threshold:g}%). Non carica da 60s, ancora collegato. Solo informazione.",
    }[lang]


def supply_undervoltage(preference, vehicle_id, vehicle_name, voltage, received_at):
    lang = language(preference)
    n = _unknown(lang) if voltage is None else number(voltage, 2, lang)
    unit = "" if voltage is None else " V"
    measured = datetime.fromtimestamp(received_at / 1000, timezone.utc).isoformat(timespec="minutes")
    values = {
        "de": (f"MOT - 12-V-Unterspannung ({vehicle_id})", f"MOT: Bei {vehicle_name} ({vehicle_id}) wurde eine qualifizierte 12-V-Unterspannung erkannt.\n\nAktuelle Bordnetzspannung: {n}{unit}\nMesszeit: {measured}\n\nMessquelle: separater Batteriemonitor oder Adaptermessung. Information; keine Fahrzeug- oder Ladesteuerung."),
        "en": (f"MOT - 12 V undervoltage ({vehicle_id})", f"MOT detected qualified 12 V undervoltage for {vehicle_name} ({vehicle_id}).\n\nCurrent board-system voltage: {n}{unit}\nMeasured: {measured}\n\nSource: separate battery monitor or adapter measurement. Information only; no vehicle or charging control."),
        "fr": (f"MOT - Sous-tension 12 V ({vehicle_id})", f"MOT a détecté une sous-tension 12 V qualifiée pour {vehicle_name} ({vehicle_id}).\n\nTension actuelle du réseau de bord : {n}{unit}\nMesure : {measured}\n\nSource : moniteur de batterie séparé ou mesure de l’adaptateur. Information uniquement ; aucune commande du véhicule ou de la recharge."),
        "it": (f"MOT - Sottotensione 12 V ({vehicle_id})", f"MOT ha rilevato una sottotensione 12 V qualificata per {vehicle_name} ({vehicle_id}).\n\nTensione attuale della rete di bordo: {n}{unit}\nMisurata: {measured}\n\nFonte: monitor batteria separato o misura dell’adattatore. Solo informazione; nessun controllo del veicolo o della ricarica."),
    }
    return values[lang]


def sms_supply_undervoltage(preference, vehicle_id, voltage):
    lang = language(preference)
    n = "unknown" if voltage is None else f"{float(voltage):.2f} V"
    return {
        "de": f"MOT: {vehicle_id} 12V-Unterspannung ({n}). Information.",
        "en": f"MOT: {vehicle_id} 12V undervoltage ({n}). Information.",
        "fr": f"MOT: sous-tension 12V {vehicle_id} ({n}). Information.",
        "it": f"MOT: sottotensione 12V {vehicle_id} ({n}). Informazione.",
    }[lang]


def supply_overvoltage(preference, vehicle_id, vehicle_name, voltage, received_at):
    lang = language(preference)
    n = _unknown(lang) if voltage is None else number(voltage, 2, lang)
    unit = "" if voltage is None else " V"
    measured = datetime.fromtimestamp(received_at / 1000, timezone.utc).isoformat(timespec="minutes")
    values = {
        "de": (f"MOT - 12-V-Überspannung ({vehicle_id})", f"MOT: Bei {vehicle_name} ({vehicle_id}) wurde eine qualifizierte 12-V-Überspannung erkannt.\n\nAktuelle Bordnetzspannung: {n}{unit}\nMesszeit: {measured}\n\nGEL-Grenzwert: über 14,40 V in drei Messzyklen. Information; keine Fahrzeug- oder Ladesteuerung."),
        "en": (f"MOT - 12 V overvoltage ({vehicle_id})", f"MOT detected qualified 12 V overvoltage for {vehicle_name} ({vehicle_id}).\n\nCurrent board-system voltage: {n}{unit}\nMeasured: {measured}\n\nGEL limit: above 14.40 V for three measurement cycles. Information only; no vehicle or charging control."),
        "fr": (f"MOT - Surtension 12 V ({vehicle_id})", f"MOT a détecté une surtension 12 V qualifiée pour {vehicle_name} ({vehicle_id}).\n\nTension actuelle : {n}{unit}\nMesure : {measured}\n\nLimite GEL : plus de 14,40 V durant trois cycles. Information uniquement."),
        "it": (f"MOT - Sovratensione 12 V ({vehicle_id})", f"MOT ha rilevato una sovratensione 12 V qualificata per {vehicle_name} ({vehicle_id}).\n\nTensione attuale: {n}{unit}\nMisurata: {measured}\n\nLimite GEL: oltre 14,40 V per tre cicli. Solo informazione."),
    }
    return values[lang]


def sms_supply_overvoltage(preference, vehicle_id, voltage):
    lang = language(preference)
    n = "unknown" if voltage is None else f"{float(voltage):.2f} V"
    return {
        "de": f"MOT: {vehicle_id} 12V-Ueberspannung ({n}), GEL-Grenzwert >14,40 V. Information.",
        "en": f"MOT: {vehicle_id} 12V overvoltage ({n}), GEL limit >14.40 V. Information.",
        "fr": f"MOT: surtension 12V {vehicle_id} ({n}), limite GEL >14,40 V. Information.",
        "it": f"MOT: sovratensione 12V {vehicle_id} ({n}), limite GEL >14,40 V. Informazione.",
    }[lang]


def tyre_pressure_alarm(preference, vehicle_id, vehicle_name, pressures, received_at):
    lang = language(preference)
    labels = {
        "de": ("VL", "VR", "HL", "HR"), "en": ("FL", "FR", "RL", "RR"),
        "fr": ("AVG", "AVD", "ARG", "ARD"), "it": ("AS", "AD", "PS", "PD"),
    }[lang]
    values = [pressures.get(key) for key in ("frontLeft", "frontRight", "rearLeft", "rearRight")]
    pressure_text = " · ".join(
        f"{label} {_unknown(lang) if value is None else number(value, 2, lang) + ' bar'}"
        for label, value in zip(labels, values)
    )
    measured = datetime.fromtimestamp(received_at / 1000, timezone.utc).isoformat(timespec="minutes")
    messages = {
        "de": (f"MOT - Reifendruckalarm ({vehicle_id})", f"MOT: Bei {vehicle_name} ({vehicle_id}) lag heute mindestens ein frischer Reifendruck im roten Bereich.\n\n{pressure_text}\nErste rote Messung des Tages: {measured}\n\nAlarmgrenze: höchstens 1,70 bar. Werte über 2,00 bar werden nur als dezente Warnung dargestellt und lösen diese E-Mail nicht aus. Information; keine Fahrzeugsteuerung."),
        "en": (f"MOT - Tyre-pressure alarm ({vehicle_id})", f"MOT detected at least one fresh tyre pressure in the red range today for {vehicle_name} ({vehicle_id}).\n\n{pressure_text}\nFirst red reading of the day: {measured}\n\nAlarm limit: 1.70 bar or lower. Values above 2.00 bar are shown only as a subtle warning and do not trigger this email. Information only; no vehicle control."),
        "fr": (f"MOT - Alarme de pression ({vehicle_id})", f"MOT a détecté aujourd’hui au moins une pression récente dans la zone rouge pour {vehicle_name} ({vehicle_id}).\n\n{pressure_text}\nPremière mesure rouge du jour : {measured}\n\nSeuil d’alarme : 1,70 bar ou moins. Les valeurs supérieures à 2,00 bar sont uniquement signalées discrètement et ne déclenchent pas cet e-mail. Information uniquement."),
        "it": (f"MOT - Allarme pressione ({vehicle_id})", f"MOT ha rilevato oggi almeno una pressione recente nella zona rossa per {vehicle_name} ({vehicle_id}).\n\n{pressure_text}\nPrima misura rossa del giorno: {measured}\n\nSoglia di allarme: 1,70 bar o meno. I valori superiori a 2,00 bar sono mostrati solo come avviso discreto e non attivano questa e-mail. Solo informazione."),
    }
    return messages[lang]


def sms_tyre_pressure_alarm(preference, vehicle_id, pressures):
    lang = language(preference)
    values = "/".join(
        "--" if pressures.get(key) is None else f"{float(pressures[key]):.2f}"
        for key in ("frontLeft", "frontRight", "rearLeft", "rearRight")
    )
    return {
        "de": f"MOT: {vehicle_id} Reifendruckalarm VL/VR/HL/HR {values} bar. Grenze <=1.70 bar.",
        "en": f"MOT: {vehicle_id} tyre alarm FL/FR/RL/RR {values} bar. Limit <=1.70 bar.",
        "fr": f"MOT: alarme pneus {vehicle_id} AVG/AVD/ARG/ARD {values} bar. Limite <=1.70 bar.",
        "it": f"MOT: allarme gomme {vehicle_id} AS/AD/PS/PD {values} bar. Limite <=1.70 bar.",
    }[lang]


def charging_summary(preference, vehicle_id, name, state, duration, reason,
                     capacity_kwh=None, coverage_percent=None,
                     soc_estimate_kwh=None):
    lang = language(preference); unknown = _unknown(lang)
    start = unknown if state.start_soc is None else f"{state.start_soc:g}%"
    end = unknown if state.last_soc is None else f"{state.last_soc:g}%"
    delta = unknown if state.start_soc is None or state.last_soc is None else f"{state.last_soc-state.start_soc:+g}"
    n = lambda value, digits: number(value, digits, lang)
    incomplete = coverage_percent is not None and coverage_percent < 95
    measured_labels = {
        "de": "Gemessene geladene Energie (Mindestwert)" if incomplete else "Gemessene geladene Energie",
        "en": "Measured energy charged (minimum)" if incomplete else "Measured energy charged",
        "fr": "Énergie rechargée mesurée (minimum)" if incomplete else "Énergie rechargée mesurée",
        "it": "Energia caricata misurata (minimo)" if incomplete else "Energia caricata misurata",
    }
    estimate_labels = {"de": "SOC-basierte Schätzung", "en": "SOC-based estimate",
                       "fr": "Estimation basée sur le SOC", "it": "Stima basata sul SOC"}
    coverage_labels = {"de": "Datenabdeckung Leistung", "en": "Power-data coverage",
                       "fr": "Couverture des données de puissance", "it": "Copertura dati di potenza"}
    profile_labels = {"de": "Batterieprofil", "en": "battery profile",
                      "fr": "profil de batterie", "it": "profilo batteria"}
    quality_notes = {
        "de": "Unvollständig wegen Telemetrieunterbruch." if incomplete else "Leistungsdaten weitgehend vollständig.",
        "en": "Incomplete due to a telemetry interruption." if incomplete else "Power data largely complete.",
        "fr": "Incomplète en raison d’une interruption de télémétrie." if incomplete else "Données de puissance largement complètes.",
        "it": "Incompleta a causa di un’interruzione della telemetria." if incomplete else "Dati di potenza sostanzialmente completi.",
    }
    measured = f"{measured_labels[lang]}: {n(state.energy_kwh, 2)} kWh"
    estimate = (f"{estimate_labels[lang]}: {n(soc_estimate_kwh, 2)} kWh "
                f"({n(capacity_kwh, 1)} kWh {profile_labels[lang]})"
                if soc_estimate_kwh is not None and capacity_kwh is not None
                else f"{estimate_labels[lang]}: {unknown}")
    coverage = (f"{coverage_labels[lang]}: {n(coverage_percent, 0)}% - {quality_notes[lang]}"
                if coverage_percent is not None else f"{coverage_labels[lang]}: {unknown}")
    values = {
        "de": (f"MOT - Ladezusammenfassung {end} ({vehicle_id})", f"MOT Ladezusammenfassung für {name} ({vehicle_id})\n\nStart-SOC (Display-CAN): {start}\nEnd-SOC (Display-CAN): {end}\nSOC-Änderung: {delta} Prozentpunkte\nDauer: {duration} Minuten\n{measured}\n{estimate}\n{coverage}\nAbschluss: {'Fahrzeug ausgesteckt' if reason == 'unplugged' else '10 Minuten nicht mehr geladen'}\n\nPassive Telemetrie; keine Ladesteuerung."),
        "en": (f"MOT - Charging summary {end} ({vehicle_id})", f"MOT charging summary for {name} ({vehicle_id})\n\nStart SOC (Display CAN): {start}\nEnd SOC (Display CAN): {end}\nSOC change: {delta} percentage points\nDuration: {duration} minutes\n{measured}\n{estimate}\n{coverage}\nCompleted: {'vehicle unplugged' if reason == 'unplugged' else 'not charging for 10 minutes'}\n\nPassive telemetry; no charging control."),
        "fr": (f"MOT - Résumé de recharge {end} ({vehicle_id})", f"Résumé de recharge MOT pour {name} ({vehicle_id})\n\nSOC initial (Display CAN) : {start}\nSOC final (Display CAN) : {end}\nVariation du SOC : {delta} points de pourcentage\nDurée : {duration} minutes\n{measured}\n{estimate}\n{coverage}\nFin : {'véhicule débranché' if reason == 'unplugged' else 'aucune recharge pendant 10 minutes'}\n\nTélémétrie passive ; aucune commande de recharge."),
        "it": (f"MOT - Riepilogo ricarica {end} ({vehicle_id})", f"Riepilogo ricarica MOT per {name} ({vehicle_id})\n\nSOC iniziale (Display CAN): {start}\nSOC finale (Display CAN): {end}\nVariazione SOC: {delta} punti percentuali\nDurata: {duration} minuti\n{measured}\n{estimate}\n{coverage}\nConclusione: {'veicolo scollegato' if reason == 'unplugged' else 'nessuna ricarica per 10 minuti'}\n\nTelemetria passiva; nessun controllo della ricarica."),
    }
    return values[lang]


def journey_summary(preference, vehicle_id, name, summary):
    lang = language(preference); n = lambda value, digits=1: number(value, digits, lang)
    journey_distance = distance_text(summary.distance_km, preference, lang, 0)
    journey_efficiency = efficiency_text(summary.net_kwh_per_100_km, preference, lang)
    timeout = summary.completion_trigger == "telemetry_timeout"
    delayed = summary.completion_trigger == "offline_backfill"
    source_key = "firmware" if summary.source_flag == "Firmware-Zähler" else "telemetry"
    source = {
        "de": {"firmware": "Firmware-Zähler", "telemetry": "Telemetrie-Schätzung"},
        "en": {"firmware": "firmware counter", "telemetry": "telemetry estimate"},
        "fr": {"firmware": "compteur du firmware", "telemetry": "estimation télémétrique"},
        "it": {"firmware": "contatore firmware", "telemetry": "stima telemetrica"},
    }[lang][source_key]
    elevation = ""
    altitude_ascent = getattr(summary, "altitude_ascent_m", None)
    altitude_descent = getattr(summary, "altitude_descent_m", None)
    if altitude_ascent is not None and altitude_descent is not None:
        elevation_labels = {
            "de": ("Höhenmeter", "auf", "ab"),
            "en": ("Elevation", "up", "down"),
            "fr": ("Dénivelé", "positif", "négatif"),
            "it": ("Dislivello", "salita", "discesa"),
        }[lang]
        elevation = (
            f"{elevation_labels[0]}: +{n(altitude_ascent, 0)} m "
            f"{elevation_labels[1]} / -{n(altitude_descent, 0)} m "
            f"{elevation_labels[2]}\n"
        )
    odometer_note = ""
    if getattr(summary, "odometer_anomaly_count", 0) > 0:
        odometer_note = {
            "de": "Hinweis zur Datenqualität: Mindestens ein rückläufiger Kilometerstand wurde als Telemetrie-Ausreißer ignoriert; die Strecke verwendet nur monotone Werte.\n\n",
            "en": "Data-quality note: At least one decreasing odometer reading was ignored as a telemetry outlier; the distance uses monotonic values only.\n\n",
            "fr": "Remarque sur la qualité des données : au moins une valeur décroissante du compteur kilométrique a été ignorée comme anomalie de télémétrie ; la distance utilise uniquement les valeurs monotones.\n\n",
            "it": "Nota sulla qualità dei dati: almeno una lettura decrescente del contachilometri è stata ignorata come anomalia di telemetria; la distanza usa solo valori monotoni.\n\n",
        }[lang]
    delayed_note = ""
    if delayed:
        delayed_note = {
            "de": "Hinweis: Diese Fahrt wurde nachträglich aus dem lokalen Adapter-Cache übertragen.\n\n",
            "en": "Note: This journey was uploaded later from the adapter's local cache.\n\n",
            "fr": "Remarque : ce trajet a été transmis ultérieurement depuis le cache local de l’adaptateur.\n\n",
            "it": "Nota: questo viaggio è stato trasmesso successivamente dalla cache locale dell’adattatore.\n\n",
        }[lang]
    values = {
        "de": (f"MOT - Fahrt {journey_distance} mit {name}", f"MOT: Fahrt mit {name} ({vehicle_id}) abgeschlossen.\n\nStrecke: {journey_distance}\nFahrzeit: {summary.duration_minutes} min\n{elevation}Verbrauchter SOC: {n(summary.soc_used)} %-Punkte\nEnergie bezogen: {n(summary.energy_drawn_kwh, 2)} kWh\nRekuperiert: {n(summary.energy_regen_kwh, 2)} kWh\nVerbrauchte Netto-Leistung: {n(summary.energy_net_kwh, 2)} kWh\nNettoverbrauch: {journey_efficiency}\n\n{delayed_note}{'Fahrtende: 30-Min.-Telemetrie-Timeout (Werte bis zum letzten empfangenen Signal)\n\n' if timeout else ''}{odometer_note}Energiequelle: {source}\nInfo, keine Abrechnungs- oder Präzisionsmessung."),
        "en": (f"MOT - {journey_distance} journey with {name}", f"MOT: Journey with {name} ({vehicle_id}) completed.\n\nDistance: {journey_distance}\nDriving time: {summary.duration_minutes} min\n{elevation}SOC used: {n(summary.soc_used)} percentage points\nEnergy drawn: {n(summary.energy_drawn_kwh, 2)} kWh\nRecuperated: {n(summary.energy_regen_kwh, 2)} kWh\nNet energy used: {n(summary.energy_net_kwh, 2)} kWh\nNet consumption: {journey_efficiency}\n\n{delayed_note}{'Journey end: 30-minute telemetry timeout (values up to the last received signal)\n\n' if timeout else ''}{odometer_note}Energy source: {source}\nInformation only; not a billing or precision measurement."),
        "fr": (f"MOT - Trajet de {journey_distance} avec {name}", f"MOT : trajet avec {name} ({vehicle_id}) terminé.\n\nDistance : {journey_distance}\nDurée de conduite : {summary.duration_minutes} min\n{elevation}SOC consommé : {n(summary.soc_used)} points de pourcentage\nÉnergie prélevée : {n(summary.energy_drawn_kwh, 2)} kWh\nRécupération : {n(summary.energy_regen_kwh, 2)} kWh\nÉnergie nette consommée : {n(summary.energy_net_kwh, 2)} kWh\nConsommation nette : {journey_efficiency}\n\n{delayed_note}{'Fin du trajet : délai de télémétrie de 30 minutes (valeurs jusqu’au dernier signal reçu)\n\n' if timeout else ''}{odometer_note}Source d’énergie: {source}\nInformation uniquement ; aucune mesure de facturation ou de précision."),
        "it": (f"MOT - Viaggio di {journey_distance} con {name}", f"MOT: viaggio con {name} ({vehicle_id}) concluso.\n\nDistanza: {journey_distance}\nTempo di guida: {summary.duration_minutes} min\n{elevation}SOC utilizzato: {n(summary.soc_used)} punti percentuali\nEnergia prelevata: {n(summary.energy_drawn_kwh, 2)} kWh\nRecuperata: {n(summary.energy_regen_kwh, 2)} kWh\nEnergia netta utilizzata: {n(summary.energy_net_kwh, 2)} kWh\nConsumo netto: {journey_efficiency}\n\n{delayed_note}{'Fine viaggio: timeout telemetria di 30 minuti (valori fino all’ultimo segnale ricevuto)\n\n' if timeout else ''}{odometer_note}Fonte energia: {source}\nSolo informazione; non è una misura fiscale o di precisione."),
    }
    return values[lang]


def daily_summary(preference, report_date, summary, ongoing):
    lang = language(preference); name = str(preference.get("vehicleName") or preference["vehicleId"])[:40]
    n = lambda value, digits=1: number(value, digits, lang)
    date = report_date if lang == "en" else f"{report_date[8:10]}.{report_date[5:7]}.{report_date[:4]}"
    consumption = efficiency_text(summary["netKwhPer100Km"], preference, lang)
    total_distance = distance_text(summary["distanceKm"], preference, lang, 0)
    elevation = ""
    if summary.get("altitudeJourneyCount", 0) > 0:
        elevation_labels = {
            "de": ("Höhenmeter", "auf", "ab"),
            "en": ("Elevation", "up", "down"),
            "fr": ("Dénivelé", "positif", "négatif"),
            "it": ("Dislivello", "salita", "discesa"),
        }[lang]
        elevation = (
            f"{elevation_labels[0]}: +{n(summary['altitudeAscentM'], 0)} m "
            f"{elevation_labels[1]} / -{n(summary['altitudeDescentM'], 0)} m "
            f"{elevation_labels[2]}\n"
        )
    notes = {
        "de": "Hinweis: Eine Fahrt oder ein Ladevorgang läuft noch und ist in diesen Summen nicht enthalten. Der Vorgang wird dem Tag seines Abschlusses zugerechnet.",
        "en": "Note: A journey or charging session is still active and is not included. It will be assigned to the day on which it ends.",
        "fr": "Remarque : un trajet ou une recharge est encore en cours et n'est pas inclus. Il sera attribué au jour de sa fin.",
        "it": "Nota: un viaggio o una ricarica è ancora in corso e non è incluso. Sarà attribuito al giorno in cui termina.",
    }
    note = f"\n{notes[lang]}\n" if ongoing else ""
    anomaly_note = ""
    if summary.get("odometerAnomalyJourneyCount", 0) > 0:
        anomaly_note = "\n" + {
            "de": "Hinweis zur Datenqualität: Bei mindestens einer Fahrt wurden rückläufige Kilometerstände als Telemetrie-Ausreißer ignoriert; die Distanzen verwenden nur monotone Werte.",
            "en": "Data-quality note: Decreasing odometer readings were ignored as telemetry outliers on at least one journey; distances use monotonic values only.",
            "fr": "Remarque sur la qualité des données : des valeurs décroissantes du compteur kilométrique ont été ignorées comme anomalies de télémétrie pour au moins un trajet ; les distances utilisent uniquement les valeurs monotones.",
            "it": "Nota sulla qualità dei dati: in almeno un viaggio le letture decrescenti del contachilometri sono state ignorate come anomalie di telemetria; le distanze usano solo valori monotoni.",
        }[lang] + "\n"
    rows = {
        "de": ["MOT Tagesübersicht für", "Datum", "Fahrten", "Gesamtstrecke", "Gesamte Fahrzeit", "Energie bezogen", "Rekuperiert", "Nettoenergie", "Durchschnittlicher Nettoverbrauch", "Ladevorgänge", "Ladezeit laut Fahrzeug inkl. Regel- und Nachladephasen", "Geschätzte geladene Energie", "SOC-Zunahme", "Passive Telemetrie; keine Abrechnungs- oder Präzisionsmessung."],
        "en": ["MOT daily summary for", "Date", "Journeys", "Total distance", "Total driving time", "Energy drawn", "Recuperated", "Net energy", "Average net consumption", "Charging sessions", "Charging time reported by the vehicle incl. regulation and top-up phases", "Estimated energy charged", "SOC increase", "Passive telemetry; not a billing or precision measurement."],
        "fr": ["Résumé quotidien MOT pour", "Date", "Trajets", "Distance totale", "Temps de conduite total", "Énergie prélevée", "Récupération", "Énergie nette", "Consommation nette moyenne", "Recharges", "Temps de recharge signalé par le véhicule, phases de régulation et d’appoint incluses", "Énergie rechargée estimée", "Augmentation du SOC", "Télémétrie passive ; aucune mesure de facturation ou de précision."],
        "it": ["Riepilogo giornaliero MOT per", "Data", "Viaggi", "Distanza totale", "Tempo di guida totale", "Energia prelevata", "Recuperata", "Energia netta", "Consumo netto medio", "Ricariche", "Tempo di ricarica segnalato dal veicolo, incluse le fasi di regolazione e rabbocco", "Energia caricata stimata", "Aumento SOC", "Telemetria passiva; non è una misura fiscale o di precisione."],
    }[lang]
    point_units = {"de": "Prozentpunkte", "en": "percentage points", "fr": "points de pourcentage", "it": "punti percentuali"}
    supply = ""
    if summary.get("supplyVoltage") is not None:
        supply_labels = {
            "de": "12-V-Bordnetzspannung",
            "en": "12 V board-system voltage",
            "fr": "Tension du réseau de bord 12 V",
            "it": "Tensione rete di bordo 12 V",
        }
        supply = f"\n{supply_labels[lang]}: {n(summary['supplyVoltage'], 2)} V (MOT Lite)\n"
    text = (f"{rows[0]} {name} ({preference['vehicleId']})\n{rows[1]}: {date}\n\n{rows[2]}: {summary['journeyCount']}\n{rows[3]}: {total_distance}\n{rows[4]}: {summary['journeyDurationMinutes']} min\n{elevation}{rows[5]}: {n(summary['energyDrawnKwh'], 2)} kWh\n{rows[6]}: {n(summary['energyRegenKwh'], 2)} kWh\n{rows[7]}: {n(summary['energyNetKwh'], 2)} kWh\n{rows[8]}: {consumption}\n\n{rows[9]}: {summary['chargingCount']}\n{rows[10]}: {summary['chargingDurationMinutes']} min\n{rows[11]}: {n(summary['energyChargedKwh'], 2)} kWh\n{rows[12]}: {n(summary['chargingSocDelta'])} {point_units[lang]}{supply}{note}{anomaly_note}\n\n{rows[13]}")
    subjects = {"de": "Tagesübersicht", "en": "Daily summary", "fr": "Résumé quotidien", "it": "Riepilogo giornaliero"}
    return f"MOT - {subjects[lang]} {report_date} ({preference['vehicleId']})", text


def daily_correction(preference, report_date, summary):
    lang = language(preference)
    _, original = daily_summary(preference, report_date, summary, False)
    labels = {
        "de": ("Nachtrag zur Tagesübersicht", "Nachträglich übertragene Fahrtdaten wurden berücksichtigt."),
        "en": ("Daily summary update", "Journey data uploaded later has now been included."),
        "fr": ("Complément au résumé quotidien", "Les données de trajet transmises ultérieurement sont désormais incluses."),
        "it": ("Aggiornamento del riepilogo giornaliero", "I dati di viaggio trasmessi successivamente sono ora inclusi."),
    }[lang]
    return (
        f"MOT - {labels[0]} {report_date} ({preference['vehicleId']})",
        f"{labels[0]}\n{labels[1]}\n\n{original}",
    )
