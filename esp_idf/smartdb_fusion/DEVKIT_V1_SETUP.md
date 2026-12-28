# Set up SmartDB on ESP32 DevKit V1

Use this guide for the **ESP32-WROOM DevKit V1 main controller**. Select the
`smartdb_wroom` firmware, not `esp32cam` or `smartdb_s3`.

This build measures AC current through an ADS1115, reads the MLX90640, and uses
the existing local relay protection logic. It provides serial readings, a browser
fused-image page and optional HTTPS telemetry. It receives **320×240 JPEGs over
Wi-Fi from a separate ESP32-CAM**, decodes an **80×60 preview**, and blends the
MLX90640 thermal image on the WROOM itself. No PSRAM or custom PCB is required.

The arrangement is:

- **ESP32-CAM → Wi-Fi → WROOM:** RGB JPEG images, using the configured camera URL.
- **MLX90640 → I²C GPIO21/22 → WROOM:** native 32×24 temperatures.
- **WROOM → Wi-Fi → browser:** fused 80×60 BMP plus sensor/region status.

Power each development board through its own suitable USB supply/programmer.
There is no RGB camera data wire between the boards. Both join the same Wi-Fi
network; the router must allow communication between clients. The firmware's
`esp32cam` target uses the AI Thinker camera pin map.

## 1. Wire the board with power disconnected

Use the **GPIO numbers printed on the DevKit**, not header positions. The wiring
below matches [config/board_config.h](config/board_config.h).

| Device connection | Connect to |
|---|---|
| ADS1115 VDD | DevKit 3V3 |
| ADS1115 GND | DevKit GND |
| ADS1115 SDA | DevKit GPIO21 |
| ADS1115 SCL | DevKit GPIO22 |
| ADS1115 ADDR | GND, selecting address `0x48` |
| ADS1115 A0 and A1 | The two conditioned SCT front-end outputs described below |
| ADS1115 A2, A3, ALERT/RDY | Unused by this firmware |
| MLX90640 SDA / SCL | GPIO21 / GPIO22, sharing the I²C bus at address `0x33` |
| MLX90640 power / ground | Compatible 3.3 V module supply / common GND |
| Relay driver control input | GPIO4; active high, starts low |
| Buzzer driver input | GPIO5; firmware leaves it off by default |
| RGB LED red / green / blue | GPIO25 / GPIO26 / GPIO27, with current-limiting resistors |
| Local re-arm button | Onboard BOOT button, GPIO0 |

I²C pull-ups must go to **3.3 V**, not 5 V. GPIO4 drives a suitable relay driver,
not a bare relay coil. The code expects active-high relay control; an active-low
relay module needs a corresponding driver/code change before connection.

When migrating from S3, move **SDA from GPIO10 to GPIO21**, **SCL from GPIO2 to
GPIO22**, and **LEDs from GPIO6/7/8 to GPIO25/26/27**. GPIO6–11 on WROOM serve
its flash memory. Relay GPIO4 and BOOT GPIO0 stay the same.

### SCT signal versus relay load wiring

The code expects an **SCT-013-000, 100 A : 50 mA**, with the existing **18 Ω burden
resistor, DC bias, and input protection** from the
[SmartDB schematic](../../smart_db_v2/smart_db/smart_db.kicad_sch).
The ADS1115 measures **A0 minus A1**. On a breakout use the labels **A0/A1**;
the corresponding bare-chip pins are 4/5. This is not an A0-to-GND configuration.

The clamp closes around **one insulated AC load conductor**, which may be the
wire between the relay and load. The SCT's separate signal cable connects to the
analog front end. **Never connect the relay's switched load voltage directly to
the ADS1115 or to the SCT signal cable.** Do not disconnect the CT's burden while
the clamp surrounds a current-carrying wire.

The SCT does not measure DC. Clamping around both supply and return together can
cancel the reading. A different SCT model may require different circuitry and
scaling. A bare ADS1115 breakout does not automatically provide the SCT burden
and bias circuit.

Use the project's **isolated low-voltage AC bench setup, up to 1 A**. This firmware
is not a validated mains protective device. The DevKit and sensor supplies remain DC.

## 2. Open the correct firmware project

Install the PlatformIO extension in VS Code. Open the folder
**`SmartDB/esp_idf/smartdb_fusion` itself**.

Use a USB **data** cable to connect the DevKit directly to your computer. Close
other serial monitors before uploading or using the setup menu.

In the PlatformIO terminal:

```sh
pio device list
pio run -e smartdb_wroom
```

Find your board's serial port. The examples below use `/dev/ttyUSB0`; replace it
with your actual port, such as `/dev/ttyUSB1`, `/dev/cu.usbserial-...`, or `COM5`.

```sh
pio run -e smartdb_wroom -t upload --upload-port /dev/ttyUSB0
pio device monitor --baud 115200 --port /dev/ttyUSB0
```

If the uploader stays at `Connecting...`, hold **BOOT**, tap **EN/RESET**, and
release BOOT when uploading starts. Release BOOT and tap EN/RESET after uploading
if the application does not start. Exit the monitor with **Ctrl+C**.

If `pio` is not found, open a PlatformIO terminal. On Linux/macOS an installed
PlatformIO executable is often at `~/.platformio/penv/bin/pio`.

## 3. Check SCT readings before configuring Wi-Fi

On startup, expect messages identifying `smartdb_wroom`, I²C GPIO21/22, and
ADS1115 address `0x48`. Approximately once a second you should see a current
reading or a named fault. For example, a healthy window could look like:

```text
sct: Irms=0.1234 A samples=80 raw_min=-200 raw_max=200
```

Those numbers are illustrative; your readings and sample count will differ.
Wi-Fi is not required for sensing. `samples` counts accepted ADC samples in the
200 ms RMS window; `raw_min` and `raw_max` are signed ADC codes.

You can also send this line through the UART serial monitor, followed by Enter:

```text
SMARTDB {"id":"check","op":"info"}
```

The response must identify `"board":"smartdb_wroom"`. Look at:

- `current`: RMS amperes; `null` means unavailable, not measured zero.
- `current_valid`: whether the latest current reading is usable and fresh.
- `current_fault` and `current_error`: why a reading is unavailable.
- `current_samples`, `current_raw_min`, `current_raw_max`: last window diagnostics.
- `temperature`, `relay_state`, `protection_state`, `protection_reason`: other status.

## 4. Set up Wi-Fi and view status

Close the serial monitor, then run from the firmware folder:

```sh
./setup.sh
```

On Windows, use PlatformIO's Python to run `python tools/setup.py` instead.

1. Choose **9 — Select main board**, then enter `smartdb_wroom`. This is especially
   important if the saved setup profile was previously used for S3.
2. Choose **1 — Wi-Fi and connection settings**. Enter the same 2.4 GHz WPA2 network
   for both boards, their camera/installation names and the shared API token.
   Leave telemetry disabled unless you have a configured HTTPS endpoint.
3. Connect the **ESP32-CAM programmer directly to the computer**, then choose
   **2 — Set up ESP32-CAM**. Install this project's `esp32cam` firmware if needed.
   The tool saves its IP and sets the camera URL to `http://CAMERA_IP/capture`.
4. Connect the **DevKit V1**, then choose **3 — Set up SmartDB main board**. Select
   its serial port. This saves the matching camera URL, camera ID and API token,
   restarts the board and reports its IP. Reserve both IPs in the router.
5. Choose **5 — Board status** for SCT/thermal/control status, or **8 — Open sensor /
   image viewer** for the fused-image page. Enter the shared API token in the page.
   Image readiness and region measurements are shown in the page's `/status` data.

The menu can build/upload through option 7 as well. Do not select camera firmware
for the DevKit. New profiles default to WROOM; existing provisioned S3 profiles
retain their previous selection until you change it.

Settings persist in NVS across ordinary firmware uploads. `.setup.json` contains
local credentials and must stay out of Git. USB status does not reveal passwords.

### Check each camera before calibration

First verify the two inputs independently. No relay re-arm or cloud connection is
needed for these checks.

1. **Thermal:** power the MLX90640 from a compatible 3.3 V supply, with common GND,
   SDA on GPIO21 and SCL on GPIO22. The device address is `0x33`; bus pull-ups go
   to 3.3 V. Reset WROOM after wiring it. Use menu **5**, USB `info`, or authenticated
   `GET /status`. The `temperature` field is the maximum valid native sample, in °C.
   It should be finite and change when a warmer object enters the field of view.
   A `null` value means unavailable/stale data; a plausible response is a functional
   check, not temperature-accuracy calibration.
2. **RGB:** use the camera's own IP and the shared local API token with authenticated
   `GET /capture` (for example through Postman). Expect HTTP 200, `image/jpeg`, a
   viewable 320×240 image and `X-Capture-Policy: fresh-after-request`. Repeat the request
   and check that `X-Camera-Sequence` advances. The camera has no `/status` endpoint.
   USB `info` confirms settings/IP but does not prove that capture works.
3. **Fusion:** inspect `/status` on WROOM. Its `ready` and `reason` fields describe
   the combined image. `camera alignment not configured` is expected before measured
   calibration, even if RGB capture and the thermal temperature both work.

The current `esp32cam` build uses PSRAM and a 20 MHz camera clock. The older
SD-card diagnostic's recorded OV3660 success used internal DRAM and 24 MHz, so
repeat capture with the current firmware. Do not flash the camera target onto WROOM.
For a missing sensor at startup, look for `MLX initialization failed`: the thermal
task stops until reboot. Correct connections with power disconnected before restarting.

## 5. Calibrate and verify Wi-Fi fusion

Keep the ESP32-CAM configured for **QVGA (320×240)**. The WROOM performs the 4:1
reduction itself; do not change the camera to 80×60. JPEGs must fit within **32 KiB**.
If the firmware reports `camera JPEG exceeds preview limit`, increase the numeric
`jpeg_quality` setting in `main/app_camera.c` to reduce JPEG quality/size, then
rebuild and upload the camera target. The default camera setting is 12.

A real image overlay needs measured alignment between the two camera views.
`config/calibration.h` deliberately starts disabled. Follow the
[RGB–thermal calibration instructions](README.md#rgbthermal-fusion), collect at
least six corresponding points and define regions, then generate the header:

```sh
python tools/calibrate.py points.json config/calibration.h
pio run -e smartdb_wroom -t upload --upload-port /dev/ttyUSB0
```

Use **320×240 RGB coordinates and 32×24 thermal coordinates** in `points.json`.
The renderer maps the reduced preview's pixel centres back into the full source
image automatically. Region temperatures still come from native thermal samples,
not the reduced RGB preview or interpolated display pixels. Do not enable a fake
identity calibration to hide an alignment error.

Once both cameras, Wi-Fi, and calibration are ready, open the **WROOM's IP**, not
the camera's IP, through menu option 8. `/status` should report `ready: true`,
`preview_width: 80`, `preview_height: 60`, and the calibration version. The image
comes from `/fused.bmp`. The browser enlarges the preview; this adds no detail.
Frames that fail the original 500 ms pairing window or two-second freshness check
are withheld. The fusion loop waits one second between attempts, plus acquisition
and processing time; a frame rate is not guaranteed.

The fusion image buffers total about **65 KiB**, plus decoder scratch space, task
stacks, Wi-Fi/TLS and a temporary 14,454-byte HTTP image snapshot. The JSON status
includes free heap and largest free block for bench diagnosis. Buffer allocation
failures retry while sensing/control and the status server continue running.

Cloud JSON telemetry includes fusion readiness and region measurements. **WROOM
bitmap uploads are disabled** because the current cloud endpoint accepts only
320×240 BMPs. Use the local browser for the 80×60 fused image; S3 cloud bitmap
uploads are unchanged.

## 6. Understand relay behavior

The relay starts **open**. Default limits are **0.8 A** and **60 °C**, and the
configuration starts **uncommissioned**.

Current sensing works without a thermal camera, but **both current and thermal
readings must be valid before the relay can arm**. Missing MLX90640 data must not be
worked around by bypassing the sensor checks.

After verifying the circuit and calibrating against a reference, use menu option
4 to save the limits and commission the installation. To re-arm, first release
BOOT, then hold it for at least two seconds and release. Both sensors must have
been healthy and below the recovery thresholds for two seconds. The same gesture
opens an armed relay. A restart never automatically closes it. USB/network commands
can open the relay but cannot close it.

## Troubleshooting

| Observation | Check |
|---|---|
| Only Wi-Fi logs, no `sct` messages | Reset with the monitor open; verify the port, `smartdb_wroom` target and successful upload. `test_1` is Wi-Fi-only and `esp32cam` does not sample SCT. |
| `adc_config_write_failed`, `adc_status_read_failed`, `adc_sample_read_failed` | ADS1115 power, common GND, SDA21/SCL22, ADDR tied to GND, 3.3 V pull-ups and the accompanying I²C error. |
| `adc_conversion_timeout` | ADC power, bus reliability and whether the device is actually ADS1115. |
| `adc_clipped` | Burden/bias circuit and input range; the ADC is configured for ±0.256 V differential. |
| `insufficient_samples` or `sample_gap_over_20ms` | I²C errors/contention, wiring, or sampling delays. The firmware rejects the window instead of reporting an unreliable current. |
| Current near zero despite a load | Confirm AC, a single conductor through the clamp, closed clamp, correct SCT/interface, and actual current flow. An unplugged CT can also look like zero. |
| `MLX initialization failed` | Check module power, address `0x33`, and SDA21/SCL22 with power disconnected. Reboot after correction: initialization is not retried. SCT diagnostics still run. |
| Relay remains open | Inspect commissioning, sensor validity, trip reason and local re-arm conditions. Check active-high driver compatibility. |
| `fresh camera JPEG unavailable` | Camera power/IP, same LAN, client isolation, shared token and camera ID; use this project's `/capture` firmware, which supplies freshness headers. |
| `camera alignment not configured` | Generate `config/calibration.h` from measured 320×240 / 32×24 correspondences, then rebuild/upload WROOM. |
| `camera JPEG decode failed; QVGA required` | Camera must send a valid baseline 320×240 JPEG. |
| `capture window too wide or frame stale` | Camera Wi-Fi latency and thermal acquisition timing. Do not use an old image to bypass freshness checks. |
| `fusion buffers unavailable; retrying` | Inspect `/status` heap values, disable optional cloud telemetry while diagnosing, and check for other custom tasks consuming RAM. |
| PSRAM errors or camera initialization on the DevKit | Wrong target or stale custom configuration. Rebuild/upload `smartdb_wroom`, not `esp32cam` or an S3 image. |

## Validation status

Host fusion tests cover reduced-preview mapping, in-place rendering, buffer bounds,
invalid thermal pixels, BMP size, and preservation of native region measurements.
On 9 December 2026, the WROOM, S3 and ESP32-CAM builds, five C test programs and
32 Python tests passed in an isolated copy. No firmware was flashed and no live
camera image or temperature reading was verified in that review. WROOM uses the shared
fusion/controller sources with PSRAM disabled. **Physical sensor accuracy, wiring and relay
behavior still need bench verification; compilation is not hardware validation.**
