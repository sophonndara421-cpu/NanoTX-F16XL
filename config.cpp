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

#include <Arduino.h>
#include <Preferences.h>
#include <string.h>
#include <vector>
#include "config.h"

static Preferences configPrefs; // Using a static local instance to avoid global namespace pollution
static const char* PROFILE_NS = "f16xl_v1";

// ---------------------------------------------------------------------------
// Model profile envelopes
// ---------------------------------------------------------------------------

static uint32_t fnv1a(const void *data, size_t len) {
    const uint8_t *p = static_cast<const uint8_t *>(data);
    uint32_t h = 2166136261u; // FNV-1a
    for (size_t i = 0; i < len; ++i) { h ^= p[i]; h *= 16777619u; }
    return h;
}

void sealModelEnvelope(ModelEnvelope &env, const ModelRecord &rec) {
    env.magic = MODEL_MAGIC;
    env.version = MODEL_VERSION;
    env.bytes = sizeof(ModelRecord);
    env.rec = rec;
    env.rec.name[sizeof(env.rec.name) - 1] = '\0';
    env.checksum = fnv1a(&env.rec, sizeof(env.rec));
}

bool verifyModelEnvelope(const ModelEnvelope &env) {
    if (env.magic != MODEL_MAGIC || env.version != MODEL_VERSION) return false;
    if (env.bytes != sizeof(ModelRecord)) return false;
    // Name must be NUL-terminated within its field and the stored slot in range.
    bool terminated = false;
    for (size_t i = 0; i < sizeof(env.rec.name); i++) {
        if (env.rec.name[i] == '\0') { terminated = true; break; }
    }
    if (!terminated) return false;
    if (env.rec.settings.modelId >= MODEL_PROFILE_COUNT) return false;
    return env.checksum == fnv1a(&env.rec, sizeof(env.rec));
}

// Firmware-default settings template, shared by first boot, switch to an empty
// slot and factory reset. Keep in sync with the menu defaults below.
static HandsetSettings defaultSettings() {
    HandsetSettings s{};
    s.channelMode = 2;
    s.adcFilter = true;
    s.deadband = 25;
    s.elevonMix = true;
    s.elevonInvL = false;
    s.elevonInvR = false;
    s.lowRatePct = 65;
    s.lowRateExpo = 35;
    s.launchReflexTrim = 6;
    s.rollWeight = 75;
    s.pitchWeight = 100;
    s.auxLongPress = AUX_LONG_PRESS;
    s.voltageScale = VOLTAGE_SCALE;
    s.throttleCentered = true;
    s.modelId = 0;
    for (int ch = 0; ch < 4; ch++) {
        s.reverse[ch] = false;
        s.endpointLow[ch] = 100;
        s.endpointHigh[ch] = 100;
        s.subTrim[ch] = 0;
        s.expo[ch] = (ch == AIL || ch == ELE) ? 25 : 0;
    }
    return s;
}

// ---------------------------------------------------------------------------
// Profile persistence
// ---------------------------------------------------------------------------

bool Handset::loadProfiles() {
    for (uint8_t slot = 0; slot < MODEL_PROFILE_COUNT; slot++) {
        slotKnown[slot] = false;
        profileRam[slot] = ModelRecord{};
    }
    ModelEnvelope env{};
    bool ok = true;
    if (!configPrefs.begin(PROFILE_NS, true)) return false;
    for (uint8_t slot = 0; slot < MODEL_PROFILE_COUNT; slot++) {
        char key[8];
        snprintf(key, sizeof key, "prof%u", unsigned(slot));
        size_t got = configPrefs.getBytes(key, &env, sizeof env);
        if (got == sizeof env && verifyModelEnvelope(env)) {
            profileRam[slot] = env.rec;
            profileRam[slot].name[sizeof(profileRam[slot].name) - 1] = '\0';
            slotKnown[slot] = true;
        } else if (got != 0) {
            ok = false; // present but wrong size or corrupt: report, keep defaults
        }
    }
    // Restore the last active slot so the handset powers up on the pilot's model.
    uint32_t stored = configPrefs.getUChar("act", 0);
    if (stored < MODEL_PROFILE_COUNT) activeSlot = uint8_t(stored);
    else activeSlot = 0;
    configPrefs.end();
    if (slotKnown[activeSlot]) {
        globalSettings = profileRam[activeSlot].settings;
        globalSettings.modelId = activeSlot;
    }
    return ok;
}

bool Handset::switchProfile(uint8_t slot) {
    if (slot >= MODEL_PROFILE_COUNT || !slotKnown[slot]) return false;
    globalSettings = profileRam[slot].settings;
    globalSettings.modelId = slot;
    activeSlot = slot;
    // Remember the choice across power cycles. Failure keeps the session
    // running on the new model; the next successful store re-syncs it.
    if (configPrefs.begin(PROFILE_NS, false)) {
        configPrefs.putUChar("act", slot);
        configPrefs.end();
    }
    loadGlobalSettings(false);
    return true;
}

bool Handset::storeProfile(uint8_t slot) {
    if (slot >= MODEL_PROFILE_COUNT) return false;
    ModelRecord rec{};
    rec.settings = globalSettings;
    rec.settings.modelId = slot;
    const char *nm = profileName(slot);
    strncpy(rec.name, nm[0] ? nm : "MODEL", sizeof(rec.name) - 1);
    rec.name[sizeof(rec.name) - 1] = '\0';
    ModelEnvelope env{};
    sealModelEnvelope(env, rec);
    if (!configPrefs.begin(PROFILE_NS, false)) return false;
    char key[8];
    snprintf(key, sizeof key, "prof%u", unsigned(slot));
    bool ok = configPrefs.putBytes(key, &env, sizeof env) == sizeof env;
    configPrefs.end();
    if (ok) {
        profileRam[slot] = rec;
        slotKnown[slot] = true;
    }
    return ok;
}

void Handset::factoryResetProfile(uint8_t slot) {
    if (slot >= MODEL_PROFILE_COUNT) return;
    bool wasActive = globalSettings.modelId == slot;
    profileRam[slot] = ModelRecord{};
    profileRam[slot].settings = defaultSettings();
    profileRam[slot].settings.modelId = slot;
    // The slot stays loadable: RAM now holds firmware defaults. The NVS copy,
    // if any, is stale until the next storeProfile(slot).
    slotKnown[slot] = true;
    if (wasActive) {
        globalSettings = profileRam[slot].settings;
        loadGlobalSettings(false);
    }
}

const char* Handset::profileName(uint8_t slot) const {
    if (slot >= MODEL_PROFILE_COUNT) return "";
    return slotKnown[slot] ? profileRam[slot].name : "";
}

// ---------------------------------------------------------------------------
// Settings menu
// ---------------------------------------------------------------------------

void Handset::loadGlobalSettings(bool initialize) {
    if (initialize) {
        // Fresh start: seed from the active profile if it exists, else defaults.
        handsetSettingsMenu.clearParams();
        uint8_t slot = globalSettings.modelId < MODEL_PROFILE_COUNT ? globalSettings.modelId : 0;
        globalSettings = slotKnown[slot] ? profileRam[slot].settings : defaultSettings();
        globalSettings.modelId = slot;
    }
    int idx = 0;

    // Menu Header goes into Index 0, assume this will return ok
    addInfo(idx, idx, "Radio Settings", "");
    idx++;

    // Active model profile slot. Switching happens in the Model menu, this
    // row shows which slot every other row edits.
    addChoiceParam(idx, 0, "Model", {"1","2","3","4"}, globalSettings.modelId, 0, MODEL_PROFILE_COUNT - 1);
    idx++;

    // Load standalone settings
    addChoiceParam(idx, 0, "Stick Mode", {"","Mode 1","Mode 2","Mode 3","Mode 4"}, globalSettings.channelMode, 1, 4);
    idx++;

    addChoiceParam(idx, 0, "ADC Filter", {"Off","On"}, globalSettings.adcFilter, 0, 1);
    idx++;

    addNumericParam(idx, 0, CRSF_UINT16,"Deadband", globalSettings.deadband, 0, 100, 5, " / 1024");
    idx++;

    addChoiceParam(idx, 0, "Elevon Mix", {"Off", "On"}, globalSettings.elevonMix, 0, 1);
    idx++;

    addChoiceParam(idx, 0, "Elevon InvL", {"Norm", "Rev"}, globalSettings.elevonInvL, 0, 1);
    idx++;

    addChoiceParam(idx, 0, "Elevon InvR", {"Norm", "Rev"}, globalSettings.elevonInvR, 0, 1);
    idx++;

    addNumericParam(idx, 0, CRSF_UINT8, "Low Rate", globalSettings.lowRatePct, 30, 100, 5, "%");
    idx++;

    addNumericParam(idx, 0, CRSF_UINT8, "Low Expo", globalSettings.lowRateExpo, 0, 80, 5, "%");
    idx++;

    addNumericParam(idx, 0, CRSF_INT8, "Launch Trim", globalSettings.launchReflexTrim, -20, 25, 1, "%");
    idx++;

    addNumericParam(idx++,0,CRSF_UINT8,"Roll Weight",globalSettings.rollWeight,0,100,5,"%");
    addNumericParam(idx++,0,CRSF_UINT8,"Pitch Weight",globalSettings.pitchWeight,0,100,5,"%");
    addNumericParam(idx, 0, CRSF_UINT16,"Long Press", globalSettings.auxLongPress, 300, 5000, 100, "ms");
    idx++;

    addNumericParam(idx, 0, CRSF_UINT16,"Volt Scale", globalSettings.voltageScale, 100, 2000, 5, "");
    idx++;

    // Channel folders; labels stay identical to the historical keys so saved
    // values round-trip, but persistence now goes through storeProfile().
    const char* folderLabels[4] = {"Ail/Roll", "Ele/Pitch", "Throttle", "Rud/Yaw"};
    const char* shortLabels[4]  = {"Ail", "Ele", "Thr", "Yaw"};
    char keyBuf[15];
    for (uint8_t ch = 0; ch < 4; ch++) {
        int currentFolderID = idx;

        addFolder(idx, 0, folderLabels[ch]);
        idx++;

        if (ch == THR) { // Throttle-specific settings
            addChoiceParam(idx, currentFolderID, "Center Idle", {"No","Yes"}, globalSettings.throttleCentered, 0, 1);
            idx++;
        }

        snprintf(keyBuf, sizeof(keyBuf), "%s Reverse", shortLabels[ch]);
        addChoiceParam(idx, currentFolderID, keyBuf, {"Normal","Reverse"}, globalSettings.reverse[ch], 0, 1);
        idx++;

        // No trim or raised idle endpoint allowed on the motor channel.
        if(ch!=THR) {
            snprintf(keyBuf, sizeof(keyBuf), "%s Low", shortLabels[ch]);
            addNumericParam(idx++,currentFolderID,CRSF_UINT8,keyBuf,globalSettings.endpointLow[ch],0,100,5,"%");
        }
        snprintf(keyBuf, sizeof(keyBuf), "%s High", shortLabels[ch]);
        addNumericParam(idx, currentFolderID, CRSF_UINT8, keyBuf, globalSettings.endpointHigh[ch], 0, 100, 5, "%");
        idx++;

        if(ch!=THR) {
        snprintf(keyBuf, sizeof(keyBuf), "%s Trim", shortLabels[ch]);
        addNumericParam(idx, currentFolderID, CRSF_INT8, keyBuf, globalSettings.subTrim[ch], -20, 20, 1, "%");
        idx++;
        }

        snprintf(keyBuf, sizeof(keyBuf), "%s Expo", shortLabels[ch]);
        addNumericParam(idx, currentFolderID, CRSF_UINT8,keyBuf, globalSettings.expo[ch], 0, 100, 5, "%");
        idx++;

        // Label must be less than 15 chars when combined with the short label "Ail " or "Thr "
    }
}

void Handset::saveGlobalSettings() {
    // Map the edited menu label back into the settings struct, then persist the
    // whole active profile so all values survive together, checksummed.
    const crsfParameter &param = handsetSettingsMenu.getCurrentParam();
    HandsetSettings &s = globalSettings;
    const int32_t v = handsetSettingsMenu.editValue;

    if (!strcmp(param.label, "Stick Mode")) s.channelMode = v;
    else if (!strcmp(param.label, "ADC Filter")) s.adcFilter = v != 0;
    else if (!strcmp(param.label, "Deadband")) s.deadband = v;
    else if (!strcmp(param.label, "Elevon Mix")) s.elevonMix = v != 0;
    else if (!strcmp(param.label, "Elevon InvL")) s.elevonInvL = v != 0;
    else if (!strcmp(param.label, "Elevon InvR")) s.elevonInvR = v != 0;
    else if (!strcmp(param.label, "Low Rate")) s.lowRatePct = v;
    else if (!strcmp(param.label, "Low Expo")) s.lowRateExpo = v;
    else if (!strcmp(param.label, "Launch Trim")) s.launchReflexTrim = v;
    else if (!strcmp(param.label, "Roll Weight")) s.rollWeight = v;
    else if (!strcmp(param.label, "Pitch Weight")) s.pitchWeight = v;
    else if (!strcmp(param.label, "Long Press")) s.auxLongPress = v;
    else if (!strcmp(param.label, "Volt Scale")) s.voltageScale = v;
    else if (!strcmp(param.label, "Center Idle")) s.throttleCentered = v != 0;
    else if (strlen(param.label) > 4 && param.label[3] == ' ' &&
             (!strncmp(param.label, "Ail", 3) || !strncmp(param.label, "Ele", 3) ||
              !strncmp(param.label, "Thr", 3) || !strncmp(param.label, "Yaw", 3))) {
        // Channel-scoped entries only: "Ail <field>", "Ele <field>", "Thr <field>", "Yaw <field>"
        // The explicit prefix check keeps future labels like "ADC2 ..." out of this branch.
        const char *field = param.label + 4;
        uint8_t ch = !strncmp(param.label, "Ail", 3) ? AIL
                   : !strncmp(param.label, "Ele", 3) ? ELE
                   : !strncmp(param.label, "Thr", 3) ? THR : RUD;
        if (!strcmp(field, "Reverse")) s.reverse[ch] = v != 0;
        else if (!strcmp(field, "Low")) s.endpointLow[ch] = v;
        else if (!strcmp(field, "High")) s.endpointHigh[ch] = v;
        else if (!strcmp(field, "Trim")) s.subTrim[ch] = v;
        else if (!strcmp(field, "Expo")) s.expo[ch] = v;
    }

    // Persist the complete active profile; menu is rebuilt from the struct.
    storeProfile(s.modelId);
    loadGlobalSettings(false);
}

void Handset::executeSettingsCommand() {
    // Do something with the current command??
    switch (handsetSettingsMenu.selectedParam) {
        case 99:
            // Execute command 99 reset (eg Reset all settings)
            break;
    }
}

void Handset::cancelSettingsCommand() {
    // Do something with the current command??
}

bool Handset::addFolder(int idx, int parent, const char* label) {
    if (handsetSettingsMenu.getParamSlot(idx) != -1) {
        handsetSettingsMenu[idx].parentFolder = parent;
        handsetSettingsMenu[idx].type = CRSF_FOLDER;
        strcpy(handsetSettingsMenu[idx].label, label);
        return true;
    }
    else return false;
}

bool Handset::addInfo(int idx, int parent, const char* label, const char* valueString) {
    if (handsetSettingsMenu.getParamSlot(idx) != -1) {
        handsetSettingsMenu[idx].parentFolder = parent;
        handsetSettingsMenu[idx].type = CRSF_INFO;
        strcpy(handsetSettingsMenu[idx].label, label);
        strcpy(handsetSettingsMenu[idx].valueString, valueString);
        return true;
    }
    else return false;
}

bool Handset::addChoiceParam(int idx, int parent, const char* label, const std::vector<const char*>& choices, int currVal, int min, int max) {
    if (handsetSettingsMenu.getParamSlot(idx) != -1) {
        handsetSettingsMenu[idx].parentFolder = parent;
        handsetSettingsMenu[idx].type = CRSF_TEXT_SELECTION;
        strcpy(handsetSettingsMenu[idx].label, label);
        // for (int i=0;i<sizeof(choices);i++) {
        for (size_t i=0;i<choices.size();i++) {
            strcpy(handsetSettingsMenu[idx].choices[i].text, choices[i]);
        }
        handsetSettingsMenu[idx].minVal = min;
        handsetSettingsMenu[idx].maxVal = max;
        handsetSettingsMenu[idx].choicesCount = choices.size();
        handsetSettingsMenu[idx].currentVal = constrain(currVal,min,max);
        return true;
    }
    else return false;
}

bool Handset::addNumericParam(int idx, int parent, crsfValueType type, const char* label, int currVal, int min, int max, int step, const char* units) {
    if (handsetSettingsMenu.getParamSlot(idx) != -1) {
        handsetSettingsMenu[idx].parentFolder = parent;
        handsetSettingsMenu[idx].type = type;
        strcpy(handsetSettingsMenu[idx].label, label);
        handsetSettingsMenu[idx].minVal = min;
        handsetSettingsMenu[idx].maxVal = max;
        handsetSettingsMenu[idx].step = step;
        strcpy(handsetSettingsMenu[idx].units, units);
        handsetSettingsMenu[idx].currentVal = constrain(currVal,min,max);
        return true;
    }
    else return false;
}
