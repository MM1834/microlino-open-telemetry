# Dashboard Overview

![Desktop Home](../assets/images/dashboard/desktop-home.png)

The dashboard provides current and live telemetry through the configured provider.
German remains the project language and the portal's default and fallback. A
persisted dashboard selector additionally supports English, French and Italian. It applies
to static content, runtime status and error messages, accessibility labels,
locale-sensitive dates and History chart annotations. The local firmware wizard
is a separate surface and remains English-only.

The main dashboard reads the optional `portal-notice.json` from its own
static hosting directory, independently of the AWS vehicle-data API. Publish
the JSON alongside `index.html` and provide a title and message per supported
language, with German as the fallback. Set `active` to `false` when the
incident or announcement ends. A page reload fetches the current notice.

The authenticated Settings page also stores an independent unit system for each
user/vehicle assignment. `metric` is the compatibility default when the setting
is absent or invalid. The optional UK presentation uses miles, mph and mi/kWh on
the main dashboard, Fahrt, speed History and journey/daily email summaries.
Firmware, CAN values, backend telemetry, range forecasting and fleet statistics
remain canonical in kilometres, km/h and kWh/100 km. The configured full-range
value is converted back to kilometres before persistence. Because mi/kWh is the
reciprocal efficiency representation, personal and community values are each
converted before their displayed difference is calculated. This setting is
independent of the portal and notification language.

The four operational portal screens (main Dashboard, Fahrt, MOT Lite and MOT
Lite Fahrt) share one browser-local last-vehicle preference scoped by Cognito
subject. Navigation also carries the selected vehicle explicitly, while every
target still validates it against the current server-authorized list. The main
entry can resume the last of those four screens once per new browser session;
Settings and Administration are never automatic resume targets.

Each operational screen offers an explicit layout edit mode. SortableJS remains
inactive during normal use, so touch scrolling and card controls keep their
existing behavior. Saved orders are versioned, browser-local and separate for
desktop and mobile. Existing semantic groups remain intact, cards cannot be
resized, and reset restores the canonical order.

On desktop widths the sticky left navigation is its own viewport-bounded vertical
scroll region. Brand, navigation entries and the lower connection/information
card retain their natural height, so short Safari windows can reach Settings,
Administration and the complete information card without moving the dashboard
content. Mobile layouts continue to use their existing navigation instead.

The integrated **MOT Lite** page is a deliberately bounded view for the original
WiCAN firmware line. It presents the REV11 Standard-CAN decoder/cloud contract:
decoder-specific SOC, pack voltage/current/power, vehicle power and flow,
provisional cell extrema, plugged/charging state, adapter reachability and the
six retained adapter-information fields. It does not infer speed, range,
location, journey data or temperature values that the WiCAN decoder does not
provide. The page reuses the existing authentication, vehicle selector and four-
language catalog; independent MOT Lite settings or product navigation remain
future work.

The detail page links to a separate **MOT Lite Fahrt** view. On a smartphone its
first viewport prioritizes live vehicle power/flow, Standard-CAN SOC,
plug/charge state, pack voltage/current and connection freshness. It shares the
main journey view's explicit Screen Wake Lock control and does not add unsupported
speed, journey or range calculations. The later 12-V board-network measurement
is intentionally not part of this view. MOT-LITE-12V-001 instead plans the
newest valid `system/supply_voltage` value on a dedicated responsive
**12-V-Bordnetz** panel with the GEL warning/alarm ranges. The adjacent
**Fahrzeug-Information** panel presents all four tyre positions from fresh,
locally assigned sensors. Values at or below `1.70 bar` are red, `1.71–2.00 bar`
is normal and values above `2.00 bar` use a restrained amber warning. Missing or
stale wheel values remain unavailable. Qualified
`system/supply_undervoltage` and `system/supply_overvoltage` states are red;
near-limit voltage is amber. Missing topics preserve the existing `--` behavior
for older adapters. Both panels are part of the general authenticated dashboard,
use the optional adapter sources and are deliberately absent from Fahrt and MOT
Lite Fahrt.

The overview adds a compact vehicle-access row below the four primary metrics.
It shows the electronically reported central-lock state from Display-CAN frame
`0x601`. A confirmed locked state is green; an electronically unlocked vehicle
at standstill is amber. While plugged in or charging, the row deliberately says
that the lock state is not confirmed: field testing showed that the reported
byte can remain at its previous value throughout charging and after unplugging
until another electronic lock/unlock action. Mechanical key operation is not
represented reliably and the UI therefore never describes this signal as proof
that the vehicle is physically secured. The journey view mirrors the result in
a small header chip rather than adding another card.

The main-page grid also includes a responsive **Software-Versionen** card for
the passively received VCU, IPC and BDU software versions. Desktop shows the
three values side by side; smartphone widths stack them for legibility. Missing
topics remain `--`, and changing vehicles clears all three values before the new
snapshot arrives.

For N16 journeys using the firmware counter, the Fahrt distance card also shows
the recuperation power peak of the current or last completed journey and the
highest retained peak for that vehicle. Both are expressed in kW and remain `--`
for older firmware or journeys without fresh peak evidence. The peak is captured
only while moving outside charging; the portal does not derive it from its
sampled chart points.

Existing firmware is supported through an `AWS sample` source: Notification
retains the greatest qualifying BMS power sample it actually receives during
the journey. A fresh local firmware counter takes precedence and is labelled
`measured locally`. The source distinction is retained for the vehicle maximum;
an AWS sample is not presented as an unsampled CAN-level peak.

The main dashboard treats Display-CAN `display/soc` as the canonical vehicle
SOC whenever it is available. Optional Pioneer V1 `bms/soc_display` and V2
`bms/standard_soc` values remain fallback sources only; a newer timestamp cannot
override Display-CAN. This protects older Pioneer V1 firmware whose unrelated
Standard-CAN byte can remain near 100 percent. The dedicated MOT Lite pages
continue to select their decoder-specific BMS SOC because that hardware has no
Display-CAN source.

The Microlino/OBD2 connection indicator separates adapter connectivity from
vehicle telemetry freshness. A fresh adapter heartbeat without fresh CAN-backed
display telemetry is shown in amber as **Adapter connected**. Fresh SOC, speed or
odometer telemetry changes the indicator to green as **Sending data**. When the
adapter heartbeat is no longer fresh, the indicator is red/offline. This prevents
a powered and cloud-connected adapter that is not attached to a vehicle from
appearing faulty while preserving a clear distinction from real vehicle data.

The portal uses one freshness presentation across the main Dashboard, Fahrt,
MOT Lite, MOT Lite Fahrt and the speed/power History statuses. Its form is
`Stand: <time> · current|stale` in the selected language. Ages below 24 hours
are relative (seconds, minutes or hours); from 24 hours onward the portal shows
the locale-specific date and time. Missing timestamps are `Stand: unknown`.
Existing per-signal freshness thresholds remain unchanged.
The 12-V board-network card applies a dedicated one-hour boundary to the latest
plausible measurement. Up to one hour it shows a relative `Stand: ... · aktuell`
label. After one hour it retains the last voltage for diagnostic context and
switches to the locale-specific full date and time plus `veraltet`; an explicit
invalid measurement remains unavailable. When the monitor reports a source age,
that age is subtracted from the cloud receipt timestamp so the label describes
the measurement rather than merely the latest publication.
The adaptive charging/power overview card evaluates the authoritative timestamp
of the topics used by its current mode. After the existing 120-second freshness
boundary, the retained charging or power presentation is dimmed and annotated
with the shared stale status; a fresh update clears the marker. The net-power
History card uses the same wording. Its timestamp is derived from the last real
power sample rather than synthetic zeroes used only to close inactive chart gaps.
For the AWS backend it renders authorized SOC, Speed, signed-power, charging and
plugged history for 24 hours, 7 days and 30 days. Speed and power gaps are closed
at zero in the chart rather than linearly interpolated across missing reception.
The optional 12-V BatMon history uses one decimal place on its voltage axis so
that normal battery-voltage changes remain visible. This presentation was
accepted on both smartphone and desktop on 2026-10-27.
Legacy MQTT retains browser-local history as a fallback.
AWS History is loaded on entry, range selection and actual vehicle changes rather
than on the five-second live-state poll. Concurrent same-range requests are
coalesced, stale responses are ignored, and a transient API failure leaves the
last successfully rendered charts visible with a warning.
The History toolbar also provides an explicit **Aktualisieren** action that
reloads the currently selected 24-hour, 7-day or 30-day range without changing
that selection.
The one-hour 12-V freshness presentation and explicit History refresh were
uploaded and accepted in the hosted portal on 2026-11-06.
On mouse/trackpad devices, hovering over any History chart selects one shared
timestamp across SoC, speed, net power and charging/cable. Each available chart
shows a synchronized guide line and a compact timestamp/value tooltip; binary
signals are labelled `Ein` or `Aus`. The interaction is disabled for touch-only
input and does not change the smartphone presentation. A tooltip value is only
eligible when that signal has a real measurement in the selected History bucket
(5 minutes for 24 hours, 30 minutes for 7 days and 2 hours for 30 days). Missing
optional values such as internal SOC remain absent instead of carrying the last
known or nearest value into an empty interval. The shared hover timestamp snaps
to the nearest real point of the chart currently under the pointer. Its primary
value therefore remains visible, while only missing secondary rows are omitted.

The overview range card uses an automatic personal forecast when the backend has
enough valid distance/SOC evidence. The vehicle card explains the basis as driven
kilometres and journey count and retains the fixed `SOC × configured 100% range`
result as a comparison. Before valid history exists, the fixed value remains the
only displayed forecast. The leading overview card presents that same forecast
as two compact remaining-distance values: first to the configured SOC reserve,
then to zero SOC. Both values share the same learned or fixed calculation basis,
so a configured 15-percent reserve is shown unambiguously as, for example,
`18 km / 33 km` with `bis 15 % / bis 0 %` labels. Both `/dashboard/` and
`/motbeta/` consume this shared portal source.

The dedicated journey page additionally shows the current or retained-last
journey distance and the newest real odometer. Its separate `Seit letzter Ladung`
card uses the SOC and odometer retained when the last qualified charging session
ended. Between the observed distance and the SOC-based projections it shows the
backend-derived average net consumption in kWh/100 km; missing or implausible
evidence stays unavailable. The same card also shows the measured energy of that completed charge,
its power-data coverage and the separate SOC estimate when available. Coverage
below 95 percent labels the measured value as a minimum, matching the charging
email. It displays observed distance and SOC development immediately but only
projects range to zero and the configured reserve after at least 5 km and 5 SOC
percentage points. Missing or inconsistent values remain unavailable rather than
being inferred. This short-window observation is deliberately separate from the
long-term personal range forecast.

On smartphone widths the journey header includes a compact sun/moon control for
a page-local high-contrast light theme. The browser retains the choice locally;
it affects only the journey page and redraws the canvas chart with matching
colours. The light background improves daytime readability without changing the
main dashboard theme.

When filtered GNSS altitude evidence exists, the same current/last-journey
distance card adds one secondary `Höhenmeter: +… / -… m` line. It is omitted as
unavailable for older firmware or insufficient samples. The values come from the
backend journey accumulator rather than directly summing noisy raw GPS samples.

The live `location/altitude_m` value is also shown beside the location heading
on the main dashboard and in the already reserved status line of the journey
power card. This adds no card height. Older firmware remains compatible and is
shown as unavailable until it publishes altitude. Once altitude telemetry is
older than the existing two-minute location freshness boundary, both views label
the retained value as `Letzte Höhe` rather than presenting it as current.

The main dashboard's charging card uses that same protected last-charge record in
its existing energy field. It shows measured energy, marks incomplete coverage as
`mind.`, and adds the optional SOC estimate, coverage and completion time as
secondary text. It refreshes once per minute and clears the previous value before
a vehicle change. This is completed standard notification telemetry, not live
energy metering and not diagnostic-history data.

CHG-BAL-001 evolves that record into a dashboard-only balance between drives.
Individual charging-summary emails remain bounded per qualified session, while
the display aggregates repeated charges, top-ups and measurable discharge until
real movement. It shows gross charged energy as the primary value and adds net
battery input, discharge, SOC progression, session count, coverage and open/final
state when available. Legacy single-session records retain their previous shape.

The Vehicle card also contains an authenticated previous-month efficiency
comparison. It shows the selected vehicle's stored net kWh/100 km beside the
anonymous community value after subtracting that vehicle's contribution. A `+`
means at least five percent lower consumption, `=` is the five-percent neutral
band and `-` means at least five percent higher consumption. The result is hidden
behind an insufficient-data state unless at least three other vehicles, ten
journeys and 100 km remain. SOC and battery capacity are never part of this API
or card. German, English, French and Italian wording is included. Hosted desktop
and smartphone acceptance passed on 2026-09-10, including coexistence with the
separate DRV-001 live-journey page.

The three compact Vehicle-card values use a separate short-term period beginning
at the latest qualified charging completion. `Trip` is the real odometer delta,
`Verbrauch` is accumulated net traction energy per 100 km, and `Fahrzeit` sums
the finalized journey durations. The protected current-journey response adds the
active journey provisionally without persisting or double-counting it. A newer
charge reference immediately invalidates older totals; legacy records remain
unavailable until later charge-and-drive evidence exists. Dashboard kilometre
values are rounded to whole kilometres because the retained display odometer
does not provide reliable 100 m resolution; calculations and qualification
retain their available internal precision.

The authenticated Settings page ends with a read-only `MOT Adapter
Informationen` block for the selected vehicle. It obtains DeviceId, Board,
firmware version, CAN1/CAN2 decoder profile keys and the adapter's local IP
address from the existing authorized snapshot. Missing retained topics from
older firmware show `--`; REV18 publishes Board as `system/board`. Changing the
Settings vehicle reloads both preferences and adapter information without
starting live polling or a WebSocket.

The backend derives the forecast from at most the ten newest valid journeys in
the last 30 days and stops adding older journeys after about 150 km. Charging,
odometer resets, implausible efficiency and very small segments are excluded.
Up to 100 km and 20 consumed SOC percentage points, the historical kilometres per
SOC point are progressively blended with the user's configured full-range basis;
beyond both evidence thresholds the personal value is used without baseline
weighting. The authenticated per-user/per-vehicle settings default to 140 km at
100% SOC and 0% reserve. A non-zero reserve is subtracted from current SOC for
both the fixed comparison and personal forecast, so the displayed usable range
reaches zero at the chosen reserve and is labelled `bis N%`.

The repository portal also renders the Standard-CAN BMS topics
`bms/pack_voltage`, `bms/pack_current`, `bms/pack_power_w` and the provisional
`bms/cell_min_mv`, `bms/cell_max_mv` and `bms/cell_delta_mv` values. The generic
AWS state and WebSocket path requires no schema deployment for these live fields.
This repository support does not mean the updated static portal package has been
uploaded to the hosted site. The portal labels the two `0x4AD` values as
cell-voltage candidates because their status as true pack-wide extrema is not yet
independently confirmed.

Following the controlled Pioneer road test, the portal also understands
`bms/vehicle_power_w`, `bms/is_regenerating` and `bms/is_discharging`. The battery
card uses consumption-positive vehicle power while raw pack power retains the
battery convention (positive into the pack). This prevents charging and
regeneration from being displayed with the traction sign.

On smartphone layouts, the leading charging card becomes a driving energy card
above 1 km/h. It then shows the same `Verbrauch`, `Rekuperation` or `Bereit`
power-flow state and vehicle-power magnitude as the battery detail card. At
standstill it continues to show `Nicht am Laden`, `Eingesteckt` or `Lädt`; desktop
layouts retain the charging card at all speeds.

The smartphone energy card adds a five-pixel live-power bar without increasing
the card height. Consumption uses a 0–20 kW scale with green through 3 kW, amber
through 10 kW and red above 10 kW. Regeneration also uses 0–20 kW, progressing
from light green through 5 kW to green through 10 kW and dark green above it.
Charging uses a finer 0–3.5 kW scale with light green through 1.6 kW, green through
2.4 kW and dark green above it. The bar appears only while charging or moving;
the numeric value and flow label remain the authoritative reading.

The live battery card presents charging power as a positive magnitude and changes
its label to `Ladeleistung` while charging. History uses a vehicle-facing signed
display: consumption is negative, while charging and regeneration are positive.
The chart uses a symmetric Y-axis and emphasized zero line and labels the newest
point with its power-flow direction. Consumption and regeneration within one
aggregation interval can partly cancel. The underlying signed vehicle-power topic
and stored History value remain positive for vehicle consumption and negative for
energy entering the battery; only the portal representation is inverted. Existing
records require no migration. The Speed chart marks its newest
measurement as not current after the expected sampling interval; this can mean
either standstill suppression or an offline device and is not by itself a
connectivity diagnosis.

Charging and plugged History share one binary chart. Charging is a solid purple
step line and cable connection a dashed pink step line. Each reported state is
held horizontally until its next reported state and changes only through a
vertical edge at that timestamp. Missing samples therefore never create a
misleading diagonal transition, and the two independently reported values remain
visible when they overlap.

On desktop, Battery and Vehicle use equal 180-pixel central instruments. Battery
places voltage, current, vehicle/charging power and power flow in a bounded 2×2
grid below its SoC ring, matching the Vehicle speedometer-plus-summary hierarchy
and preventing either instrument from crossing its card boundary. Smartphone
detail-card layout is unchanged by this desktop-only rule.

## Main views
- Home
- MOT Lite
- Battery
- Vehicle
- Charging
- Temperatures
- Cells
- Location

On touch-oriented input devices (`pointer: coarse` or `hover: none`), the
embedded OpenStreetMap is non-interactive by default so vertical gestures
continue scrolling the dashboard. This is independent of the responsive layout
and therefore also covers tablets such as an iPad that render the desktop view.
The explicit `Karte bedienen` control enables map pan and zoom; the same control
switches back to page scrolling, and touching outside the map also leaves
interaction mode. Mouse/trackpad interaction remains immediate at every viewport
width, while the external OpenStreetMap link is always available.

## Administration

Privileged beta-onboarding claim issuance and Web-Flasher grant/revoke controls
live on the separate `/dashboard/administration/` page. The Administration page
also contains separate read-only inventories of currently
valid WebFlash and password-recovery grants. The server filters expiry and exact
release compatibility, resolves user email through Cognito and returns the list
only to `mot-beta-admins`; it refreshes after every grant or revoke operation.
The dashboard exposes its Administration navigation entry only when the restored Cognito access token
contains `mot-beta-admins`; the destination keeps all forms hidden until it has
independently checked the same claim. Signed-out and non-administrator users see
no privileged controls. The onboarding and firmware APIs remain the authoritative
server-side authorization boundary.

USB-DIAG-001 extends the same Administration surface with a third, independent
active-grant inventory and grant/revoke form. An authorized user receives a
read-only USB diagnosis card in the main dashboard. WebFlash initial installation
and USB updates are on the Software-Updates page, independently of Remote-OTA
eligibility. The USB diagnosis card issues only existing status
commands and renders an explicit allowlist of WiFi, AWS, profile and offline-cache
lines. The serial content never leaves the browser; the backend audits only the
grant lifecycle and operation outcome.

## Settings

Personal, vehicle-specific range and notification controls live on the dedicated
authenticated `/dashboard/settings/` page. It lists only the signed-in user's
assigned vehicles and scopes each preference read and write to the selected
vehicle. The page does not start telemetry polling or a WebSocket connection.
The main dashboard retains only a background preference read for full-range and
SOC-reserve values because those two settings directly affect its range forecast.

## Journey screen wake lock

The dedicated journey screen requests the browser's standard Screen Wake Lock
while it is visible. Its compact localized header control shows whether the
screen is being kept awake and permits release or retry. The request is repeated
after returning from a hidden tab and released on page exit. Unsupported or
policy-rejected browsers continue without this convenience; no wake lock is
requested by the main dashboard.

## Journey email preference

The optional daily summary is independent from individual journey and charging
emails. It totals completed events for the preceding `Europe/Zurich` calendar day,
waits hourly for an active session until 08:05 and sends no email on an empty day.
Sessions ending after midnight belong to their completion day rather than being
split at midnight.

The notification settings include a separate, default-off opt-in for qualifying
journey summaries. It reuses the configured email channel and cannot be enabled
without that channel. The repository UI describes delivery for qualifying
journeys and notes that each email identifies either `Telemetrie-Schätzung` or
`Firmware-Zähler` as its energy source. Existing devices use the estimate path;
future firmware counters can take priority without changing the preference.

The same vehicle-scoped Settings page exposes the controlled tyre-pressure
notification options independently from the local wheel assignments. The
adapter owns discovery and front-left/front-right/rear-left/rear-right mapping;
the portal owns channel opt-in and alarm delivery. The current daily email pilot
records at most one fresh red-pressure observation per user, vehicle and
Europe/Zurich day. Tyre-pressure SMS remains a separate, default-off option and
is not implied by an assigned sensor or by an enabled email channel.

Journey completion normally follows ten minutes of stable standstill. For the
accepted Pioneer Standard-CAN decoder, a confirmed plug or charging signal is a
hard boundary that immediately seals the preceding drive; later legacy speed
noise cannot reopen it. The latest per-vehicle completion decision and exclusion
reason remain in backend diagnostics after active journey state is cleared.

If coverage disappears before the final speed or charging signal reaches AWS,
the backend finalizes the journey after 30 minutes without relevant telemetry.
It uses the last received signal as the endpoint and labels the email as a
telemetry timeout, so unobserved distance inside a garage is not presented as
measured journey data.

## SMS destination preference

The repository portal supports a controlled Swiss and German SMS destination lifecycle. A
user enters a `+41` or `+49` mobile number for the selected vehicle, requests and confirms
the AWS verification code, and can enable SMS only after a separate administrator
approval matches that user, vehicle and number. The same verified number may be
associated with several vehicles or users; verification is shared by number,
while approval and opt-in remain separate for every user–vehicle association.
The portal never lists the other associations.

Changing the number disables SMS until the new exact destination is verified and
approved. Portal state is not a delivery authorization: the backend dispatcher
must still enforce every SMS-001 spend, alarm, sender, country, rate and kill
switch at send time. The portal implementation is not yet evidence of hosted or
handset acceptance.

The verification-code input is shown only after the user requests a code and
while that verification remains pending. A confirmed number therefore presents
only its verification/approval state and vehicle-specific SMS opt-in. The save
path captures the opt-in before switching the form into its busy presentation so
that stale status cannot clear the selected checkbox.

## Charging-stop session boundary

Charging-stop notification is intentionally limited to one event per continuous
plugged session. Unplugging and plugging in again starts a new session. Merely
resuming charging while the vehicle remains connected does not reset the
idempotency boundary.

This avoids repeated warnings when a Microlino remains connected for hours or
days and intermittently tops up. The same rule covers external control such as
solar zero-export operation, load management or a manual pause: the first
qualified stop may notify, while later stop/resume cycles in the same plugged
session remain suppressed. SOC-target notification remains an independent event.
