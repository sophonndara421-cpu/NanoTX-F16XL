# NanoTX F-16XL — Safety Audit (2027-01-01)

Scope: arming, failsafe, mixing, throttle, stick reading. Severity convention:
CPU = Catastrophic, H = Hazardous, MJ = Major, MIN = Minor.
Each finding states mechanism, trigger and visible failure. Suspicions that did
not survive verification are listed at the end under "Checked and cleared" —
they are recorded so the same ground is not re-investigated later.

## Findings

### A1 — Failsafe neutral (992) ignores subtrim (MIN)
`flight::surface()` (flight.h:91-97) rests at `992 + 800*subTrim/100` on a centered
stick; `Guard::apply()` (flight.h:153) forces `992` on A/E/R when the output
snapshot is stale. A trimmed model sees a small surface step when the guard trips
(≤160 counts ≈ 0.4 ms at 100% subtrim).
Trigger: subTrim≠0 + failsafe trip. Impact: minor trim jump on trip, one-time.
Fix (optional): make the Guard's stale value `992 + 800*subTrim[ch]/100`.

### A2 — Arm eligibility can persist ≤2 s after module UART silence (MIN)
`CRSF::crsfReadTelemetry()` (crsf.cpp:403-410) keeps `moduleConnected=true` for
2000 ms after the last valid frame. Arming eligibility (ESP32C3-TX.ino:275) tests
`state.module` only, so a module that dies silently (no downlink) can still be
"connected" for up to 2 s: the pilot can arm into a dead UART. Motor output would
flow to a module that transmits no RF; the ExpressLRS receiver's own failsafe
covers the air side. Trigger: module UART death within the 2 s window + arm.
Impact: brief arming against a silent module; no RF output results. Fix
(optional): require `state.telemetry` or a shorter moduleConnected timeout for
arm eligibility.

### A3 — One pre-queued ELRS command can transmit during a trip (INFO)
`radioTask` sends a config packet whenever the guarded snapshot shows
`AUX1==172` (ESP32C3-TX.ino:84-87). While armed, `Guard` forces AUX1 to 172 on a
trip, so any command queued just before the trip (loop stops queueing once armed;
trip disarms within ~1 loop) goes out as one extra 8-byte UART packet in place of
one RC frame. In practice the command queue is empty while armed, so this needs
a disarmed-then-instant-trip coincidence. No action needed; documented for
completeness.

### A4 — AUX2/AUX3 hold pilot state through failsafe (by design, verify intent)
`Guard::apply()` forces only AUX1 (arm) and THR to 172 on trip/staleness. AUX2
(low-rate) and AUX3 (reflex) keep transmitting the pilot's last switch state
through a failsafe. Both are safe positions (reduced throw; pitch-up reflex bias),
and the receiver failsafe will hold whatever frame was last received. Confirm this
is intended; if a future model type finds reflex hazardous, gate AUX3 with trip
as well.

## Checked and cleared (verified safe, no finding)

- **Module loss disarms the handset.** `ArmLock::update()` resets on `!eligible`
  (flight.h:127), and `eligible` includes `state.module`. Initial suspicion that
  armed state survived module loss was wrong — motor cannot resume without the
  full arm sequence (press 300–1500 ms, 500 ms pre-idle, throttle idle).
- **Trip cannot latch while armed.** Trip forces AUX1→172 → next loop's
  `eligible=false` → ArmLock resets → mix emits AUX1=172 → guard clears trip only
  when fresh+connected. Re-arming requires module connected, calibrated,
  MAIN_PAGE, 500 ms stick idle, 300–1500 ms press, throttle idle at press and
  release.
- **Throttle output math.** Armed: `172 + 1639*t*endpointHigh/102400` with
  `t=curve(demand())∈[0,1024]` → exact 1811 max at 100% endpoint; disarmed: 172.
  `endpointHigh[THR]=0` disables motor output entirely; no menu path sets THR
  subtrim or THR low endpoint (config.cpp:250-272 skips them).
- **Elevon mix rescale.** `peak=max(1024,|left|,|right|)` keeps combined commands
  ≤±1024 before `surface()`, so elevon outputs stay in 192..1792 for all 66049
  endpoint/subtrim combinations (host-tested).
- **Stick reading.** 10-sample trimmed mean, signed axis scaling with
  asymmetric spans, EMA filter (q8 init on first sample), arm-idle check uses
  BOTH the filtered and unfiltered values, so an ADC spike cannot sneak a
  non-idle throttle past the arm gate in the filtered path.
- **Calibration.** Held-at-boot cannot arm; calibration failure leaves
  `calibrated=false` → all axes return 0 → surfaces neutral 992, no arm.
  Failed calibrations are not persisted.
- **Watchdog.** loop() and radioTask both subscribed; 3 s timeout, panic.
  Display task intentionally not subscribed (render never blocks on I2C).
