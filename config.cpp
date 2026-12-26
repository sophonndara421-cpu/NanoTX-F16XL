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
#include <vector>
#include "config.h"

//HandsetSettings globalSettings;
//ParamCollection handsetSettingsMenu;
static Preferences configPrefs; // Using a static local instance to avoid global namespace pollution

void Handset::loadGlobalSettings(bool initialize) {
    // Empty the menu
    if (initialize) {handsetSettingsMenu.clearParams();}
    int idx = 0;

    // Menu Header goes into Index 0, assume this will return ok
    addInfo(idx, idx, "Radio Settings", "");
    idx++;

    // Open the "f16xl_v1" namespace in Read-Only mode (true)
    configPrefs.begin("f16xl_v1", true);

    // Load standalone settings
    globalSettings.channelMode = configPrefs.getUChar("Stick Mode", 2);        // Default to Stick Mode 2
    addChoiceParam(idx, 0, "Stick Mode", {"","Mode 1","Mode 2","Mode 3","Mode 4"}, globalSettings.channelMode, 1, 4);
    idx++;

    globalSettings.adcFilter = configPrefs.getUChar("ADC Filter", 1);  // Default ON: low-latency EMA tuned for RS13 TMR + ESP32-C3 ADC
    addChoiceParam(idx, 0, "ADC Filter", {"Off","On"}, globalSettings.adcFilter, 0, 1);
    idx++;

    globalSettings.deadband = configPrefs.getUShort("Deadband", 25); // +/-2.44% of half travel
    addNumericParam(idx, 0, CRSF_UINT16,"Deadband", globalSettings.deadband, 0, 100, 5, " / 1024");
    idx++;

    globalSettings.elevonMix = configPrefs.getUChar("Elevon Mix", 1) != 0; // Default ON for F-16XL delta wing
    addChoiceParam(idx, 0, "Elevon Mix", {"Off", "On"}, globalSettings.elevonMix, 0, 1);
    idx++;

    globalSettings.elevonInvL = configPrefs.getUChar("Elevon InvL", 0) != 0; // Independent Left Elevon (CH1) reverse
    addChoiceParam(idx, 0, "Elevon InvL", {"Norm", "Rev"}, globalSettings.elevonInvL, 0, 1);
    idx++;

    globalSettings.elevonInvR = configPrefs.getUChar("Elevon InvR", 0) != 0; // Independent Right Elevon (CH2) reverse
    addChoiceParam(idx, 0, "Elevon InvR", {"Norm", "Rev"}, globalSettings.elevonInvR, 0, 1);
    idx++;

    globalSettings.lowRatePct = configPrefs.getUChar("Low Rate", 65); // High-speed 4S EDF Low-Rate throw (65%)
    addNumericParam(idx, 0, CRSF_UINT8, "Low Rate", globalSettings.lowRatePct, 30, 100, 5, "%");
    idx++;

    globalSettings.lowRateExpo = configPrefs.getUChar("Low Expo", 35); // High-speed 4S EDF Low-Rate expo (35%)
    addNumericParam(idx, 0, CRSF_UINT8, "Low Expo", globalSettings.lowRateExpo, 0, 80, 5, "%");
    idx++;

    globalSettings.launchReflexTrim = configPrefs.getChar("Launch Trim", 6); // Check sign at surfaces before use
    addNumericParam(idx, 0, CRSF_INT8, "Launch Trim", globalSettings.launchReflexTrim, -20, 25, 1, "%");
    idx++;

    globalSettings.rollWeight=configPrefs.getUChar("Roll Weight", 75);
    addNumericParam(idx++,0,CRSF_UINT8,"Roll Weight",globalSettings.rollWeight,0,100,5,"%");
    globalSettings.pitchWeight=configPrefs.getUChar("Pitch Weight", 100);
    addNumericParam(idx++,0,CRSF_UINT8,"Pitch Weight",globalSettings.pitchWeight,0,100,5,"%");
    globalSettings.auxLongPress = configPrefs.getUShort("Long Press", AUX_LONG_PRESS); // Default 1000ms long press
    addNumericParam(idx, 0, CRSF_UINT16,"Long Press", globalSettings.auxLongPress, 300, 5000, 100, "ms");
    idx++;

    globalSettings.voltageScale = configPrefs.getUShort("Volt Scale", VOLTAGE_SCALE); // Default to hardcoded voltagescale (454)
    addNumericParam(idx, 0, CRSF_UINT16,"Volt Scale", globalSettings.voltageScale, 100, 2000, 5, "");
    idx++;

    // Load channel arrays dynamically using an index suffix string
    // Channel Meta Arrays mapping internal indexes 0, 1, 2, 3 to labels
    const char* folderLabels[4] = {"Ail/Roll", "Ele/Pitch", "Throttle", "Rud/Yaw"};
    const char* shortLabels[4]  = {"Ail", "Ele", "Thr", "Yaw"};
    char keyBuf[15];
    for (uint8_t ch = 0; ch < 4; ch++) {
        // Save the parent folder ID for this specific channel submenu container
        int currentFolderID = idx;

        addFolder(idx, 0, folderLabels[ch]);
        idx++;

        if (ch == THR) { // Throttle-specific settings
            // 0. Throttle Channel middle center
            globalSettings.throttleCentered = configPrefs.getUChar("Center Idle", 1) != 0;
            addChoiceParam(idx, currentFolderID, "Center Idle", {"No","Yes"}, globalSettings.throttleCentered, 0, 1);
            idx++;
        }

        // 1. Channel Reverse
        snprintf(keyBuf, sizeof(keyBuf), "%s Reverse", shortLabels[ch]);
        globalSettings.reverse[ch] = configPrefs.getUChar(keyBuf, 0) != 0;
        addChoiceParam(idx, currentFolderID, keyBuf, {"Normal","Reverse"}, globalSettings.reverse[ch], 0, 1);
        idx++;

        // No trim or raised idle endpoint allowed on the motor channel.
        uint8_t legacyLimit = 100;
        if(ch!=THR) {
            snprintf(keyBuf, sizeof(keyBuf), "%s Low", shortLabels[ch]);
            globalSettings.endpointLow[ch]=configPrefs.getUChar(keyBuf,100);
            addNumericParam(idx++,currentFolderID,CRSF_UINT8,keyBuf,globalSettings.endpointLow[ch],0,100,5,"%");
        }
        snprintf(keyBuf, sizeof(keyBuf), "%s High", shortLabels[ch]);
        globalSettings.endpointHigh[ch] = configPrefs.getUChar(keyBuf, legacyLimit);
        addNumericParam(idx, currentFolderID, CRSF_UINT8, keyBuf, globalSettings.endpointHigh[ch], 0, 100, 5, "%");
        idx++;

        if(ch!=THR) {
        snprintf(keyBuf, sizeof(keyBuf), "%s Trim", shortLabels[ch]);
        globalSettings.subTrim[ch] = configPrefs.getChar(keyBuf, 0);
        addNumericParam(idx, currentFolderID, CRSF_INT8, keyBuf, globalSettings.subTrim[ch], -20, 20, 1, "%");
        idx++;
        }

        // 4. Channel Expo
        snprintf(keyBuf, sizeof(keyBuf), "%s Expo", shortLabels[ch]);
        uint8_t defaultExpo = (ch == AIL || ch == ELE) ? 25 : 0; // F-16XL delta default: 25% High-Rate expo on roll & pitch
        globalSettings.expo[ch] = configPrefs.getUChar(keyBuf, defaultExpo);
        addNumericParam(idx, currentFolderID, CRSF_UINT8,keyBuf, globalSettings.expo[ch], 0, 100, 5, "%");
        idx++;

        // 5. Additional settings
        // Any additional settings that would be available for all channels should have an array property in globalSettings to represent the 4 channels
        // Label must be less than 15 chars when combined with the short label "Ail " or "Thr "
    }

    configPrefs.end();
}

void Handset::saveGlobalSettings() {
    // Open the "f16xl_v1" namespace in Read-Write mode (false)
    configPrefs.begin("f16xl_v1", false);

    switch (handsetSettingsMenu.getCurrentParam().type) {
        case CRSF_UINT8:
        case CRSF_TEXT_SELECTION:
            configPrefs.putUChar(handsetSettingsMenu.getCurrentParam().label, handsetSettingsMenu.editValue);
            break;
        case CRSF_INT8:
            configPrefs.putChar(handsetSettingsMenu.getCurrentParam().label, (int8_t)handsetSettingsMenu.editValue);
            break;
        case CRSF_UINT16:
            configPrefs.putUShort(handsetSettingsMenu.getCurrentParam().label, handsetSettingsMenu.editValue);
            break;
        case CRSF_INT16:
            configPrefs.putShort(handsetSettingsMenu.getCurrentParam().label, (int16_t)handsetSettingsMenu.editValue);
            break;
        default:
            // Do nothing
            break;
    }
    configPrefs.end();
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
