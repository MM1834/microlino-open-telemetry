# DISPLAY-S3-LONG-002 — adaptive home presentation

**Status:** Released — PROD REV02 installed on Display 1 and Display 2

**Release:** `MOT-DISPLAY-S3-LONG-PROD-REV02`
**Released:** 2026-11-03

## Objective

Extend the accepted LILYGO T-Display-S3 Long product with a user-selectable
standard home presentation without changing its encrypted BLE adapter contract
or the charging and emergency-instrument behavior accepted in REV01.

## Released behavior

The display stores one of three local home modes:

- `MENU FIX` retains the Microlino-style menu permanently;
- `AUTO` replaces the menu after ten seconds with an extended driving panel;
- `FAHRT FIX` opens that extended driving panel immediately.

The extended panel shows range to zero percent, valid GNSS altitude, current
trip distance and duration, average consumption and peak recuperation. A first
touch reveals the menu without selecting a tile; the following touch may select
one. Charging always restores the charging-oriented menu presentation. Language
and units remain synchronized through the existing adapter contract, while the
home-mode choice remains local in display NVS.

## Release evidence

The canonical environment builds a 1,650,672-byte application image with
SHA-256 `bfdf17bd3e6647c2b225c28d1c949b4b2272ab2ad997ee0568c9a045d34ea321`.
The exact release image was written and hash-verified over USB on Display 2
(`A0:F2:62:E0:97:60`) and Display 1 (`A0:F2:62:E0:97:AC`). The same behavior
was physically accepted on Display 3 immediately before the production identity
was frozen.

Accuracy and transition behavior for the different live vehicle values remain
scheduled for the maintainer's next suitable drive. A target-specific WebFlash
entry and adapter-bundled BLE OTA image are deliberately deferred. They will not
be added as a follow-up to this release because display update delivery is being
consolidated in the separate `OTA über das MOT-Portal` work package. Existing
BLE-OTA components remain reusable implementation evidence, not a second update
path to complete here.
