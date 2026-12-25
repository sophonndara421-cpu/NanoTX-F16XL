# NanoTX for the F-16XL: build and commissioning guide

**Bench release · 23 December 2026 · Arduino ESP32-C3 · dbloemhard PCB**
For Sudu Lui’s RS13 TMR handset, Cyclone 2.4 GHz RX-as-TX, RadioMaster ER6 PWM receiver and m0nke7 50 mm F-16XL. Based on `dbloemhard/ESP32_Transmitter_for_ELRS` at `bb377a2`, local branch `manus/elrs-compat-hardening` [1].

**Keep the ER6 firmware for now.** Read its version before choosing the Cyclone firmware. You will upload the Arduino sketch to the ESP32-C3 separately. Do not flash a guessed Cyclone target. Do not connect a live EDF for setup.

**This is not a flight clearance.** The complete sketch compiled for both OLED variants and passed the software tests in §9. No actual handset, receiver, RF link, servo, ESC, printed case or airframe was tested. At the stated 730 g dry plus 180 g pack, the aircraft is about **910 g**, more than the provisional 900 gf fan figure. The designer calls for thrust greater than aircraft weight. Do not launch on these estimates. See §7.

## 1. On the bench: identify the three boards first

| Device | What runs on it | What to do |
|---|---|---|
| ESP32-C3 with 0.42-inch OLED | This Arduino sketch: sticks, controls, display, CRSF | Upload `ESP32C3-TX/ESP32C3-TX.ino` from the source ZIP. |
| Cyclone nano receiver inside the handset | ExpressLRS **transmitter** firmware, built for its actual receiver hardware | Identify it in its original state, then use RX-as-TX, internal full duplex. Skip reflashing if already correct and compatible. |
| RadioMaster ER6 aboard the plane | ExpressLRS **receiver** firmware producing PWM | Keep compatible stock firmware. Configure binding, PWM and failsafe, then verify after restart. Never upload the handset sketch or RX-as-TX firmware here. |

The signal path is **sticks → C3 mixer/arm lock → two-wire UART → Cyclone → 2.4 GHz → ER6 → two servos and ESC**. Telemetry returns the other way. No flight controller is present. The transmitter supplies manual mixing, not stabilization, automatic launch, position, return-to-home or a controlled glide after signal loss.

### Read the ER6 before the Cyclone arrives

1. With all power off, disconnect and insulate the three motor phase leads separately. Leave both servo linkages detached for initial tests. Use only a verified receiver-rated supply, such as the ESC’s **5 V BEC**, with correct polarity. Do not put 4S on a servo connector. Fit the antennas before powering RF hardware.
2. Keep the transmitter off. Power the ER6 alone and wait for its configured Wi-Fi interval, often about a minute. On the iPhone, join **ExpressLRS RX** (default password `expresslrs`). Stay connected even if iOS says there is no internet. Open `http://10.0.0.1` in Safari. If the receiver previously joined a home network, use its existing network address instead. Do not reset or flash it merely because Wi-Fi did not appear.
3. Photograph the version, target, regulatory domain, model-match setting, binding status and PWM page. Confirm **RadioMaster ER6 2.4GHz Diversity+6xPWM RX**, not ER6-G or another variant. The target list identifies this ER6 as ESP32 [2]. Save available hardware and options exports before changing anything. Keep the binding phrase private.
4. Configure §5 and save. A WebUI setting change is not a firmware replacement. If the installed release cannot set the required PWM failsafes, stop and resolve that limitation before using the ESC.

### Choose the radio version, not just the largest number

| ER6 as read in WebUI | Recommendation for a supported Cyclone target |
|---|---|
| 3.x | Keep the receiver. Prefer stable **3.6.4** if supported. **3.6.3** is the version in the project’s recorded menu traffic, not a requirement for all 3.x radios. |
| 4.x | Keep a suitable stable receiver release. Use **4.1.0** if supported. If it is exactly 4.0.0, review the subsequent fixes, especially for SX1280, before flying. |
| Unknown, older major, prerelease, mismatched band or unsupported hardware | Stop. Confirm both exact targets, versions and region before proceeding. Do not force an incompatible image. |

3.x and 4.x cannot bind across majors. Matching the major is necessary, not sufficient: both ends need compatible 2.4 GHz hardware, the same lawful domain, binding identity and suitable modes. The reviewed releases list 4.1.0 as stable and 4.2.0-RC1 as a prerelease. The 3.6.4 ESP8285 PWM jitter fix is not a reason to assume an ESP32 ER6 must be reflashed [3–5]. Only 3.6.3 menu traffic was replayed here; 4.1 menu compatibility has not been bench-proven.

### Identify and flash the Cyclone before soldering

1. Photograph both sides, pad labels and antenna connection. Verify the actual allowable supply, 3.3 V UART levels, antenna and MCU with the seller. Connect its antenna. Power **only this radio** from its documented supply. Record its original WebUI target, hardware layout, chip, region and firmware. Save `hardware.json` and options if available. If sold already converted, look for a TX rather than an RX access point.
2. **No exact target named Cyclone was found in the reviewed official target database** [2]. Do not infer a BETAFPV, Generic ESP8285 or other target from package size. The original target and seller’s board revision/pin assignment must agree. If they do not, leave it unflashed. Hardware layout governs radio pins, power control and the UART.
3. On a computer, open the [ExpressLRS Web Flasher](https://expresslrs.github.io/web-flasher/). Select the compatible stable release, **Receiver**, the verified device category and exact hardware. Under **Advanced → Flash RX as TX**, choose **RX as Internal TX module (Full-duplex)**. On a full-duplex-only target this may be just a checkbox [6]. Do not choose external half-duplex. If the exact combination is unavailable, stop.
4. Set the correct regulatory domain and the same unique binding phrase on both ends, using the ER6 WebUI if supported [7]. Otherwise use the documented binding procedure for the installed release. Follow the flasher’s supported Wi-Fi or serial method for that board, with stable power throughout. Do not override a target mismatch. On restart verify the Cyclone now identifies as a TX and still has the expected version and domain. The C3 sketch is **not** a USB passthrough flasher.
5. Once the handset is wired and calibrated, begin with **250 Hz LoRa**, **Wide** switch mode, **Arm using CH5/AUX1**, normal RC link, **Std** telemetry or **1:16** if supported, Model Match off on both ends, and the lowest supported lawful bench power. Leave dynamic power off for repeatable checks. Do not use Full Res, alternate switch arming or a data-only mode for this setup. Labels vary by version. Change settings disarmed, save, restart both ends and recheck. Use 500 Hz only after the timing and range tests in §8. Higher packet rate is not a range upgrade [8].

## 2. Handset wiring and mechanical assembly

These are **source and KiCad net assignments** for the PCB build [1], not a continuity check of your delivered boards. Directions are from the C3. The two gimbals face opposite ways; verify each RS13 sensor’s supply, ground and output before soldering. PS5-style mechanical fit does not establish electrical pin compatibility.

| ESP32-C3 | PCB connection | Function / verification |
|---|---|---|
| GPIO0 / ADC1_CH0 | Right X analog | Mode 2 roll, `RIGHTX_REVERSE` enabled in `config.h` |
| GPIO1 / ADC1_CH1 | Right Y analog | Mode 2 pitch |
| GPIO2 / ADC1_CH2 | Voltage Sense | 1S positive → R2 **20 kΩ** → sense → R1 **10 kΩ** → GND. Nominal 1/3 ratio. |
| GPIO3 / ADC1_CH3 | Left Y analog | Mode 2 throttle, `LEFTY_REVERSE` enabled |
| GPIO4 / ADC1_CH4 | Left X analog | Mode 2 yaw, no rudder servo on this model |
| GPIO5 / GPIO6 | Integrated OLED SDA / SCL | 400 kHz I²C, 72×40 visible pixels |
| GPIO7 | Left stick click to GND | Active low, arm request or immediate cut |
| GPIO8 | Board LED | Active low, warning/armed indicator |
| GPIO9 | BOOT to GND | Active low, page/menu/calibration after startup |
| GPIO10 | Right stick click to GND | Active low, rate/reflex or menu select |
| GPIO20 / UART0 RXD | **From Cyclone TX** | 3.3 V logic, non-inverted |
| GPIO21 / UART0 TXD | **To Cyclone RX** | 3.3 V logic, non-inverted |
| 3V3 and GND | Both compatible RS13 sensors | Never feed 5 V into C3 ADC pins. Use common handset ground. |
| 1S input → TPS63802 → 5 V | C3 5 V and PCB radio supply | Check regulator polarity/output first. Only connect Cyclone if this exact board accepts 5 V on its supply pad. |

UART0 is dedicated to **921600 baud, 8N1, full duplex**. The frequently quoted 420000 baud concerns another CRSF connection, typically receiver to flight controller. There is no such serial connection aboard this aircraft. Never join TX and RX to one wire. Use USB CDC for the C3 console; do not attach a second serial driver to GPIO20/21. GPIO2, 8 and 9 are boot-strapping pins. Do not add pulls or hold BOOT at normal power-up; test cold boot on battery as well as USB. Avoid simultaneous USB and battery supply unless the exact board’s power isolation is established.

**Assembly order:** dry-fit the boards and test the gauge in §6. Verify the empty PCB for shorts with power removed. Check the divider orientation and regulator output before installing sensitive modules. Flash the two handset boards separately first. Fit low-profile parts, gimbals and module stack only after the supply and pad checks. Insulate cut leads and exposed pads. Leave the antenna coax free of sharp bends and away from gimbal motion. Check for full stick motion and unintentional switch presses after closing the case.

No extra active component or PCB redesign is required by this software. Start with the existing PCB and modules. No discrete bypass footprints were found on this PCB; the modules may already have capacitors. If measured noise warrants it, a **100 nF ceramic** directly across each compatible gimbal’s supply and ground can help. For demonstrated 5 V droop only, check the regulator’s allowable output capacitance and startup first; a short-leaded **100–220 µF, 10 V** low-ESR capacitor across 5 V/GND is an option if it fits safely. Observe polarity and insulate it. Neither remedy fixes ADC clipping or an undersized regulator.

## 3. Upload the Arduino sketch

1. Extract the source ZIP on a computer. Keep `ESP32C3-TX/ESP32C3-TX.ino` together with all adjacent `.h` and `.cpp` files. Open the `.ino` in Arduino IDE 2. From a Git checkout instead, copy the root sketch, all root `.cpp` and `.h` files and `LICENSE` into a folder named `ESP32C3-TX` first.
2. Install **esp32 by Espressif Systems 3.2.0** in Boards Manager and **U8g2 2.36.19** in Library Manager. These are the tested versions. No PlatformIO, BLE Gamepad, NimBLE or Lua runtime is needed. Ignore the original `Assets` binary and older BLE build instructions.
3. Select **ESP32C3 Dev Module**, the correct USB port and **Tools → USB CDC On Boot → Enabled**. Use a USB data cable with the flight pack disconnected. Verify, then upload to the **C3 only**. If the board needs manual download mode, hold BOOT, tap RESET, release BOOT, select the new port and upload; then boot normally with buttons released.
4. Expect **DISARMED**. A blank, displaced or garbled display is a stop condition. Verify board/pins first. In `oled.h` leave only `OLED_OPTION_1` enabled for the 72×40 ER driver. For a compatible offset controller, comment that line and enable only `OLED_OPTION_2` for 128×64 with X=30, Y=12; rebuild. Both versions keep a 72×40 interface.
5. The profile uses new NVS keys `f16xl_v1` for settings and `nano_cal1/axes` for calibration. It does not trust old calibrations. Recheck stored values after reboot. Recalibrate after changing sensors, caps, enclosure limits or supply arrangements.

## 4. Calibrate and learn the controls

**Start with the aircraft unpowered.** Use Mode 2. The first calibration can run without the RF module; arming cannot. Release all buttons, then hold BOOT on Home for at least 1.5 s and release. After 1 s of preparation, leave both sticks centered for 5 s. During the next 15 s slowly sweep all four axes fully in both directions, including the edges of travel. Return to center. The OLED shows live L/R raw X and Y counts, before physical reversal. The counts should change smoothly without extended plateaus at 0 or 4095. A valid span alone does not prove linearity.

Wait for **CAL SAVED**. The firmware requires at least 100 center samples, no more than 160 counts of center variation per axis and at least 200 counts on each side of each midpoint. **CAL FAILED** prevents arming this session. Correct noise, wiring or travel before repeating. A prior valid record can survive a failed attempt and return after reboot; do not treat that as a successful new calibration.

| Action | Result |
|---|---|
| BOOT, 0.1 to under 1.5 s | While disarmed: Home → ELRS stats → outputs → diagnostics → finder → Home. Finder is a rough RSSI indicator, not GPS. |
| BOOT, at least 1.5 s, then release | Home: calibrate. ELRS stats: module menu after discovery. Outputs: local radio settings. |
| Right stick in a menu | Up/down browse; right enters a folder, left backs out. Hold a direction briefly, then center before the next step. |
| Right click in a menu | Edit or save; up/down changes numbers, left/right changes choices. BOOT short cancels an edit or exits. Confirm saved values after reboot. |
| Right click on Home, 0.1 to under 1 s | Toggle HI/LO. Rate is selectable while armed. |
| Right click on Home, at least 1 s | Toggle `R` launch reflex in elevon mode. `Long Press` is adjustable. Change takes effect on release. |
| Left click on Home | With idle established, hold **0.3–1.5 s** and release to arm. When armed, the **next press** cuts immediately at input processing, without waiting for release. |

**Spring throttle:** keep `Throttle → Center Idle = Yes` for a spring-return PS5 stick. Center and the lower half mean zero; forward travel above the idle zone increases demand. Returning to center requests idle but **does not disarm**. `No` uses bottom-to-top travel and is inappropriate for a centering throttle: letting go could command substantial power. With power to the motor disabled, verify forward means more demand, never less. Watch for stick movement when pressing the button integrated into the same gimbal.

**Arm sequence:** valid calibration, fresh local module traffic, Home and no other buttons held. First release the left button and hold zero demand continuously for at least **0.5 s** on both instantaneous and filtered inputs. Then make a fresh left click of the stated length, staying idle through release. A boot-held press, high throttle or premature press is not sufficient. Confirm `ARM HI` or `ARM LO`. Press left again to cut and confirm **DISARMED**. Disarming cancels reflex. Menu and calibration entry are blocked while armed. Do not rely on a screen label instead of checking receiver output.

**The module check is local.** A valid CRSF packet from the Cyclone is not proof the ER6 is connected. You can arm without the aircraft powered. Home `T` shows stick demand before throttle expo and limit, **not** the transmitted motor value. The disarmed output bar stays at minimum. `TX` is the handset 1S voltage, `LQ` is reported uplink quality, `RX` is the received voltage and the timer counts the current arm session. `CHECK LINK` or a flashing LED needs attention. There is no audible alarm or independent hardware kill switch.

Calibrate `Volt Scale` with a meter on the **1S** pack: `new scale = old scale × displayed volts / meter volts`. Start at 454 counts/V and choose the nearest available setting. Check it at more than one voltage. The LED warns for missing/zero link quality, low measured TX voltage below 3.7 V with battery present, or a reported flight voltage between 9 and 14 V. These are prompts, not battery protection.

## 5. ER6, elevons and Skywalker 50A V2

### Direct PWM wiring and failsafe

Open the ER6 WebUI with the transmitter off as in §1. Find **PWM Outputs / Output Mapping**. Map each physical socket explicitly, select ordinary PWM, **50 Hz**, normal pulse width, no stretch/extended range, no half pulses, no receiver-side inversion. Set a fixed failsafe pulse for each used output rather than Hold. Save, restart and read the page again [9,10].

| ER6 socket | Input | Plug | Fixed failsafe |
|---|---|---|---|
| 1 | CH1 | Left elevon, as viewed from behind the aircraft | **1500 µs** with mechanically set neutral |
| 2 | CH2 | Right elevon | **1500 µs** with mechanically set neutral |
| 3 | CH3 | ESC white signal to S, red BEC to +, black to −, after checking markings | **988 µs** motor cut |
| 4–6 | Unused | Leave empty. CH4 yaw, CH5 arm and CH6 rate are not extra servo commands for this plane. | Set CH5 low if mapped; no reliance on an external arm device. |

Use only one BEC on the common servo rail. The **regular Skywalker 50A V2** in the manufacturer's manual is a 3–4S, 50 A continuous / 70 A peak ESC with a 5 V, 5 A BEC [11]. Verify the actual label and revision, both servos’ 5 V rating and combined load. Insulate the extra yellow reverse/program lead; do not connect it to CH5. Keep reversing and brake off for this EDF. Use the manual’s suitable LiPo cutoff and motor timing for the exact hardware; soft cutoff and medium timing are starting choices only if compatible. An ESC current rating is not a measurement of this installed system.

**Flight voltage:** connect pack positive only to the ER6’s documented external voltage-sense lead after verifying the exact revision and its voltage limit. The negative reference is common through the ESC/BEC. Insulate and strain-relieve the sense lead. A charged 4S LiPo is about 16.8 V. **Never apply 4S to the ER6 power rail, a PWM signal pin or the C3.** If the display shows about 5 V or `BEC?`, assume the receiver supply is being measured, not the pack. Check against a meter at the pack. `RX --.-V` means no fresh valid reading. Do not infer current or remaining capacity from a voltage-only wire.

The ER6 generates no PWM at startup until linked. After connection, documented failsafe operates at LQ zero or one second without valid channel packets, whichever occurs first [9]. This is **not** the handset's stale-input timer. Test an actual transmitter shutdown with the motor disconnected. A disabled CH5 alone does not stop a direct PWM ESC: **CH3 must go low**. A receiver can resume live commands after reconnect. If the handset still says ARM and throttle is high, the motor can restart. Cut and disarm before restoring any connection. Neutral surfaces are a repeatable failsafe position, not a promise of stable flight.

### Set up the mixer, then attach the pushrods

Start with `Elevon Mix = On`, HI selected, `R` off, and both trims at zero. Center both servos electronically with the horns free, fit horns close to perpendicular, and adjust linkage length so **1500 µs** gives the desired neutral on both sides. Before connecting pushrods, reduce both Low and High endpoints on each surface, for example to 50%, and work up only to measured safe travel. The firmware ships with 100% endpoint limits; these do not establish a mechanically safe throw.

| Control viewed from behind, nose away | Required trailing-edge movement |
|---|---|
| Pull back | Both up |
| Push forward | Both down |
| Roll right | Left down, right up |
| Roll left | Left up, right down |
| Enable `R` at centered sticks | Both slightly up and symmetric; disable immediately if wrong |
| Full corners, both rates and reflex states | Smooth, no buzzing, stalls, pushrod flex or surface collision |

`Elevon InvL` and `Elevon InvR` are the independent **INV_L / INV_R** reversals. Use them first to correct the individual servos for pitch. Then check roll and use `Ail Reverse` for the roll input if necessary. `Ele Reverse` changes the pitch **input**, not the fixed launch offset. `Launch Trim` is signed: change its sign if the `R` test goes down. Recheck all four directions after every change. Do not reverse the ER6 output as well.

In elevon mode, `Ail Low/High/Trim` set the final **left** servo travel and center; `Ele Low/High/Trim` set the **right**. Low/high endpoints mean negative/positive output limits, not flight rates. Trim is limited to ±20% and cannot push past an endpoint. Prefer mechanical trim: the receiver does not reproduce a handset subtrim during fixed 1500 µs failsafe. If the surfaces move at loss of link, mechanically restore intended neutral at 1500 µs and retest. `Elevon Mix = Off` restores conventional CH1 aileron, CH2 elevator, CH3 throttle, CH4 rudder. Do not fly this two-elevon model in that mode.

### ESC throttle calibration: a separate, high-risk operation

First finish all unpowered-motor and PWM tests in §8. The ESC uses the motor to make tones. For calibration **the impeller must be physically removed**, the motor safely secured and appropriately connected, and no rotating part accessible. If removing and reinstalling the balanced rotor is unfamiliar or prohibited by the manufacturer, have an experienced EDF technician perform this step. Never attempt a high-throttle start with the fan installed, even on a restrained aircraft.

The regular V2 manual lists a factory range of 1100–1940 µs [11], whereas this handset can command roughly 988–2012 µs. Confirm the actual ESC manual first. Leave `Thr High = 100%` and `Thr Expo = 0%` for calibration; verify CH3 direction and idle/full pulses first. Do not bypass the arm lock.

1. With ESC and ER6 **off**, power the complete handset with antenna fitted. Verify zero throttle, deliberately arm at idle, then hold full forward. This is the one calibration exception to normal low-throttle power-up.
2. Have a helper connect the ESC/receiver power. After the startup tone, listen for the two short high-end acknowledgement beeps. Return to verified idle **within five seconds** of the acknowledgement. A spring stick must return to center, not rebound forward.
3. Confirm the cell-count tones indicate **four cells** and the long ready tone follows. If tones differ, the link is slow, the high point is not recognized or programming mode starts, disconnect power and investigate. Do not improvise a sequence.
4. Disarm, disconnect the pack, then restart normally at idle. Prove there is no motion on startup, arm at idle, cut or link loss. Power off before touching the motor. Refit the rotor only to the manufacturer’s instructions. Recheck calibration if throttle direction, range or ESC is changed.

## 6. PCB, case and RS13 fit

Start with `Mechanical/Assembly_multiview.png` and `Shell_registration_check.png`. Open `Populated_assembly.obj` beside its `.mtl` for 18 named parts. The assembly STL is for visual inspection, **not** a printable one-piece shell. The model uses the real project board export, original enclosure geometry and approximate electronics envelopes, not vendor solid models. The original editable KiCad project and board are included; no copper or drill layout was changed.

| Item | Source measurement or outstanding check |
|---|---|
| PCB | Mesh 75.706 × 25.500 × **1.510 mm**; KiCad calls out **1.600 mm**. Measure the actual board before setting stack height. |
| PCB bottom / top | About 80.811 × 32.800 × 12.400 mm / 80.765 × 32.665 × 9.598 mm. Use PCB-version parts, not the older wired case. |
| Bottom repair | `Bottom_repaired.stl` removes exactly two coincident, oppositely wound triangles. 10,742 → 10,740 triangles; non-manifold edges 1 → 0, one closed connected component. Bounds and signed volume unchanged. The inspection assembly retains the original bottom. |
| Spacer | 14.800 × 23.800 × 7.690 mm. The approximate Cyclone envelope touches the short rail region. Check with the actual board, coax, solder and insulation; do not cut the spacer from this estimate. |
| RS13 gauge | Print `RS13_body_fit_gauge_13p35_13p55_13p75.stl` flat, millimetres, 100% scale. The three rings from low to high X have 13.35, 13.55 and 13.75 mm openings. Measure them after printing. |

Use the gauge on the unobstructed square cage, not on the sensor protrusions. Do not force it over pins. Inspect the repaired part in the slicer and dry-fit with the original PCB top, sticks, caps and spacer. Test all diagonal motion and clicks, USB insertion, screen position, screw clearance, insulation and antenna routing. The mesh checks do not establish self-intersection freedom, adequate wall thickness, RF clearance or a guaranteed fit. See `Mechanical/README.md` for axes, assumed heights and reproduction steps.

## 7. Aircraft: balance, thrust and control authority

**CG recommendation:** balance on m0nke7’s marks on the undersides of the wings, with the chosen pack secured, canopy fitted, all wiring installed and aircraft ready to fly [12,13]. Support both marks equally and check lateral balance. If the marks are missing, confirm their position from the exact model revision before proceeding. Do not substitute a generic quarter-root-chord rule, another F-16XL design or a guessed nose distance. Move and restrain the pack rather than using reflex to hide a tail-heavy model. Mark each acceptable pack position separately.

The creator’s published images and part bounds were available, but the aircraft STEP download was blocked. **No STEP-derived center of gravity, aerodynamic center, wing area or stability margin was verified.** The four published fuselage section lengths sum to about 848 mm before accounting for joints. A rough panel-based span estimate is 575–585 mm. Neither number is a measured assembled dimension. The listed elevon bounding box is approximately 131.89 × 11.94 × 62.51 mm. The creator used a different 50 mm EDF and a 1500 mAh 4S pack. A printed outline alone would not establish the optimal CG of this particular build.

### Mass and thrust decision

Use a scale on the finished aircraft. The figures below assume the 730 g already includes all equipment except the pack. If the ESC, ER6, wiring, glue or hardware is missing from that mass, add it. The lighter pack row is a comparison, not a product recommendation.

| Dry + pack | Flying mass | Loading **if** area is 16 dm² | T/W at 900 gf | T/W at 800 gf |
|---|---:|---:|---:|---:|
| 730 + 130 g | 860 g | 53.75 g/dm² | 1.047 | 0.930 |
| 730 + 180 g | **910 g** | **56.88 g/dm²** | **0.989** | **0.879** |

The 900 gf and about 40 A figures are **planning values** from a secondary listing for an XFly XF-DFS002 50 mm 4S 4600 KV unit, not test data for your motor [14]. The 800 gf case illustrates possible installed losses, not a prediction. Measured static thrust in gram-force divided by flying mass in grams gives the ratio. Per the designer’s criterion, **at 910 g require measured installed thrust above 910 gf**, with real margin for measurement uncertainty, battery sag and local conditions. A ratio just over one does not establish a safe launch. At 860 g the theoretical margin is also small.

Use a proper guarded thrust fixture and suitable electrical instruments with an experienced EDF operator, complete intake and exhaust, the intended pack and clear intake/exhaust zones. Do not hand-hold the aircraft for a full-power thrust test. Check thrust, current, voltage sag, cooling and vibration. Stop for excess current, heat, rub, loose structure or radio resets. If thrust is inadequate, investigate mass, duct obstruction and battery condition. Never overvolt a 4S system or compensate with larger control throws.

**Lift sensitivity, not a launch speed:** with hypothetical area `S = 0.16 m²`, sea-level density `ρ = 1.225 kg/m³`, `g = 9.80665 m/s²` and assumed maximum lift coefficient, the ideal level-flight relation is `V = √(2mg / (ρ S CLmax))`. Recalculate loading from measured projected planform area, using a consistent treatment of the center body.

| Mass | CLmax 0.8 | CLmax 1.0 | CLmax 1.2 |
|---|---:|---:|---:|
| 860 g | 37.34 km/h | 33.40 km/h | 30.49 km/h |
| 910 g | 38.41 km/h | 34.35 km/h | 31.36 km/h |

The coefficients are unmeasured. A cranked delta’s vortex lift, trim, control deflection and launch attitude make these estimates unsuitable as flight targets. Check the FusRock PLA Aero Pro layer bonds, spars/joints, hinge security, servo mounts, battery restraint and heat distortion. A 9 g metal-gear label does not establish available torque, centering or freedom from flutter.

### Bench settings, not validated maiden throws

| Setting | Initial firmware profile | What to measure |
|---|---|---|
| HI | 100% rate; 25% cubic expo for roll/pitch | Pitch weight 100%, roll 75%. Set actual travel with linkage and final endpoints. |
| LO | 65% rate; 35% expo | Less sensitivity and authority. Check that both surfaces still return precisely and have adequate authority. |
| Launch reflex | Off on startup; signed `Launch Trim` +6% when selected | Start with `R` off. Check for about 1 mm **up** only as a trial against known neutral. If not confirmed, leave it off. |

For a provisional bench comparison, a high-rate **18° pitch** setup with approximately linear linkages would imply about **13.5° roll**, about **12° low-rate pitch**, and roughly 1° additional reflex. These are engineering examples, not the designer’s recommended angles. First prove clearance at reduced travel. Obtain proven throws for this exact airframe or have an experienced delta EDF pilot evaluate the measurements before flight. Never assume the servo shaft angle equals the elevon angle.

Measure the perpendicular hinge-to-mark distance `r` and use `deflection = r × sin(angle)`. For **r = 62.51 mm only**, 6° ≈ 6.53 mm, 8° ≈ 8.70 mm, 10° ≈ 10.85 mm, 12° ≈ 13.00 mm, 13.5° ≈ 14.59 mm, 15° ≈ 16.18 mm and 18° ≈ 19.32 mm. The bounding box is not necessarily this lever arm. Record actual left/right deflections at the same spanwise stations. Measure neutral, pure pitch, pure roll and combined corners for both rates, with and without reflex.

**Battery planning:** if 75% of nominal capacity is used, `seconds = 0.75 × capacity in Ah × 3600 / average amperes`. A 1300 mAh pack gives about 140 s at 25 A or 88 s at 40 A; 1500 mAh gives 162 s or 101 s. A 40 A load corresponds to about 31 C or 27 C respectively. These are arithmetic scenarios, not a timer recommendation. Confirm actual current capability, sag, temperature and consumed capacity with the charger. The OLED timer measures armed time, not energy. Do not fly to cutoff or assume the 14 V indication guarantees reserve.

## 8. Bench acceptance record

Run in order. A failed or unperformed check stays open. Recheck after any firmware, receiver output, linkage or component change. Use a club technician’s scope or logic analyzer if needed; these are test instruments, not extra parts for the handset.

- [ ] **Cold boot:** battery-only and USB-only separately; all controls released, then left click held at power-up. Each boot remains disarmed. Confirm stable supplies, no connector heating, no resets or clipped ADC travel, including with RF transmitting.
- [ ] **Control lock:** with motor phases disconnected, confirm high throttle, short click, overlong click, throttle moved during the click, menus and calibration cannot arm. A deliberate idle sequence arms. First subsequent press cuts at any throttle. Spring return gives zero. No self-arm after a restart.
- [ ] **PWM:** measure ER6 output 3 at idle, full and cut. Expect nominal 988, 2012 and 988 µs. Confirm 50 Hz, output 1/2 centers near 1500 µs and intended travel around 1000–2000 µs or tighter. Check actual endpoints after RF quantization. Reduce them if necessary. Confirm CH5 low/high independently if instrumented.
- [ ] **Surfaces:** verify §5 from behind the model, both rates, reflex direction and all corners. Run both servos simultaneously without stalling them. Check BEC voltage, absence of resets, mechanical clearance and return to center with the case closed.
- [ ] **Loss and recovery:** with motor disconnected, start linked and command non-idle. Turn off the handset. Verify CH3 goes to 988 µs and both elevons to intended neutral, not hold. Restore with handset disarmed. Also check receiver restart and local module loss separately under safe bench conditions; never pull live signal wires or remove a powered antenna. Power loss to the ER6 itself means no pulses, not a guaranteed failsafe pulse.
- [ ] **Telemetry:** confirm `RX` against a meter on 4S, check that a stationary voltage persists, and confirm missing telemetry is clearly indicated. Verify the TX voltage separately. Do not equate a good downlink with measured RF margin.
- [ ] **Timing:** at 250 Hz, capture GPIO21 and the OLED clock together. Decode 921600 8N1, identify 26-byte `EE 18 16` RC frames separately from parameter requests. Inspect interval distribution and worst gap over several minutes with active display, stick changes and disarmed menu traffic. Repeat for 500 Hz before using it. Expect nominal 4000/2000 µs with timing corrections. Investigate gaps correlated with display transfers, missed frames, increasing CRC errors or unexplained slips. No zero-jitter guarantee was measured.
- [ ] **Final checks:** finish rotor-safe calibration, reassemble and inspect the EDF, then perform controlled power, load and range checks at a lawful flying site with an experienced pilot. Follow the actual RF hardware’s range-test procedure. Check both antenna orientations, controls and telemetry with propulsion off and under safely restrained load. Verify measured thrust margin, weight, CG marks and control throws. No maiden until these checks pass. Fly within visual line of sight and applicable local rules.

Normal start: antenna on, handset first, **DISARMED**, throttle idle, aircraft power, check link and surfaces, arm only when clear. Normal shutdown: idle, press cut, confirm disarmed, disconnect flight pack first, then switch off the handset.

## 9. Engineering and verification record

**What changed in v2.0.** Three capabilities were added without touching the safety core. (1) **Model profiles**: settings live in four NVS slots as versioned, checksummed envelopes (`MNP1`), loaded and switched only while disarmed; a corrupt or wrong-version blob is rejected rather than misloaded. Saving any settings row persists the whole active profile. The active slot is shown and switchable as the "Model" row at the top of the radio settings menu. (2) **USB bench CLI**: line commands (`status`, `log`, `model N`, `save`, `reset N`, `passthrough [baud]`) on the CDC console; every mutating command is refused while armed. (3) **UART passthrough**: on `passthrough`, the CRSF task stops producing RC and config frames and pumps bytes verbatim between USB and the module UART at the requested baud, so the ExpressLRS module can be flashed over the handset's own USB. Exit is the BOOT button; the LED strobes the whole time and no RC leaves the handset until the bridge ends. While the bridge is up the CLI never reads the stream, so binary uploads cannot be corrupted by an in-band escape.

**What changed in v1.x.** The original Arduino project contained blocking startup/calibration delays and physical screen flushes in the application path. Just redrawing less often does not shorten a flush. A 360-byte monochrome frame at 400 kHz needs at least 8.1 ms of wire time with ACK bits, and a 1024-byte frame about 23.0 ms before overhead. Both exceed a 2 ms period. The new sketch sends the boot logo before radio startup; afterward a priority-1 display worker owns `sendBuffer()`. The UI attempts a RAM render at most every 100 ms and skips busy frames. The priority-6 radio task owns `Serial0` and never waits on the display semaphore. These are tasks on a **single-core** C3, not independent processors.

**Control path.** Each axis takes ten ADC reads, rejects the minimum and maximum and averages the other eight. The optional Q8 EMA starts at the first sample and takes 25% new input per update. Calibration scales each side separately to ±1024; the default ±25 deadband is 2.44% of half travel, with remaining travel rescaled. Throttle uses an idle zone of at least 16 counts. Expo blends linear and cubic response. The mixer computes `Left = Pitch + Roll`, `Right = Pitch − Roll` after weights and optional pitch bias, then divides both by the same peak factor if a corner would exceed travel. That preserves their ratio before individual inversion, endpoint scaling and trimmed clamping. This is informed by ArduPlane’s channel mixer, not a port of its sign convention or flight code [15].

**Output and safety.** Surface outputs use 992 ±800 counts maximum (192–1792, nominal 1000–2000 µs). CH3 uses 172–1811 with no raised idle or trim. CH5 is 172/1811, CH6 flags LO and CH7 flags reflex, CH8–16 are low. A fresh snapshot is published by queue. If its age exceeds 50 ms the radio task centers CH1/2/4 and cuts CH3/5. A trip remains inhibited until a fresh disarmed snapshot and local connection return. Loss of valid local frames for over two seconds also inhibits the motor; it is not the ER6 failsafe. If the whole C3 or UART stops, software cannot continue transmitting a cut. The receiver must independently handle loss.

**Timing and protocol.** The 26-byte CRSF packet uses address `0xEE`, length 24, type `0x16`, 16 little-endian 11-bit channels and CRC-8 polynomial `0xD5` over type and payload [16,17]. One frame occupies about 282 µs at this UART rate. The radio sends RC first, then at most one queued configuration packet while disarmed. A one-shot timer and absolute deadline avoid accumulating ordinary loop delays. The RX state machine accepts fragmented frames, processes at most 64 bytes per call and abandons partial data after a 12 ms gap.

The CRSFShot feedback path uses `0x3A` RADIO_ID, destination `0xEA`, source `0xEE`, subtype `0x10`, length at least 13. The interval and signed phase arrive in tenths of a microsecond. The scheduler wraps phase to the shorter direction, bounds each correction and consumes the applied offset, following the EdgeTX timing approach [18,19]. It falls back to a 2000 µs handset interval after one second without sync. This does **not** change the module’s RF setting. `TX SYNC` means recent timing packets, not proof of phase lock. Diagnostics `us` is nominal period, `Late` peak scheduled wake lateness in µs, `Slip` deadline resynchronizations and `CRC` rejected frame checksums since startup. These counters do not measure end-to-end servo latency.

**Telemetry and menu limits.** `0x14` link stats expire after one second. `0x08` reads big-endian decivolts, deciamps, 24-bit mAh and percent if present. Battery freshness is 6.5 s to accommodate the upstream 5 s unchanged-voltage interval [20]; module timeout also invalidates it. Missing downlink alone does not command an airborne motor cut. The menu speaks CRSF parameters, not Lua. It has 48 slots, up to 24 choices per field and 300 bytes of reassembly. Unsupported entries may be hidden; missing records can leave discovery at `Loading...`. Use the actual device WebUI or its supported configuration route and verify settings after reboot. BLE was removed from this flight profile. EdgeTX, ArduPilot, INAV, Betaflight, Mission Planner and QGroundControl are not installed or needed for this direct-PWM aircraft.

### Reproducible evidence

| Tested build | Flash used / 1,310,720 B | Global RAM / 327,680 B | Static remainder |
|---|---:|---:|---:|
| `OLED_OPTION_1`, 72×40, supplied | 400,588 B (30%) | 128,568 B (39%) | 199,112 B |
| `OLED_OPTION_2`, 128×64 offset | 400,722 B (30%) | 129,240 B (39%) | 198,440 B |

Arduino CLI 1.6.1, Espressif ESP32 core 3.2.0, RISC-V GCC 14.2.0, U8g2 2.36.19. These are actual target compiles, not hardware execution. Static remainder must also support tasks, stack, queues and heap. From the extracted source package on a development computer with those tools installed:

```sh
arduino-cli compile -j 6 -b esp32:esp32:esp32c3:CDCOnBoot=cdc ESP32C3-TX
bash tests/run.sh
```

The Linux host suite compiles the production mixer, configuration, CRSF and parameter code under C++17 with warnings as errors, AddressSanitizer and UndefinedBehaviorSanitizer. Serial/time and Preferences are mocks, not real flash or UART. All ten test groups passed, including all 256 single-byte CRC cases, 10,000 × 16 channel packings, fragmented/corrupt telemetry, 250/500 Hz correction and wraparound, 38 settings slots, calibration math, four stick modes, 66,049 endpoint combinations, button and stale-input lock tests, and the model-profile suite (slot round-trip, cross-slot copy, factory reset, envelope tamper/magic/version rejection, name truncation safety). It replayed **27 original 3.6.3 ISM2G4 parameter frames into 21 menu slots**, including multi-chunk choices, after a synthetic device introduction. Logs and original replay fixture accompany the source. The host suite does not exercise FreeRTOS scheduling, actual NVS, OLED rendering, radio propagation, ESC response or flight dynamics.

## References and evidence limits

1. [dbloemhard — ESP32_Transmitter_for_ELRS, base bb377a2](https://github.com/dbloemhard/ESP32_Transmitter_for_ELRS/tree/bb377a29be1dbd389aec5c9a9aa75063d75a64e4). Includes `hardware.h`, `Assets/PCB/NanoTX_Kicad_files.zip`, assembly notes, case meshes and the ELRS parameter capture.
2. [ExpressLRS — official hardware target database, snapshot 98f6e5d](https://github.com/ExpressLRS/Targets/blob/98f6e5df1f21197953ae576a04840b121afa05ec/targets.json).
3. [ExpressLRS — 3.6.4 release notes](https://github.com/ExpressLRS/ExpressLRS/releases/tag/3.6.4).
4. [ExpressLRS — 4.0.0 compatibility and arming changes](https://github.com/ExpressLRS/ExpressLRS/releases/tag/4.0.0) and [release history](https://github.com/ExpressLRS/ExpressLRS/releases).
5. [ExpressLRS — 4.1.0 release notes](https://github.com/ExpressLRS/ExpressLRS/releases/tag/4.1.0).
6. [ExpressLRS Web Flasher — RX-as-TX choices](https://github.com/ExpressLRS/web-flasher/blob/4125a4e07d37ce1e872bb562ebd4286e6fd143f9/src/components/RXasTX.vue).
7. [ExpressLRS — binding](https://www.expresslrs.org/quick-start/binding/).
8. [ExpressLRS — transmitter preparation and arming modes](https://www.expresslrs.org/quick-start/transmitters/tx-prep/).
9. [ExpressLRS — PWM mapping, startup and failsafe behavior](https://www.expresslrs.org/hardware/pwm-receivers/).
10. [RadioMaster — ExpressLRS PWM receiver setup and configuration](https://radiomasterrc.freshdesk.com/support/solutions/articles/64000308559-expresslrs-pwm-receiver-setup-and-configuration-guide).
11. [Hobbywing — Skywalker V2 ESC manual, specifications and calibration (PDF)](https://www.hobbywing.com/en/uploads/file/20230321/69381b562c41439ee4451c7152905f10.pdf).
12. [m0nke7 — RC F16XL 50 mm EDF, Cults3D description and part bounds](https://cults3d.com/en/3d-model/game/rc-f16xl-50mm-edf).
13. [m0nke7 — Thingiverse model 7256371](https://www.thingiverse.com/thing:7256371). No aircraft STEP is included or claimed as analyzed.
14. [XFly XF-DFS002 — secondary product reference](https://pt.manuals.plus/asin/B09FS4PY23). Planning only; not a substitute for testing this fan and duct.
15. [ArduPilot — ArduPlane servo mixer reference](https://github.com/ArduPilot/ardupilot/blob/20bbcc05f6480fa4c62f1ad2f92ba7074d2a0ed7/ArduPlane/servos.cpp).
16. [Team BlackSheep — CRSF protocol specification](https://github.com/tbs-fpv/tbs-crsf-spec/blob/main/crsf.md).
17. [ExpressLRS — CRSF channel and pulse definitions](https://github.com/ExpressLRS/ExpressLRS/blob/593b24aac31513faa7eaf452835dd6877de16800/src/include/crsf_protocol.h).
18. [ExpressLRS — handset timing frames](https://github.com/ExpressLRS/ExpressLRS/blob/593b24aac31513faa7eaf452835dd6877de16800/src/lib/Handset/CRSFHandset.cpp).
19. [EdgeTX — ModuleSyncStatus timing adjustment](https://github.com/EdgeTX/edgetx/blob/29673f6cd09825fce5222fd304079a5e7b3bbd7f/radio/src/telemetry/telemetry.cpp) and [CRSF telemetry decoder](https://github.com/EdgeTX/edgetx/blob/29673f6cd09825fce5222fd304079a5e7b3bbd7f/radio/src/telemetry/crossfire.cpp).
20. [ExpressLRS — analog battery telemetry cadence](https://github.com/ExpressLRS/ExpressLRS/blob/593b24aac31513faa7eaf452835dd6877de16800/src/lib/AnalogVbat/devAnalogVbat.cpp).
