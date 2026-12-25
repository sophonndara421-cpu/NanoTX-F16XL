#pragma once
/*
 * This file is part of ESP32C3-TX
 *
 * ESP32C3-TX is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * ESP32C3-TX is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 * <http://www.gnu.org/licenses/>.
 */

#include <vector>
#include "params.h"

//#define USE_M7

/*
 =======================================================================================================
 Simple TX CONFIG OPTIONS (comment out unneeded options)
 =======================================================================================================
 */
// Define hard-coded gimbal reverse (uncomment to reverse that channel) - can also be configured in handset settings
#define RIGHTX_REVERSE
//#define RIGHTY_REVERSE
//#define LEFTX_REVERSE
#define LEFTY_REVERSE

// Active buzzer only plays one tone (often used on Flight controllers as a beeper)
// Can also use a vibrator motor
//#define ACTIVE_BUZZER

//----- Voltage monitoring -------------------------
// Define battery warning voltage
#define VOLTAGE_SCALE 454
#define WARNING_VOLTAGE 3.7 // 1S Lipo 3.7v per cell
#define BEEPING_VOLTAGE 3.5 // 1S Lipo 3.5v per cell
#define ON_USB          1.0 // On USB power / no battery

#define AUX_LONG_PRESS  1000  // default 1s press for enabling/disabling aux 3 (can be changed in handset settings)
#define BTN_LONG_PRESS  1500  // Used for long press of builtin button (hardcoded)
#define BTN_SHORT_PRESS 100   // Used for debounce of builtin/joystick buttons (hardcoded)

// Filter coefficient: Higher = smoother but more latency.
// A value of 2 (shifts by 2) means 25% new raw sample, 75% old history (~6ms @ 500Hz, ideal for RS13 TMR).
// Value of 3 shifts by 2^3 = 8 means 12.5% new, 87.5% old value
#define FILTER_SHIFT 2

// Model profiles: independent settings sets stored in NVS, switchable while disarmed.
#define MODEL_PROFILE_COUNT 4
#define MODEL_NAME_LEN 12

enum ChannelOrder {
    AIL,
    ELE,
    THR,
    RUD,
    AUX1, // (CH5)  ARM switch for Expresslrs
    AUX2, // (CH6)  low rate
    AUX3, // (CH7)  launch bias
    AUX4, // (CH8)
    AUX5, // (CH9)
    AUX6, // (CH10)
    AUX7, // (CH11)
    AUX8, // (CH12)
};

enum stickInputs {
    LEFTX,
    LEFTY,
    RIGHTX,
    RIGHTY,
    SW1,
    SW2,
    SW3,
};

struct HandsetSettings {
    uint8_t channelMode;
    bool adcFilter;
    uint16_t deadband;
    bool elevonMix;
    uint8_t rollWeight, pitchWeight;
    bool elevonInvL;          // Independent Left Elevon (CH1) servo reverse
    bool elevonInvR;          // Independent Right Elevon (CH2) servo reverse
    uint8_t lowRatePct;       // Dual-Rate Low throw percentage (default 65% for 4S EDF high-speed passes)
    uint8_t lowRateExpo;      // Dual-Rate Low expo percentage (default 35% for smooth high-speed pitch/roll)
    int8_t launchReflexTrim;  // Switchable Launch Reflex pitch bias in % (-20..+25%, default +6%, verify direction)
    uint16_t auxLongPress;
    uint16_t voltageScale;
    bool throttleCentered;
    uint8_t modelId;          // Active model profile slot, 0..MODEL_PROFILE_COUNT-1

    bool reverse[4];         // True = reversed for A, E, T, R
    uint8_t endpointLow[4];  // negative-throw endpoint, 0 to 100%
    uint8_t endpointHigh[4]; // positive-throw endpoint, 0 to 100%
    int8_t subTrim[4];       // CRSF-center trim, -20 to +20%
    uint8_t expo[4];         // Per-channel High-Rate expo, 0 to 100%
};

// Versioned, checksummed envelope for NVS persistence of one model profile.
// Bump MODEL_MAGIC/MODEL_VERSION whenever HandsetSettings layout or meaning changes;
// old or corrupt blobs are then rejected instead of silently misloaded.
inline constexpr uint32_t MODEL_MAGIC = 0x31504E4Du; // "MNP1" little-endian
inline constexpr uint16_t MODEL_VERSION = 1;
struct ModelRecord {
    char name[MODEL_NAME_LEN];      // User-visible model name, NUL-terminated
    HandsetSettings settings;
};
struct ModelEnvelope {
    uint32_t magic;
    uint16_t version;
    uint16_t bytes;
    ModelRecord rec;
    uint32_t checksum;
};

class Handset {
public:
    HandsetSettings globalSettings;
    ParamCollection handsetSettingsMenu;

    void loadGlobalSettings(bool initialize); // pass in true to rebuild from scratch, false will update existing entries
    void saveGlobalSettings();                // Saves the currently selected global settings menu item with the current edit value
    void executeSettingsCommand();            // Executes the currently selected command, eg reset all settings. Not currently used.
    void cancelSettingsCommand();             // Cancel the currently executing command. Not currently used.

    // Model profile management. All persistence calls must be made while disarmed.
    bool loadProfiles();                      // Read all slots + active-slot key from NVS
    bool switchProfile(uint8_t slot);         // Load slot 0..MODEL_PROFILE_COUNT-1 into globalSettings and remember it
    bool storeProfile(uint8_t slot);          // Write globalSettings into slot (with checksum)
    void factoryResetProfile(uint8_t slot);   // Restore one slot to firmware defaults (not persisted until storeProfile)
    const char* profileName(uint8_t slot) const; // "" when a slot has never been saved
    uint8_t activeProfile() const { return globalSettings.modelId; }
    bool profileExists(uint8_t slot) const { return slot < MODEL_PROFILE_COUNT && slotKnown[slot]; }

    bool addFolder(int idx, int parent, const char* label);
    bool addInfo(int idx, int parent, const char* label, const char* valueString);
    bool addChoiceParam(int idx, int parent, const char* label, const std::vector<const char*>& choices, int currVal, int min, int max);
    bool addNumericParam(int idx, int parent, crsfValueType type, const char* label, int currVal, int min, int max, int step, const char* units);

private:
    bool slotKnown[MODEL_PROFILE_COUNT] = {}; // True once a slot is loaded from or stored to NVS
    ModelRecord profileRam[MODEL_PROFILE_COUNT] = {};
    uint8_t activeSlot = 0; // Last switched-to slot, persisted under the "act" key
};

// Seal/verify the checksummed envelope shared by profile save and switch paths.
void sealModelEnvelope(ModelEnvelope &env, const ModelRecord &rec);
bool verifyModelEnvelope(const ModelEnvelope &env);
