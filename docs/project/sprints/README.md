# Active Work Package Index

> **Status:** Current index
>
> **Audience:** Maintainer and auditor

## Current release record

- [v1.0.0-rc.1 — completed repository and documentation consolidation](V1.0.0-RC.1.md)

## Active implementation work

- [REMOTE-OTA-001 — portal-authorized adapter and display updates](REMOTE-OTA-001.md)
  opens an isolated, default-disabled AWS control plane and separate N16/display
  firmware path. The adapter will download signed releases for itself or relay a
  separately downloaded image to its bonded 1.85C display without embedding the
  display application; productive firmware changes continue until a later
  reconciliation and integration gate.

- [AUTH-RECOVERY-001 — verified pilot email recovery](AUTH-RECOVERY-001.md)
  corrected the invitation path, migrated all 18 confirmed pilot accounts and
  restored normal Cognito password-reset delivery on 2026-11-03.

- [TRIP-RESET-001 — period since detected Microlino Trip reset](TRIP-RESET-001.md)
  is implemented in REV62, AWS and the portal; B.025 passed physical USB and
  cloud acceptance on 2026-11-03. Hosted portal upload remains maintainer-owned.

- [ECU-SW-001 — passive vehicle software versions](ECU-SW-001.md) implements
  REV49 decoder, local/cloud telemetry, responsive dashboard and the additive
  MOT Display screens on all three maintained targets; physical end-to-end
  acceptance remains open.

- [AWS-ABRP-001 — vehicle-scoped AWS-to-ABRP SOC bridge](AWS-ABRP-001.md)
  is an isolated, default-disabled repository candidate for `ml-pilot-027`.
  Secret creation, deployment and live ABRP acceptance remain open.
- [DISPLAY-VEHICLE-12V-001 — tyre pressure and 12-V board-network display
  pages](DISPLAY-VEHICLE-12V-001.md) now has its additive encrypted BLE record,
  locally assigned BM2/BM6 source, four assigned TPMS wheel slots, Display,
  AWS/local-MQTT publication, portal settings and a daily email-only alarm pilot.
  Fresh mounted-wheel presentation, portal deployment and drive/accuracy
  acceptance remain open.
- [DISPLAY-SPEED-001 — manual speed warning on the 1.85-inch touch display](DISPLAY-SPEED-001.md)
- [DISPLAY-BLE-OTA-001 — display-initiated local update over bonded BLE](DISPLAY-BLE-OTA-001.md)
- [DISPLAY-S3-LONG-001 — LILYGO T-Display-S3 Long PROD REV01](DISPLAY-S3-LONG-001.md)
- [DISPLAY-S3-LONG-002 — adaptive home presentation, PROD REV02](DISPLAY-S3-LONG-002.md)
- [DISPLAY-POSITION-001 — position and elevation on MOT Display](DISPLAY-POSITION-001.md)
- [OFFLINE-ACT-001 — offline charging and driving reconciliation](OFFLINE-ACT-001.md)
- [AWS-MQTT-001 — authorized AWS snapshot to private MQTT bridge](AWS-MQTT-001.md)
- [TEL-ENV-001 — bundled AWS telemetry state](TEL-ENV-001.md)
- [DASH-LITE-001 — MOT Lite Dashboard](DASH-LITE-001.md)
- [MOT-LITE-12V-001 — 12-V-Bordnetzspannung und Unterspannungswarnung](MOT-LITE-12V-001.md)
- [MOT-LITE-WICAN-001 — MOT Lite for original WiCAN](MOT-LITE-WICAN-001.md)
- [CHG-BAL-001 — kumulierte Ladebilanz zwischen Fahrten](CHG-BAL-001.md)
- [CHG-DASH-001 — letzte Ladeenergie im Haupt- und Fahrdashboard](CHG-DASH-001.md)
- [CHG-COV-001 — transparent charging energy and data coverage](CHG-COV-001.md)

## Proposed additive work

- [DISPLAY-RANGE-001 — vehicle-owned learned range on MOT Display](DISPLAY-RANGE-001.md)
- [CHG-SUM-001 — email-only charging summary](CHG-SUM-001.md)
- [WEBFLASH-001 — controlled portal Web Flasher](WEBFLASH-001.md)
- [RNG-SET-001 — personal range settings](RNG-SET-001.md)
- [OPS-001 — Lambda capacity and portal resilience](OPS-001.md)
- [SMS-001 — controlled SMS notification pilot](SMS-001.md)
- [SES-001 — Cognito domain email delivery](SES-001.md)
- [C6-ENV-001 — unified C6 build environments](C6-ENV-001.md)
- [HIS-001 — bounded telemetry history pilot](HIS-001.md)
- [HIS-BIN-001 — combined binary charging History](HIS-BIN-001.md)
- [HIS-SIGN-001 — signed net-power History presentation](HIS-SIGN-001.md)
- [JNY-001 — journey summary and energy email pilot](JNY-001.md)
- [SPR-0005 — ESP32-WROOM beta readiness and portal onboarding](SPR-0005.md)
- [ONB-001.B — Controlled User and Device Onboarding](ONB-001-B.md)
- [LG-CAN2-001 — LilyGO mobile dual-CAN pilot](LG-CAN2-001.md)
- [LG-S3-001 — T-SIM7670G-S3 firmware pilot](LG-S3-001.md)

## Current work

- [NAV-STATE-001 — Gemeinsamer Portalzustand](NAV-STATE-001.md) synchronizes the
  authorized vehicle across Dashboard/Fahrt and MOT Lite/Fahrt and restores only
  the last of those four screens once per new browser session.
- [DASH-LAYOUT-001 — Persönliche Dashboard-Anordnung](DASH-LAYOUT-001.md) adds a
  browser-local, user-scoped SortableJS edit mode with separate desktop/mobile
  orders, reset/cancel and no resizing.

- [JNY-REGEN-PEAK-001 — Rekuperationsleistung pro Fahrt und Fahrzeug](JNY-REGEN-PEAK-001.md)
  adds a charging-excluded peak to the existing C6 journey checkpoint, offline
  journal and Notification session. Each qualified journey retains its peak and
  the bounded session keeps the vehicle maximum without a new table or power
  time series. The narrow code-only backend deployment is healthy with immutable
  rollback versions. Existing firmware now produces explicitly labelled
  AWS-observed peaks; an optional local firmware counter takes priority for
  higher resolution and offline coverage. The first maintainer-hosted portal
  upload and source-label follow-up were both verified byte-for-byte. Physical
  data acceptance remains open.
- [FLEET-STAT-001 — dauerhafte anonymisierte Nutzungsstatistik](FLEET-STAT-001.md)
  extends the existing monthly fleet aggregate with fixed journey distributions,
  short-lived pseudonymous vehicle-day totals, bounded quartiles and explicit
  energy/altitude coverage. Repository implementation is a candidate; deployment
  and the first monthly close remain open.
- [NTF-EMAIL-002 — Account-isolierte E-Mail-Bestätigung](NTF-EMAIL-002.md)
  makes confirmation specific to account plus notification address, reuses it
  across that account's vehicles and uses account-isolated SNS topics for new
  address confirmations without cross-account endpoint lookup.
- [JNY-OFFLINE-001 — Offline-Fahrtenjournal und nachträgliche Verarbeitung](JNY-OFFLINE-001.md)
  adds a separate bounded C6 journey journal and an idempotent AWS replay path
  for delayed journey email, daily corrections, dashboards and statistics. The
  existing cache flag controls both local journals; rollout follows firmware
  distribution and AWS has one global, default-off kill switch rather than a
  vehicle allowlist.
- [DRV-WAKE-001 — Bildschirm im Fahrt-Screen aktiv halten](DRV-WAKE-001.md)
  adds a localized, resilient Screen Wake Lock control only to the dedicated
  journey view.
- [GPS-ALT-001 — GNSS altitude telemetry](GPS-ALT-001.md) adds the raw
  `location/altitude_m` topic to the C6 and maintained LilyGO publishers. Builds
  and physical C6 publication through AWS and secure local MQTT pass; the
  firmware telemetry sprint is complete. WROOM is excluded by its already
  exceeded 4 MB OTA-slot budget.
- [JNY-ALT-001 — Höhenmeter in Fahrten und Zusammenfassungen](JNY-ALT-001.md)
  derives noise-bounded ascent/descent for journey and daily emails and adds one
  compact line to the current/last-journey screen. Backend deployment, smoke
  checks and hosted portal acceptance pass; the sprint is complete.
- [CHG-MAIL-001 — Ruhige Ladezusammenfassung bei oberen Nachladungen](CHG-MAIL-001.md)
  suppresses only the individual email for minimal high-SOC top-ups while
  retaining the event for daily summaries and dashboard charge accounting.
- [VEH-TRIP-001 — Tripwerte seit letzter Ladung](VEH-TRIP-001.md) fills the
  existing Vehicle-card Trip, consumption and driving-time fields from one
  consistent post-charge period. Repository implementation, isolated backend
  deployment and hosted multi-journey acceptance are complete, including the
  whole-kilometre presentation follow-up.
- [FLEET-EFF-001 - anonymized long-term fleet efficiency](FLEET-EFF-001.md)
  preserves monthly distance and net-energy evidence beyond the 31-day event
  TTL. It adds declared vehicle battery capacity with conservative plausibility
  states, excludes uncertain capacity from SOC comparisons, counts each logical
  journey once and requires a versioned data-use decision before production
  onboarding. The current event backfill is time-critical before mid-September.
- [MQTT-001 — secure local MQTT integration](MQTT-001.md) defines the
  mandatory TLS, broker authentication, credential lifecycle, publish-only ACL,
  local owner opt-in for location, ioBroker-first acceptance and Home Assistant
  schema compatibility. C6 N16 is first; the shared 16 MB LilyGO/mobile-network
  extension is parked pending the final hardware decision. The first C6
  repository slice is build-qualified; physical broker/ioBroker acceptance is
  open.

## Completed predecessors

- [DISPLAY-DEMO-001](DISPLAY-DEMO-001.md) provides the independent two-S3-CAM
  exhibition environment. A full power-off/on test restored three displays on
  one hub and the S3 Long on the second hub; all four maintained variants ran
  the endless local demo without a productive adapter or cloud service.

- [DISPLAY-WEBFLASH-001](DISPLAY-WEBFLASH-001.md) provides the accepted,
  target-bound factory-install and marker-gated application-update paths for the
  Waveshare ESP32-C6-LCD-1.28-B MOT Display. Both private catalogs serve
  `MOT-DISPLAY-1.2.0-RC6`; browser and physical acceptance pass.

- [UNIT-UK-001](UNIT-UK-001.md) adds an independent per-user/per-vehicle
  metric/UK preference while keeping firmware, AWS telemetry and statistics
  canonical metric. Dashboard, Fahrt, speed History and journey/daily emails
  convert only at presentation time; repository tests, rollback-protected AWS
  deployment and hosted acceptance passed on 2026-09-29.

- [DASH-SCROLL-001](DASH-SCROLL-001.md) makes the sticky desktop sidebar an
  independent scroll region so Safari can reach Administration and the lower
  information block in short viewports; hosted desktop and smartphone
  acceptance passed on 2026-09-28.
- [DRV-CHG-001](DRV-CHG-001.md) adds journey distance, current odometer,
  backend-derived average consumption and conservative SOC projections from the
  latest qualified charging completion; hosted production road acceptance
  passed on 2026-09-22.
- [HIS-HOVER-001](HIS-HOVER-001.md) adds synchronized mouse/trackpad tooltips
  across all four History diagrams; hosted production desktop acceptance passed
  on 2026-09-21 without changing touch behavior or backend data.
- [HIS-HOVER-002](HIS-HOVER-002.md) prevents synchronized History tooltips from
  carrying nearest or previous values into intervals without a real measurement;
  repository validation and hosted desktop acceptance passed on 2026-11-06.
- [USB-DIAG-001](USB-DIAG-001.md) provides an independent expiring grant and a
  strictly filtered, read-only USB status log; AWS deployment and hosted
  acceptance with two users passed on 2026-09-17.
- [NTF-I18N-001](NTF-I18N-001.md) adds an independent per-user/vehicle
  DE/EN/FR/IT preference for MOT email and SMS; German compatibility fallback,
  isolated AWS deployment, hosted persistence and productive account updates
  passed technical acceptance on 2026-09-11.
- [DRV-001](DRV-001.md) delivers the authenticated smartphone-first live and
  retained-last-journey view; backend deployment, active/completed transition,
  reload continuity and productive browser acceptance passed on 2026-09-10.
- [DRV-THEME-001](DRV-THEME-001.md) adds a persisted page-local light theme to
  the smartphone journey view; multilingual controls, chart recolouring and
  hosted smartphone acceptance passed on 2026-09-25.
- [ADM-GRANT-001](ADM-GRANT-001.md) provides the administrator-only active
  WebFlash/password-recovery inventory; portal and AWS backend acceptance passed
  on 2026-09-09.
- [ADP-INF-001](ADP-INF-001.md) adds read-only adapter identity and configuration
  to Settings; desktop and smartphone layouts plus the older-firmware fallback
  passed hosted acceptance on 2026-09-07.
- [DAY-SUM-001](DAY-SUM-001.md) delivers an optional Zurich-calendar-day journey
  and charging email; overnight Scheduler delivery and report totals passed live
  acceptance on 2026-09-04.
- [DBG-001](DBG-001.md) delivered the bounded fail-closed raw telemetry capture,
  export tooling and REV15 SOC diagnostic evidence; future bounded investigations
  reuse the operational capability without reopening the sprint.
- [SET-UX-001](SET-UX-001.md) moved all personal range and notification controls
  to a dedicated authenticated, vehicle-specific page; hosted `motbeta`
  desktop/smartphone acceptance and persistence passed on 2026-09-03.
- [ADM-UX-001](ADM-UX-001.md) moved beta-onboarding and Web-Flasher grant
  controls to a dedicated authorization-gated page; hosted desktop/smartphone,
  three-language, administrator and standard-user acceptance passed on
  2026-09-03.
- [OTA-HW-001](OTA-HW-001.md) added the REV13 pre-write chip/flash OTA guard;
  matching N16 OTA and deliberate XIAO/LilyGO rejection passed physically.
- [ONB-UX-001](ONB-UX-001.md) completed the guided C6 local onboarding flow,
  physical factory-first-run acceptance and configuration-preserving rollout to
  B021, B023 and B024 on 2026-08-25.
- [PWR-FRESH-001](PWR-FRESH-001.md) marks stale charging/power overview values
  and net-power History measurements without hiding retained data; hosted desktop
  and smartphone acceptance passed on 2026-08-24.
- [NTF-002](NTF-002.md) completed the qualified charging-stop email path with
  independent per-vehicle SOC target, durable 45+60-second validation and
  physical `pioneer` acceptance on 2026-08-24; SMS remains deferred.
- [CACHE-001](CACHE-001.md) delivered the optional bounded SOC/Speed offline
  cache, isolated and production Backfill paths, physical N16 power/replay
  acceptance and GPS-derived UTC cold-start proof on 2026-08-21; the dedicated
  B025 AWS test resources were retired on 2026-08-26 after evidence capture.
- [DEMO-001](DEMO-001.md) deployed the isolated frozen demo dataset, enforced
  server-side read-only notification and onboarding boundaries, and passed hosted
  acceptance on 2026-08-20.
- [NTF-FIX-001](NTF-FIX-001.md) reconciled stale stored email-confirmation state
  with authoritative SNS subscription state and passed hosted portal acceptance
  on 2026-08-20.
- [AUTH-PERSIST-001](AUTH-PERSIST-001.md) completed the optional bounded
  trusted-device portal login and passed hosted desktop/smartphone acceptance on
  2026-08-14 without changing the default session-only path.
- [C6-SVC-001](C6-SVC-001.md) completed shared ABRP and authenticated local
  onboarding parity on C6, accepted the N16-AWS hardware path and retained XIAO
  as an unflashed 4 MB compatibility build below the 85% OTA-slot gate.
- [WIFI-001](WIFI-001.md) completed preferred Home-WiFi, Mobile fallback,
  automatic Home return and protected-AP recovery on C6.
- [NTF-001](NTF-001.md) completed the bounded charging/SOC email notification
  and authenticated per-vehicle portal-settings pilot on 2026-08-08; SMS remains
  a deferred channel.
- [FW-SEC-001](FW-SEC-001.md) completed local administration hardening and
  physical WROOM/LilyGO validation on 2026-08-09.
- [C6-PH-001](C6-PH-001.md) completed N16 production hardening and XIAO
  compatibility validation on 2026-08-07.
- [C6-001](C6-001.md) closed the bounded N16 dual-CAN WiFi/AWS pilot
  qualification on 2026-08-06.
- [WEB-001](WEB-001.md) delivered the repository-owned public landing page and
  completed hosted desktop/smartphone acceptance on 2026-08-05.
- [WEB-002](WEB-002.md) refreshed the public product-family presentation for
  MOT Platform, MOT Lite, secure local MQTT and the local journey journal; hosted
  desktop/smartphone acceptance completed on 2026-09-24.
- REL-001 established and validated the accepted portal pilot baseline now carried
  by `v1.0.0-rc.1`.
- DOC-001 established the source-based documentation baseline.

Completed delivery records are available through Git history rather than retained
as parallel status documents in the working tree.

## Parked work

- [FW-CHECK-001](FW-CHECK-001.md) is retained as the superseded informational
  precursor absorbed into active WEBFLASH-001.
- [LTE-001](LTE-001.md) retains the functionally validated LilyGO A7670 baseline;
  extended production qualification is parked while feature work focuses on C6.
