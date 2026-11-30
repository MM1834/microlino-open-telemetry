# Local devices

> **Status:** 12-V lifecycle accepted; TPMS provisioning, persistence and assigned-value publication active on B.025; browser mutation acceptance open
>
> **Audience:** Pilot user, support and firmware developer

The authenticated adapter WebUI owns local BLE-device assignment. MOT Cloud and
the portal are not required and cannot silently change an assignment.

## 12-V battery monitor

Open **Local devices**, close the BM2/BM6 smartphone application and start the
two-minute search window. The page lists only nearby advertisements with the
known FFF0 service or a BM/battery-monitor family name. Selecting a candidate
stores its normalized BLE address and detected `bm2` or `bm6` protocol in the
adapter's NVS. Normal acquisition then accepts only that address and validates
the real FFF0/FFF4 service, notification payload and plausible values before any
measurement becomes available.

Unassigning the monitor stops its connection, removes the persisted identity
and invalidates live/history and alarm state. Searching alone never changes the
active assignment. Every mutating route requires the local administrator and
the established same-origin check.

B.025 uses a one-time REV47-to-REV48 migration default for the already accepted
AEG monitor. After that address has been written to NVS it is managed in exactly
the same way as every other local assignment. The universal production target
contains no preselected monitor.

## Shared slot model

The registry has five stable slots:

- 12-V board battery;
- tyre front left;
- tyre front right;
- tyre rear left;
- tyre rear right.

All five slots are now locally assignable in the B.025 TPMS candidate. The TPMS
page starts a bounded local search and lists only observations decoded as one of
the two physically confirmed protocols, `tpms-00ac` or `tpms-0100`. A candidate
can be assigned explicitly to front-left, front-right, rear-left or rear-right.
The adapter rejects candidates not seen in the active search and prevents one
identity from being assigned to more than one wheel.

Assignments persist in the existing NVS registry. Searching never changes an
assignment, and unassigning affects only the selected wheel slot. Every mutation
retains the existing local-administrator and same-origin checks. REV53 publishes
only fresh values whose normalized identity and protocol match one of these four
assignments. The snapshot is carried through the encrypted MOT Display record and
the existing AWS and local-MQTT tyre topics; values older than five minutes are
omitted.

The B.025 physical acceptance uses `5BF838` front-left, `5B1D12` front-right,
`5AAC6A` rear-left and second-family `010433` rear-right. All four assignments
survived an adapter restart and the REV53 installation. An explicitly started
pairing scan covers the two-minute window shown by the page. Normal acquisition
uses bounded 45-second windows and does not accumulate duplicate advertisements,
preventing the heap growth observed on a busy BLE channel. Display BLE advertising
resumes whenever a scan completes or is stopped.

## Display boundary

REV48 does not yet expose device administration to MOT Display. The existing
encrypted display records remain unchanged. A later display increment can add a
separate encrypted management characteristic and explicit service gesture over
the same five slots; it must not overload telemetry characteristics or permit a
normal page gesture to change an assignment.

## Portal and notification boundary

The Local devices page owns sensor identities and wheel placement. The MOT Portal
does not alter them. It consumes the resulting per-wheel pressure, validity,
stale and age fields and exposes separate user preferences for the TPMS email
and SMS channels. The current cloud pilot sends at most one daily email after a
fresh red observation at or below `1.70 bar`; SMS remains a separate explicit
opt-in and is disabled for the accepted pilot vehicle.
