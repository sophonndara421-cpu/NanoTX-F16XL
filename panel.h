// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <cstdint>

// PanelGate: pure, host-testable policy for the OLED's offline/online
// lifecycle. A dead or stuck panel must never stall sticks, arming or CRSF —
// those live on other tasks and never touch I2C — and it must not hammer the
// bus with doomed flushes 10x a second every second. The gate holds only
// cadence and init policy; the caller probes (silent, cheap), flushes only on
// a successful probe, and re-initialises the panel once it comes back.
struct PanelGate {
    static constexpr uint32_t REPROBE_MS = 5000; // offline retry cadence
    static constexpr uint8_t  FAIL_LIMIT = 3;    // consecutive failed probes -> offline

    bool online = false;     // panel trusted alive; cadence flag only, NOT the per-tick flush gate
    uint8_t failures = 0;    // consecutive failed probes
    uint32_t nextProbe = 0;  // earliest next probe when offline

    // Should the caller spend an I2C probe this tick? A panel believed alive is
    // probed before every flush (~25 us at 400 kHz, silent on failure); a panel
    // believed dead is re-probed only on the slow cadence, so a dead bus sees
    // one tiny address test every few seconds instead of a flush storm.
    bool probeDue(uint32_t now) const { return online || int32_t(now - nextProbe) >= 0; }

    // Feed a probe result. Returns true when the panel needs (re)initialisation,
    // i.e. on the first success after boot or after going offline.
    // The per-tick flush decision is the probe result itself: the caller flushes
    // only when the probe that just ran succeeded. A failed probe means "skip
    // this tick's flush"; FAIL_LIMIT consecutive failures take the panel
    // offline and flushes stay off until a later probe passes.
    bool probe(bool ok, uint32_t now) {
        if (ok) {
            const bool needInit = !online;
            failures = 0;
            online = true;
            nextProbe = now + REPROBE_MS;
            return needInit;
        }
        if (failures < FAIL_LIMIT) ++failures;
        if (failures >= FAIL_LIMIT) online = false;
        nextProbe = now + REPROBE_MS;
        return false;
    }
};

// SSD1306 default 7-bit address; the same one U8g2 derives from 0x078.
constexpr uint8_t PANEL_I2C_ADDR = 0x3C;
