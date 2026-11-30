# BLE protocol capture tools

`tpms_adv_capture.py` records BLE advertisements for initial TPMS protocol
qualification. It is scan-only: it does not connect to a sensor, subscribe to a
characteristic or write configuration.

## macOS setup

Create an isolated environment and install Bleak:

```sh
python3 -m venv .venv-tpms
.venv-tpms/bin/python -m pip install -r tools/ble/requirements-tpms-capture.txt
```

The terminal application may need Bluetooth permission under **System Settings →
Privacy & Security → Bluetooth**. macOS exposes a CoreBluetooth UUID in place of
the sensor's real BLE address; the capture therefore identifies the current test
sensors primarily through their three-byte printed IDs in manufacturer or service
data.

Run an initial two-minute discovery capture with all advertisements retained:

```sh
.venv-tpms/bin/python tools/ble/tpms_adv_capture.py \
  --ids 5B1D12 5BDF73 5AAC6A 5BF838 \
  --seconds 120 \
  --all \
  --output tpms-discovery.jsonl
```

After confirming that the IDs occur in the payload, omit `--all` for smaller
captures. Use a separate output file for each controlled condition, for example
`sensor-5B1D12-1.80bar.jsonl`. Keep only one sensor active during the first
pressure and temperature comparisons.

The scanner also retains and reports a `wicarlink-fbb0-candidate` when it sees
manufacturer ID `0x00AC` or advertised service `0xFBB0`, even if none of the
configured three-byte IDs can yet be found in that packet.

For confirmed `0x00AC` packets, `decoded_values` includes the sensor ID,
reconstructed BLE address, pressure in kPa, temperature in degrees Celsius and
the sensor's stable/leakage/inflating state. Raw battery and checksum bytes stay
explicitly unqualified until physical reference captures establish their exact
encoding.

The AIYATO/Cozylife sample advertising as `TPMS1_010433` uses the same `0xFBB0`
service but company ID `0x0100` and a different 16-byte payload. Its forward
three-byte ID, temperature and little-endian gauge pressure in 0.1 kPa are
decoded. Its first byte `0x80` through `0x83` preserves the factory positions
1 through 4. Record type `0x02` stores temperature with a 55-degree offset,
while record type `0x03` stores direct Celsius. Types `0x00` and `0x01` retain
the same pressure layout but do not carry a qualified temperature value.
The transmitted pressure is used directly. A physical vehicle-wheel capture
confirmed about `1950` raw as `195.0 kPa`; subtracting another 100 kPa produced
an incorrect value exactly 1 bar too low. Record-type meaning, checksum and
battery semantics remain unqualified.

Some valve-cap sensors advertise only after being fitted to a pressurized valve
or moved. Confirm every test pressure with a suitable tyre-pressure gauge.

For an unmarked sensor with no known ID, run a short discovery capture while the
sensor is very close to the Mac. The RSSI limit reduces unrelated traffic:

```sh
.venv-tpms/bin/python tools/ble/tpms_adv_capture.py \
  --seconds 180 \
  --all \
  --min-rssi -70 \
  --output tpms-unmarked-discovery.jsonl
```

`--ids` is optional in this mode. Start the capture before fitting or moving one
sensor so its newly appearing device identifier and payload changes can be
distinguished from the baseline.
