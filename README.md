# NanoTX F-16XL

A pocket-sized ExpressLRS transmitter for the ESP32-C3 with a 0.42" OLED, built for the F-16XL 50 mm EDF delta. **Start with the [commissioning guide](NanoTX-Guide.md)** — it covers wiring, first boot, calibration, ER6 receiver setup and the bench acceptance checklist. The default throttle is spring-centered. Set receiver failsafe separately and test with the EDF disabled.

## Firmware v2.0

- **Model profiles** — 4 independent settings slots with checksummed NVS envelopes; switch from the settings menu ("Model" row) or the USB console while disarmed. The last active slot is restored at power-up.
- **USB bench CLI** — `status`, `log`, `model N`, `save`, `reset N`, `passthrough [baud]` on the CDC console, disarmed only.
- **UART passthrough flasher** — raw bridge between USB and the ELRS module for firmware updates. Exit with the BOOT button; the LED strobes while the radio is offline.
- **Real-time link timing** — CRSFShot-style PLL syncs the handset to the module's actual packet rate (250/500 Hz) with sub-millisecond phase correction.
- **Guarded flight core** — deliberate arm sequence with throttle-idle verification, stale-input watchdog that centers surfaces and cuts the motor channel, spring-throttle idle zone, checksummed calibration records.
- **Safety-first design** — every mutating action (arm, model switch, settings save, passthrough) is refused while armed; 10 host regression groups verify the safety core on every commit.

## Using the firmware

**Build and flash (Windows or Linux):**

```sh
# Host regression tests (no hardware needed):
bash tests/run.sh

# Target build: Arduino IDE 2.x
#   1. Boards Manager: install "esp32 by Espressif Systems" (3.3.11 tested)
#   2. Library Manager: install U8g2 (2.36.19 tested)
#   3. Open ESP32C3-TX.ino  (from a git checkout, copy the root sketch and
#      all .h/.cpp files into a folder named ESP32C3-TX first)
#   4. Board: "ESP32C3 Dev Module", USB CDC On Boot: Enabled
#   5. Upload (flight battery disconnected)
```

**First power-up:** the handset boots to `DISARMED` and asks for calibration on the Home screen. Hold BOOT ≥ 1.5 s on Home to start it (center 5 s, sweep 15 s). See the [commissioning guide](NanoTX-Guide.md) §4 before connecting any aircraft hardware.

**Screens and buttons:**

| Input | Action |
|---|---|
| BOOT short press | Cycle screens: Home → ELRS stats → Outputs → Diagnostics → Model finder |
| BOOT long press (≥1.5 s) | Home: calibrate · ELRS stats: ELRS module menu · Outputs: radio settings |
| Right-stick click (Home, short) | Toggle HI/LO rates |
| Right-stick click (Home, ≥1 s) | Toggle launch reflex (`R`, elevon mode only) |
| Left-stick click | Arm (deliberate 0.3–1.5 s idle sequence; next press cuts) |

**Model profiles (v2.0):** the radio settings menu's top row, `Model`, selects one of 4 slots. Each slot keeps its own stick mode, deadband, elevon mix, endpoints, expo and trims. Switching or editing is refused while armed. The last active slot is restored at power-up.

**USB bench CLI (v2.0):** connect USB, open any serial monitor at 115200, press Enter, and send:

```text
status            link, battery, voltage, armed state, active profile
model 1           switch to profile slot 1 (0-based; disarmed only)
save              persist current settings into the active slot
reset 1           factory-reset slot 1 in RAM (then `model 1` + `save` to keep)
passthrough       raw USB<->module UART bridge for flashing the ELRS module;
                  accepts an optional baud, e.g. `passthrough 115200`.
                  Exit with the BOOT button. LED strobes while bridging.
log               one-line telemetry snapshot
```

All mutating CLI commands are refused while armed. The ELRS module's own firmware (Cyclone RX-as-TX) is still flashed via the ExpressLRS Web Flasher on your PC — `passthrough` simply carries that flasher's serial traffic through the handset, so you don't have to open the case.

**Tests:** `bash tests/run.sh` builds the production mixer/CRSF/config/ELRS code host-side with warnings-as-errors and runs 10 regression groups, including a replay of real ELRS 3.6.3 menu traffic. Sanitizers are used automatically where the toolchain provides them.

## Hardware

| Part | Notes |
|---|---|
| ESP32-C3 with 0.42" OLED | The integrated dev board this firmware targets (72x40 ER panel) |
| PS5-style hall gimbals | Magnetic accuracy at pocket size |
| 2.4 GHz ELRS receiver flashed RX-as-TX (full duplex) | e.g. Cyclone nano — see guide §1 before flashing |
| 1S LiPo (whoop pack) | BT2.0 pigtail; voltage sensed via onboard divider |

The `Assets/` folder keeps the original PCB fabrication files, case STLs and wiring photos. `Mechanical/` has the fit-study models for the RS13 TMR gimbals. Build photos and STEP files live in `Assets/`.

## Credits and license

Firmware lineage: kkbin505's SimpleTX, rewritten by dbloemhard for the ESP32-C3, then rebuilt as this F-16XL firmware (task-isolated radio core, model profiles, bench CLI, passthrough, guarded flight core). Upstream GPL-3.0 notices are retained in the source headers; the project is GPL-3.0-or-later — see `LICENSE` and `PROVENANCE.md`.

This program is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY.
