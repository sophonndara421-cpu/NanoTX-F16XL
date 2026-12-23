# NanoTX mechanical fit study

Local-only hobby mechanical package. **Not a verified fit, production CAD, electrical approval or flight-ready design.** Original enclosure/board meshes are real project assets; electronics are labeled approximate envelopes, not measured vendor models. No components have been added to the proposed build.

## Files

- `Populated_assembly.stl`: 26,040 triangles; original PCB-version top, bottom and spacer, actual bare-board mesh, both RS13 PS5 TMR joystick envelopes, ESP32 C3 OLED, Cyclone nano RX-as-TX, TPS63802 module and the two existing resistor envelopes. This is a multi-body visualization STL, **not a fused printable part**.
- `Populated_assembly.obj` and `Populated_assembly.mtl`: identical geometry with 18 named objects and colors. Keep them together. Object names ending `ENVELOPE` are approximate. OBJ/STL units must be interpreted as **millimetres**.
- `Assembly_multiview.png`: front, rear, isometric and side interior views. Shells hidden deliberately to reveal parts; assembly files include both shells. `Shell_registration_check.png` shows original shell silhouettes after registration. These views were opened and visually checked, not merely exported.
- `Bare_board_original.stl`: byte-for-byte copy of `/tmp/kicad_audit/pcb.stl`, retaining its original coordinates. `Bare_board_registered.stl`: same triangles translated into this study. `Bare_board_source.kicad_pcb`: copied audit board, no edits.
- `Original_STLs/`: byte-identical copies of all local `Assets/*.stl` and `Assets/PCB/*.stl`, including original PCB top, bottom, spacer, stick holder, wired-build enclosure, buttons and cap options. They retain the original source coordinates; do not combine wired and PCB enclosure variants indiscriminately.
- `RS13_body_fit_gauge_13p35_13p55_13p75.stl`: new printable refinement, described below.
- `Assembly_manifest.json`: named-part bounds, transforms and confidence. `Mesh_checks.json`: numerical mesh checks. `build_mechanical.py`: reproducible local builder using NumPy and Matplotlib; run from this repository with `python3 Mechanical/build_mechanical.py`.

## Evidence and orientation

Inspected `Assets/Order of assembly.txt`, both `Ready for Assembly` photos, `Joysticks and ELRS connected.jpg`, project README, all PCB STLs and the audit KiCad file. The photos document the **wired predecessor**, not a dimensioned PCB-version TMR assembly. Their metal-cage joystick appearance does not verify the requested RS13 TMR sensor package.

The user-facing/front direction is **+Z**: shafts and OLED face the top cover; the rear/bottom shell is toward -Z. X runs along the two joysticks. The existing bare-board export already has Y opposite KiCad's screen coordinates; it is translated, **not mirrored again**. KiCad coordinates map to this study as `X = KiCad X − 167.9`, `Y = 134.66 − KiCad Y`. This retains the joystick footprint's 0°/180° opposing orientations. USB points toward -Y, consistent with the central shell access opening. OLED face placement is photo/window-informed and approximate.

The board mesh translation is `[-167.9, +134.66, +3.0] mm`. Top-shell translation is `[+126.439, +8.9, 0] mm`; bottom and spacer are unchanged. Top registration follows shell bounds and access apertures, not a measured physical datum. The overlapping top/bottom Z interval is the source lip region, not a Boolean collision result. Board support, mounting-hole coincidence and closure are **not certified**.

The old assembly instructions place the RF receiver against the rear shell, regulator between it and ESP32, and ESP32 on shelves; they warn of approximately 0.5 mm cap-to-ESP32 clearance and wires within the ESP32 footprint. The PCB study follows the audit's RF/regulator XY footprints below the raised ESP32 rather than copying the wired stack literally.

## Dimensions and assumptions (mm)

| Item | Dimensions or heights | Confidence |
| --- | --- | --- |
| Original PCB bottom shell | 80.811 × 32.800 × 12.400 | Measured source mesh, not physical measurement |
| Original PCB top shell | 80.765 × 32.665 × 9.598; Z 11.403–21.001 | Measured source mesh |
| Actual bare-board mesh | 75.706 × 25.500 × **1.510** | Measured mesh; KiCad instead specifies **1.600** |
| Original spacer | 14.800 × 23.800 × 7.690; Z 4.510–12.200 | Measured asymmetric U-profile; about 1 mm rails |
| RS13 central cages, both | 13.150 × 13.150 × 12.100; bottom Z 4.510 | XY derived from PS5 footprint; height and sensor bulges assumed |
| Neutral shafts | Ø4.6; Z 14.500–26.100 | Approximate; no full-throw or cap swept-volume model |
| ESP32 C3 board | 20 × 25 × 1.6; underside Z 12.200 | XY from footprint; height/stack approximate |
| OLED carrier / active face | 12 × 11 × 3.1 / 10 × 6 × 0.2 | Approximate, not datasheet dimensions |
| Cyclone nano populated envelope | 11.2 × 18.2 × 3.5; Z 4.650–8.150 | XY from generic Nano RX footprint; **not verified Cyclone dimensions** |
| TPS63802 populated envelope | 10.3 × 7.6 × 3.5; Z 4.650–8.150 | XY from source module footprint; exact purchased module unverified |
| Existing resistors | 3.6 × 1.6 body; 5.08 pitch in KiCad | Source R1=10k, R2=20k; leads not modeled |
| Full study bounds | 80.811 × 33.460 × 26.100 | Includes assumed USB projection and neutral shafts |

RF envelope extends to Y 58.66 versus PCB edge Y 57.85; USB extends to Y 28.04 versus shell edge Y 28.70. These projections are assumptions to inspect, not guaranteed clearances. The RF envelope also reaches the original spacer's short right rail near X -34.9 to -33.9, Y 40.46 to 41.40: **potential interference**. Do not remove material based only on these approximate boxes. The preserved spacer is not asserted to fit the requested parts; hence a low-risk separate gauge is supplied instead of an unsubstantiated relieved replacement.

## Print the RS13 body gauge first

The new STL contains three separate, closed rectangular ring gauges, left-to-right in +X order: **13.35, 13.55, 13.75 mm square openings**. Each has 3 mm walls and 2 mm thickness. These compare +0.20, +0.40 and +0.60 mm total width clearance against the source footprint's 13.15 mm cage assumption, not against a verified RS13 drawing. Overall print footprint is 65.55 × 19.75 mm.

Print flat, Z=0 on the bed, at 100% scale, preferably 0.2 mm layers; no supports needed. A normal PLA test is sufficient. The smallest opening is the lowest-X ring; keep that orientation or mark the rings after printing. Verify openings with calipers because printer shrinkage, first-layer flare and extrusion affect them. Test only the unobstructed square upper cage region before wiring/soldering; stems, sensor protrusions, tabs and pins are **not** included in this gauge. If protrusions prevent sliding the ring down, use it as a comparator against caliper measurements rather than forcing it. It is not a joystick mounting bracket, stem gauge or electrical part.

## Repaired bottom-shell print candidate

`Bottom_repaired.stl` is a separate candidate derived from `Original_STLs/NanoTX PCB Version Bottom.stl` by deleting only the exactly coincident, oppositely wound triangles **7129 and 7141 (zero-based original indices)**. The header and every retained triangle record, including stored normals and attributes, are preserved byte-for-byte. Reproduce with `python3 repair_bottom.py` from this directory (NumPy required); it guards the source SHA-256, checks the pair, and prints before/after checks. It writes only the repaired STL. Originals and all assembly outputs remain unchanged; the assembly still includes the unrepaired original bottom. The builder now reads the preserved local bare-board STL instead of requiring `/tmp/kicad_audit`; it was not run for this repair.

The candidate has **10,740 triangles, 5,362 vertices and 16,110 edges**: one connected closed component, all edges incident to exactly two faces, no duplicate faces, boundary/non-manifold edges, non-manifold vertex links, winding conflicts, nonfinite coordinates or zero-area triangles. Exact-coordinate and five-decimal analysis agree (no coordinates are welded in the output). Bounds and dimensions remain unchanged at **80.811 × 32.800 × 12.400 mm**; signed volume remains **+7,084.522937 mm³**, consistent with outward winding. Euler characteristic is -8 (genus 5). Four retained stored normals differ from geometric normals by more than 1°, but none oppose the winding; they were deliberately not rewritten. These are topology/export checks, **not** a self-intersection, wall-thickness, clearance or physical-fit certification. Import as millimetres at 100% scale, inspect the slicer's layers/supports and test fit before use; no assembly substitution or fit improvement is implied.

## Optional decoupling space, without adding parts

No capacitors or additional electronics are included in the geometry or required BOM. If a later electrical review calls for optional decoupling, candidate placement is directly across the **TPS63802 output/GND connections** and the **ESP32 supply/GND connections**, using the shortest possible loop, preferably below the ESP32 rather than beside a moving cap. The modeled module top is Z 8.15 and ESP32 underside Z 12.20, giving a nominal 4.05 mm envelope gap in regions not occupied by the spacer; this is **not verified usable component clearance**. RF supply/GND may also be a candidate only if the exact module pinout, existing onboard capacitors and insulation are checked. There are no new capacitor footprints or verified net assignments in this package. Do not infer voltage rating, capacitor value, stability or wiring from a mechanical envelope.

## Checks and limitations

Bare-board and gauge meshes have no nonfinite coordinates, degenerate triangles or edges with incidence other than two after a five-decimal vertex weld. The assembly has no nonfinite coordinates or degenerate triangles; its single non-manifold edge is inherited from the original bottom-shell STL. Original top/spacer/board pass that edge-incidence check. Original files and the bare-board copy were byte-compared successfully. These checks establish export integrity only, not collision-free assembly or printable enclosure suitability.

Colors: gray = source shell/joystick cage envelope; green = actual board; purple = ESP32 envelope; dark = OLED/shafts; blue = RF envelope; red = converter; gold = sensor regions/spacer/resistors. PNG rendering is an engineering overview with simple depth ordering; use the named OBJ objects for detailed inspection.

Before printing an enclosure or applying power, measure the exact RS13 variant including TMR protrusions, bottom pins and full travel; measure the exact C3/OLED board, Cyclone RX, TPS63802 board and connector height; confirm orientation, hole centers and the 0.09 mm board-thickness discrepancy; check screen/button/USB alignment, spacer/RF interference, insulation, antenna slack, strain relief and screw engagement. Avoid pressure on the OLED, modules or solder joints. Tape, heat-shrink, wiring, antenna cable, battery, screws, caps, button actuators and moving swept volumes are not modeled in the populated study; source printable options are retained separately. No flight, RF performance, electrical safety or fit promises are made. Firmware and all source assets remain untouched.
