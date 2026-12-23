# NanoTX F-16XL — private review copy

This is a modified version of [dbloemhard/ESP32_Transmitter_for_ELRS](https://github.com/dbloemhard/ESP32_Transmitter_for_ELRS), originally based on kkbin505's SimpleTX. Original attribution, notices and the complete GPL licence are retained. The firmware is GPL-3.0-or-later; see `LICENSE` and the source headers. Included original assets retain their upstream notices.

Modified on 23 December 2026 for Sudu Lui's ESP32-C3 OLED PCB, RS13 TMR sticks, Cyclone 2.4 GHz RX-as-TX, RadioMaster ER6 PWM receiver and two-elevon F-16XL. Changes were prepared by Manus at the user's request. They include elevon mixing, guarded spring-centered throttle, filtering, independent OLED scheduling, CRSF telemetry/timing, native tests and mechanical fit-study files. Read [NanoTX-Guide.md](NanoTX-Guide.md) before assembly or flashing.

## Source provenance

- Upstream base: `bb377a29be1dbd389aec5c9a9aa75063d75a64e4`.
- Verified local release: `8618ec3f36d9ccf2e2ac7ad41ff248fc214a36e6`.
- Original local branch: `manus/elrs-compat-hardening`.
- This repository imports that release as a clean snapshot. Git commit IDs differ; the firmware, tests, guide, CAD and original licence are unchanged. This notice is the only additional file. The original local repository is preserved.

## Review and use

The complete sketch compiled for both OLED profiles and the host regression tests passed. Build and test records are in `Verification/`; repeat native tests with `bash tests/run.sh`. This is a bench release, not flight clearance. Hardware, RF, failsafe, installed thrust, CG and mechanical fit require physical verification. There is no warranty.

The repository is private for access control, not relicensed as proprietary software. The GPL permits private modification and use. Copies shared with others must retain applicable GPL notices and rights; do not impose additional restrictions on their GPL rights. No collaborators are invited automatically. Do not commit binding phrases, Wi-Fi credentials, access tokens or personal secrets.
