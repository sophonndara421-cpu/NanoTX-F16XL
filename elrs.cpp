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

#include "elrs.h"
#include "crsf.h" // Needed here so the compiler knows the methods inside CRSF

// Initialize the reference via the initializer list
ELRS::ELRS(CRSF& crsfInstance) : crsf(crsfInstance) {}

// Command builder functions
// ========================================================

void ELRS::sendCommand(uint8_t command, uint8_t value) {
    uint8_t packetCmd[CRSF_CMD_PACKET_SIZE];

    packetCmd[0] = MODULE_ADDRESS;
    packetCmd[1] = 6; // length of Command (4) + payload + crc
    packetCmd[2] = ELRS_SETTINGS_WRITE;
    packetCmd[3] = MODULE_ADDRESS; // Destination Address (0x00 = Parameter Broadcast Request)
    packetCmd[4] = HANDSET_ADDRESS; // Source Address (0xEA = Radio Handset Transmitter)
    packetCmd[5] = command;
    packetCmd[6] = value;
    packetCmd[7] = 0; // CRC calculated by the queue function

    crsf.crsfQueuePacket(packetCmd,CRSF_CMD_PACKET_SIZE);
#ifdef ELRSDEBUG
    Serial.print("[ELRS] -> Send Command: ");
    Serial.print(command);
    Serial.print(", Value: ");
    Serial.print(value); Serial.println();
#endif
}

void ELRS::pingDevices() {
    uint8_t packetCmd[6];

    packetCmd[0] = MODULE_ADDRESS;
    packetCmd[1] = 4; // length of Command (2) + payload + crc
    packetCmd[2] = ELRS_DEVICE_PING;
    packetCmd[3] = BROADCAST_ADDRESS; // Destination Address (0x00 = Parameter Broadcast Request)
    packetCmd[4] = HANDSET_ADDRESS; // Source Address (0xEA = Radio Handset Transmitter)
    packetCmd[5] = 0; // CRC calculated by the queue function
    //crsfWritePacket(packetCmd, 6);
    crsf.crsfQueuePacket(packetCmd, 6);
}

void ELRS::requestSetting(uint8_t settingIndex, uint8_t chunk) {
    uint8_t packetCmd[8];

    packetCmd[0] = MODULE_ADDRESS;        // 0xEE (Target Device: External TX Module)
    packetCmd[1] = 6;                     // LENGTH: 7 Bytes remaining (Type + 5 Payload Bytes + 1 CRC)
    packetCmd[2] = ELRS_SETTINGS_READ;    // 0x2C (CRSF_FRAMETYPE_PARAMETER_READ)
    packetCmd[3] = MODULE_ADDRESS;        // Destination Address: 0xEE (The Module itself)
    packetCmd[4] = LUA_SCRIPT_ADDRESS;    // HANDSET_ADDRESS;          // Source/Origin Address: 0xEA (Your Transmitter Handset) or 0xEF ELRS_LUA
    packetCmd[5] = settingIndex;          // Parameter Index position to read (1, 2, 3...)
    packetCmd[6] = chunk;                 // Value Chunk Offset parameter
    packetCmd[7] = 0; // CRC calculated by the queue function

    //crsfWritePacket(packetCmd, 8);
    crsf.crsfQueuePacket(packetCmd, 8);
#ifdef ELRSDEBUG
    Serial.print("[ELRS] -> Querying Menu Parameter Index: ");
    Serial.print(settingIndex);
    Serial.print(", chunk: ");
    Serial.print(chunk); Serial.println();
#endif
}

// Request Info Message by sending ELRS_SETTINGS_WRITE (0x2D) with param/value 0
void ELRS::requestElrsStatus() {
    sendCommand(0,0);
}


// Response Parser functions
// ========================================================

void ELRS::parseDeviceInfoPacket(uint8_t rxBuffer[], uint8_t length) {
  if (rxBuffer == nullptr || length < 21 || rxBuffer[4]!=MODULE_ADDRESS || connectionState!=ELRS_PINGING) return;
  // Clear any existing stored text profile settings
  memset(txModule.name, 0, sizeof(txModule.name));

  uint8_t currentIdx = 5;
  uint8_t charCount = 0;

  while (currentIdx < (length - 1) && rxBuffer[currentIdx] != 0x00 && charCount < (CRSF_MAX_STRING_LEN - 1)) {
    txModule.name[charCount++] = (char)rxBuffer[currentIdx++];
  }
  txModule.name[charCount] = '\0';
  while(currentIdx<length-1 && rxBuffer[currentIdx]) ++currentIdx;
  ++currentIdx;
  if(currentIdx+14>length-1){txModule.name[0]=0;return;}
  {
    // Extract 32-bit values (Sent in Big-Endian format)
    txModule.serialNumber[0] = rxBuffer[currentIdx++];
    txModule.serialNumber[1] = rxBuffer[currentIdx++];
    txModule.serialNumber[2] = rxBuffer[currentIdx++];
    txModule.serialNumber[3] = rxBuffer[currentIdx++];

    txModule.hwVersion[0] = rxBuffer[currentIdx++];
    txModule.hwVersion[1] = rxBuffer[currentIdx++];
    txModule.hwVersion[2] = rxBuffer[currentIdx++];
    txModule.hwVersion[3] = rxBuffer[currentIdx++];

    txModule.swVersion[0] = rxBuffer[currentIdx++];
    txModule.swVersion[1] = rxBuffer[currentIdx++];
    txModule.swVersion[2] = rxBuffer[currentIdx++];
    txModule.swVersion[3] = rxBuffer[currentIdx++];

    // Extract the final configuration structural control tags
    totalSettingsCount = rxBuffer[currentIdx++];
    txModule.protocolVersion   = rxBuffer[currentIdx++];

    // reset the currently loaded count
    txModule.params.paramCount = 0;
#ifdef ELRSDEBUG
    // Debug output
    Serial.println("============ [ELRS DEVICE DETECTED] ============");
    Serial.print("Module Name         : "); Serial.println(txModule.name);
    Serial.print("Serial number       : "); Serial.print((char)txModule.serialNumber[0]); Serial.print((char)txModule.serialNumber[1]); Serial.print((char)txModule.serialNumber[2]); Serial.println((char)txModule.serialNumber[3]);
    Serial.print("Hardware Version    : "); Serial.print(txModule.hwVersion[0], HEX); Serial.print(txModule.hwVersion[1], HEX); Serial.print(txModule.hwVersion[2], HEX); Serial.println(txModule.hwVersion[3], HEX);
    Serial.print("Firmware Version    : "); Serial.print(txModule.swVersion[0], HEX); Serial.print(txModule.swVersion[1], HEX); Serial.print(txModule.swVersion[2], HEX); Serial.println(txModule.swVersion[3], HEX);
    Serial.print("Available Settings  : "); Serial.print(totalSettingsCount); Serial.println(" Menu Items");
    Serial.print("Protocol Version    : "); Serial.println(txModule.protocolVersion);
    Serial.println("================================================\n");
#endif
  }
}


void ELRS::parseElrsStatusPacket(uint8_t rxBuffer[], uint8_t length) {
    if (rxBuffer == nullptr || length < 10) return;
    // rxBuffer[3] = destination (handset, 0xEF/0xEA), rxBuffer[4] = source (TX module, 0xEE).
    // Discard frames not originating from the ELRS TX module address.
    if (rxBuffer[4] != MODULE_ADDRESS) {
#ifdef ELRSDEBUG
    Serial.print("\nUnexpected Origin Address in Link Stats Packet (0x2E):    0x"); Serial.println(rxBuffer[4], HEX);
#endif
        return;
    }
    elrsStatus.packetsBad  = rxBuffer[5];
    elrsStatus.packetsGood = ((uint16_t)rxBuffer[6] << 8) | rxBuffer[7];
    uint8_t rawFlags = rxBuffer[8];
    elrsStatus.isConnected   = (rawFlags & 0x01) != 0; // Bit 0 active
    elrsStatus.modelMismatch = (rawFlags & 0x04) != 0; // Bit 2 active
    elrsStatus.isArmed       = (rawFlags & 0x08) != 0; // Bit 3 active
    memset(elrsStatus.statusMessage, 0, sizeof(elrsStatus.statusMessage));
    uint8_t stringStartIdx = 9;
    uint8_t charCounter = 0;
    while (stringStartIdx < (length - 1) && rxBuffer[stringStartIdx] != 0x00 && charCounter < 31) {
        elrsStatus.statusMessage[charCounter++] = (char)rxBuffer[stringStartIdx++];
    }
    elrsStatus.statusMessage[charCounter] = '\0';

    // Update menu item 0, which is repurposed as our menu title (only once the menu exists;
    // the fixed array makes this write in-bounds either way, but it is meaningless pre-load)
    if (txModule.params.paramCount > 0)
        snprintf(txModule.params[0].choices[0].text, sizeof(txModule.params[0].choices[0].text),
                 "Pkts: %u/%u", unsigned(elrsStatus.packetsGood), unsigned(elrsStatus.packetsBad));

#ifdef ELRSDEBUG
    // Debug output
    Serial.println("\n============ [ELRS LINK STATUS 0x2E] ============");
    // Serial.print("Raw Data            : ");
    // for (int i = 0; i < length; i++){
    //   Serial.print(rxBuffer[i],HEX);Serial.print(" ");
    // }
    // Serial.println();
    Serial.print("Pkt Stream Health : Good: "); Serial.print(elrsStatus.packetsGood);
    Serial.print(" | Bad: "); Serial.println(elrsStatus.packetsBad);

    Serial.print("Link State Flags  : ");
    if (elrsStatus.isConnected)   Serial.print("[CONNECTED] ");   else Serial.print("[DISCONNECTED] ");
    if (elrsStatus.isArmed)       Serial.print("[ARMED] ");       else Serial.print("[DISARMED] ");
    if (elrsStatus.modelMismatch) Serial.print("[!!! MODEL MISMATCH !!!] ");
    Serial.println();

    if (strlen(elrsStatus.statusMessage) > 0) {
        Serial.print("Module Alert Msg  : "); Serial.println(elrsStatus.statusMessage);
    }
    Serial.println("=================================================");
#endif
}


void ELRS::parseParameterInfoPacket(uint8_t rxBuffer[], uint8_t length) {
	  if (rxBuffer == nullptr || length < 8 || rxBuffer[4]!=MODULE_ADDRESS) return;
	  // tempParamStorage = fieldData from ELRS Lua (and tempStorageIndex = fieldData#)
    static uint8_t tempParamStorage[CRSF_PAYLOAD_SIZE_MAX * 5];  // Assume a max of 5 chunks per parameter
    static uint16_t tempStorageIndex = 0;
    static uint8_t expectedChunksRemaining = 0;
    uint8_t fieldIndex = rxBuffer[5]; //5
    if (fieldIndex != currentSettingsIndex) {
        memset(tempParamStorage, 0, sizeof(tempParamStorage));
        tempStorageIndex = 0;
        currentChunk = 0;
        return;
    }

    int slot = txModule.params.getParamSlot(fieldIndex);
    chunksRemaining = rxBuffer[6]; //6
    if (slot == -1 || (currentChunk > 0 && tempStorageIndex > 0 && chunksRemaining != expectedChunksRemaining)) {
        return;
    }

    if (currentChunk == 0) {
        memset(tempParamStorage, 0, sizeof(tempParamStorage));
        memcpy(tempParamStorage, rxBuffer, length); // Copy entire packet including CRC
        tempStorageIndex = length;
    }
	  else {
        if (tempStorageIndex && sizeof(tempParamStorage) >= size_t(tempStorageIndex + length - 8)) {
            size_t offset = tempStorageIndex - 1; // Move one character back to overwrite the prev package CRC
            memcpy(tempParamStorage+offset, rxBuffer+7, length-7);
            tempStorageIndex += length-8;  // One less because we moved back to overwrite the previous CRC
        }
        else { // Unexpected - buffer overrun trying to store chunk
            // add null pointer to close off strings
            // move on to next field.
            expectedChunksRemaining = 0;
            currentChunk=0;
            currentSettingsIndex = -1;
            return;
        }
	  }

    // If there are any chunks remaining, move on to the next chunk
    if (chunksRemaining > 0) {
        currentChunk++;
        expectedChunksRemaining = chunksRemaining - 1;
    }
	  else {
        parseParameter(tempParamStorage, tempStorageIndex);

        tempStorageIndex = 0;
        currentChunk=0;
        currentSettingsIndex = -1;
	  }

    lastParameterQueryTime = 0;  //Move on to the next parameter immediately
}


void ELRS::parseParameter(uint8_t *buf, uint16_t length) {
    if(!buf || length<10) return;
    int id=buf[5], slot=txModule.params.getParamSlot(id);
    if(slot!=id) return;  // the original menu uses IDs as array indexes
    auto &p=txModule.params[slot];
    p.type=CRSF_INFO; p.hidden=true; p.choicesCount=0;
    if(!id){p.hidden=false; strcpy(p.label,"ELRS Config"); strcpy(p.valueString,"TX module");return;}
    p.parentFolder=buf[7]; if(p.parentFolder>=CRSF_MAX_PARAMS)return;
    const auto type=static_cast<crsfValueType>(buf[8]&0x7f);
    size_t i=9,end=length-1;
    auto text=[&](char *dst,size_t size) {
        size_t n=0;
        while(i<end && buf[i]) {if(n+1<size)dst[n++]=buf[i]; ++i;}
        dst[n]=0;
        if(i>=end)return false;
        ++i;return true;
    };
    if(!text(p.label,sizeof p.label))return;
    if(type==CRSF_TEXT_SELECTION) {
        size_t n=0;
        while(i<end && buf[i]) {
            char c=buf[i++];
            auto &dest=p.choices[p.choicesCount].text;
            if(c==';') {dest[n]=0; n=0; if(++p.choicesCount>=MAX_CHOICES)return;}
            else if(n+1<sizeof dest)dest[n++]=c;
        }
        p.choices[p.choicesCount++].text[n]=0;
        if(i>=end)return;
        ++i;
    }
    if(type==CRSF_TEXT_SELECTION || type==CRSF_UINT8){
        if(i+4>end)return;
        p.currentVal=buf[i++]; p.minVal=buf[i++]; p.maxVal=buf[i++]; ++i;
        if(p.minVal>p.currentVal || p.currentVal>p.maxVal ||
           (type==CRSF_TEXT_SELECTION && p.maxVal>=p.choicesCount))return;
        text(p.units,sizeof p.units);
    } else if(type==CRSF_COMMAND){
        if(i+2>end)return;
        p.step=buf[i++]; p.timeout=buf[i++]*10;
        text(p.valueString,sizeof p.valueString);
        if(p.step && ready())nextPopupPollingTime=millis()+p.timeout;
    } else if(type==CRSF_INFO)text(p.valueString,sizeof p.valueString);
    else if(type!=CRSF_FOLDER)return;
    p.type=type; p.hidden=bool(buf[8]&0x80);
}

// Other utility functions
// ========================================================

void ELRS::clearModule() {
    currentSettingsIndex=-1; currentChunk=0;
    memset(txModule.name, 0, sizeof(txModule.name));
    txModule.params.clearParams();
    txModule.params.paramCount = 0;
    txModule.paramsLoaded = false;
    moduleInfoReceived = false;
    // serialNumber, hwVersion, swVersion, protocolVersion will be reset when a module is next detected
}


void ELRS::editParamSave() {
    if (txModule.params.paramCount == 0 || txModule.params.selectedParam >= txModule.params.paramCount) return;
    sendCommand(txModule.params.selectedParam, txModule.params.editValue); // This will queue the command to update the parameter
    txModule.params[txModule.params.selectedParam].currentVal = txModule.params.editValue; // updating the local value manually - will update via the refreshStack too

    // Update parentFolder (if this is a child), and other items in this folder tree level
    loadOneParam(txModule.params.selectedParam); // Update this setting as well
    int parentFolder = txModule.params.getCurrentParam().parentFolder;
    if (parentFolder > 0) {
        for (uint8_t i = parentFolder+1; i < txModule.params.paramCount; i++) {
            if (i != txModule.params.selectedParam &&
                txModule.params[i].parentFolder == parentFolder &&
                !txModule.params[i].hidden &&
                txModule.params[i].type != CRSF_FOLDER &&
                txModule.params[i].type != CRSF_COMMAND) {
                loadOneParam(i);
            }
        }
        loadOneParam(parentFolder);
    }

    lastParameterQueryTime = millis();
    // Defer the next status poll ~100ms like ELRS upstream (linkstatTimeout =
    // fieldTimeout + 100) so the module EEPROM write isn't disturbed. The
    // check is (now - lastHandshakeTime > 1000), so pushing the stamp back is
    // what defers it; adding would fire early and can wrap the unsigned math.
    lastHandshakeTime = millis() - 900;
}

// Call this function when the user clicks a COMMAND item or clicks confirm while in a popup
void ELRS::executeCommand() {
    if (popup()) {
        currentSettingsIndex = txModule.params.selectedParam;
        sendCommand(currentSettingsIndex, ELRS_COMMAND_CONFIRMED);
    }
    else if (ready() && txModule.params.getCurrentParam().type == CRSF_COMMAND) {
        currentSettingsIndex = txModule.params.selectedParam;
        sendCommand(currentSettingsIndex, ELRS_COMMAND_CLICK);
    }
}

// Function to allow canceling or manually dismissing the UI dialog frame
void ELRS::cancelCommand() {
    if (popup()) {
        currentSettingsIndex = txModule.params.selectedParam;
        sendCommand(currentSettingsIndex, ELRS_COMMAND_CANCEL);
    }
}

void ELRS::loadAllParams(uint8_t totalCount) {
    loadQueue.clear();
    // Push backward so they pop in ascending order (1, 2, 3...)
    if(totalCount>=CRSF_MAX_PARAMS)totalCount=CRSF_MAX_PARAMS-1;
    for (int i = totalCount; i >= 0; i--) {
        loadQueue.push(i);
    }
    connectionState = ELRS_LOAD_PARAMS;
}

void ELRS::loadOneParam(uint8_t paramIndex) {
    if (loadQueue.push(paramIndex)) {
        // Intercept READY state and force a background cycle if needed
        if (connectionState == ELRS_READY) {
            connectionState = ELRS_LOAD_PARAMS;
        }
    }
}

// Main driver function
// ========================================================

void ELRS::update(bool menuActive) {
    // First poll for incoming telemetry packets
    if (crsf.telemetryQueue.hasItems()) {
      crsfPacket telemetryPacket;
      if (crsf.telemetryQueue.pop(telemetryPacket)) {
        // Queued packets should be something we are interested in here!
        uint8_t packetType = telemetryPacket.data[2];
#ifdef ELRSDEBUG
        Serial.print("Received Packet type 0x"), Serial.println(packetType,HEX);
#endif
        switch (packetType) {
          case ELRS_DEVICE_INFO:
            moduleInfoReceived = true;
            parseDeviceInfoPacket(telemetryPacket.data, telemetryPacket.length);
            break;
          case ELRS_SETTINGS_RESPONSE:
            parseParameterInfoPacket(telemetryPacket.data, telemetryPacket.length);
            // parseSettingsPacket(telemetryPacket.data, telemetryPacket.length);
            break;
          case ELRS_STATUS:
            parseElrsStatusPacket(telemetryPacket.data, telemetryPacket.length);
            break;
        }
      }
    }

    // Now handle initialization/configuration tasks
    uint32_t now = millis();

    switch(connectionState) {
        case ELRS_BOOT_DELAY:
            // Allow ELRS module hardware 3 seconds to fully boot up (3 seconds from system startup)
            if (millis() >= 3000) {
                connectionState = ELRS_PINGING;
            }
            break;

        case ELRS_PINGING:
            // Every 1000ms, send a Device Ping (0x28)
            if (now - lastHandshakeTime > 1000) {
                lastHandshakeTime = now;
                pingDevices(); // Sends 0x28
#ifdef ELRSDEBUG

#endif
            }

            // Transition condition: If the parser caught a 0x29 packet and saved a name
            if (strlen(txModule.name) > 0) {
                txModule.paramsLoaded = false;
                loadAllParams(totalSettingsCount);
                connectionState = ELRS_LOAD_PARAMS;
                // currentSettingsIndex = 0;
                currentChunk = 0;
                // parameterDiscoveryActive = true;
                lastParameterQueryTime = now;

                lastHandshakeTime = now;

                requestElrsStatus();
            }
            break;

        case ELRS_LOAD_PARAMS:
            if (now - lastHandshakeTime > 1000) {
                lastHandshakeTime = now;
                requestElrsStatus();
#ifdef ELRSDEBUG

#endif
            }
            if (now - lastParameterQueryTime > 500) {
                if (currentSettingsIndex != -1) {
                    requestSetting(currentSettingsIndex, currentChunk); // Retry last setting, or get next chunk
                    lastParameterQueryTime = now;
                } else {
                    // Fetch the next item from the queue
                    if (!loadQueue.isEmpty()) {
                        currentSettingsIndex = loadQueue.pop();
                        currentChunk = 0;
                        requestSetting(currentSettingsIndex, currentChunk);
                        lastParameterQueryTime = now;
                    } else {
                        txModule.paramsLoaded = true;

                        // Done! set state machine back to ready
                        connectionState = ELRS_READY;
                    }
                }
            }
            break;

        case ELRS_READY:
            if (menuActive && now - lastHandshakeTime > 1000) {
                requestElrsStatus();
                lastHandshakeTime = now;
#ifdef ELRSDEBUG

#endif
            }
            // Poll current popup status
            if (popup() && int32_t(now-nextPopupPollingTime)>=0) {
                // Set currentSettingsIndex here or the received param will be discarded
                currentSettingsIndex = txModule.params.selectedParam;
                sendCommand(currentSettingsIndex, ELRS_COMMAND_QUERY);
                nextPopupPollingTime = now + (txModule.params.getCurrentParam().timeout > 0 ? txModule.params.getCurrentParam().timeout : 1000); // Default 1000 if param timeout is 0
#ifdef ELRSDEBUG
                Serial.print("[ELRS] Polling command status (0x2D, "); Serial.print(currentSettingsIndex, HEX); Serial.print(", "); Serial.print(ELRS_COMMAND_QUERY, HEX); Serial.println(")...");
#endif
            }
            break;
    }

    // If the crsf class detects the module is disconnected, drop back to pinging
    if (!crsf.moduleConnected && (connectionState > ELRS_PINGING)) {
        loadQueue.clear();
        clearModule();
        connectionState = ELRS_PINGING;

    }
}
