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

#include "crsf.h"

// CRC8 lookup table (polynomial 0xD5) from CRSF protocol specification
static const uint8_t crsf_crc8tab[256] = {
    0x00, 0xD5, 0x7F, 0xAA, 0xFE, 0x2B, 0x81, 0x54, 0x29, 0xFC, 0x56, 0x83, 0xD7, 0x02, 0xA8, 0x7D,
    0x52, 0x87, 0x2D, 0xF8, 0xAC, 0x79, 0xD3, 0x06, 0x7B, 0xAE, 0x04, 0xD1, 0x85, 0x50, 0xFA, 0x2F,
    0xA4, 0x71, 0xDB, 0x0E, 0x5A, 0x8F, 0x25, 0xF0, 0x8D, 0x58, 0xF2, 0x27, 0x73, 0xA6, 0x0C, 0xD9,
    0xF6, 0x23, 0x89, 0x5C, 0x08, 0xDD, 0x77, 0xA2, 0xDF, 0x0A, 0xA0, 0x75, 0x21, 0xF4, 0x5E, 0x8B,
    0x9D, 0x48, 0xE2, 0x37, 0x63, 0xB6, 0x1C, 0xC9, 0xB4, 0x61, 0xCB, 0x1E, 0x4A, 0x9F, 0x35, 0xE0,
    0xCF, 0x1A, 0xB0, 0x65, 0x31, 0xE4, 0x4E, 0x9B, 0xE6, 0x33, 0x99, 0x4C, 0x18, 0xCD, 0x67, 0xB2,
    0x39, 0xEC, 0x46, 0x93, 0xC7, 0x12, 0xB8, 0x6D, 0x10, 0xC5, 0x6F, 0xBA, 0xEE, 0x3B, 0x91, 0x44,
    0x6B, 0xBE, 0x14, 0xC1, 0x95, 0x40, 0xEA, 0x3F, 0x42, 0x97, 0x3D, 0xE8, 0xBC, 0x69, 0xC3, 0x16,
    0xEF, 0x3A, 0x90, 0x45, 0x11, 0xC4, 0x6E, 0xBB, 0xC6, 0x13, 0xB9, 0x6C, 0x38, 0xED, 0x47, 0x92,
    0xBD, 0x68, 0xC2, 0x17, 0x43, 0x96, 0x3C, 0xE9, 0x94, 0x41, 0xEB, 0x3E, 0x6A, 0xBF, 0x15, 0xC0,
    0x4B, 0x9E, 0x34, 0xE1, 0xB5, 0x60, 0xCA, 0x1F, 0x62, 0xB7, 0x1D, 0xC8, 0x9C, 0x49, 0xE3, 0x36,
    0x19, 0xCC, 0x66, 0xB3, 0xE7, 0x32, 0x98, 0x4D, 0x30, 0xE5, 0x4F, 0x9A, 0xCE, 0x1B, 0xB1, 0x64,
    0x72, 0xA7, 0x0D, 0xD8, 0x8C, 0x59, 0xF3, 0x26, 0x5B, 0x8E, 0x24, 0xF1, 0xA5, 0x70, 0xDA, 0x0F,
    0x20, 0xF5, 0x5F, 0x8A, 0xDE, 0x0B, 0xA1, 0x74, 0x09, 0xDC, 0x76, 0xA3, 0xF7, 0x22, 0x88, 0x5D,
    0xD6, 0x03, 0xA9, 0x7C, 0x28, 0xFD, 0x57, 0x82, 0xFF, 0x2A, 0x80, 0x55, 0x01, 0xD4, 0x7E, 0xAB,
    0x84, 0x51, 0xFB, 0x2E, 0x7A, 0xAF, 0x05, 0xD0, 0xAD, 0x78, 0xD2, 0x07, 0x53, 0x86, 0x2C, 0xF9};

uint8_t crsf_crc8(const uint8_t *ptr, uint8_t len) {
    uint8_t crc = 0;
    for (uint8_t i = 0; i < len; i++) {
        crc = crsf_crc8tab[crc ^ *ptr++];
    }
    return crc;
}

bool checkCrc(uint8_t *packet, uint8_t length) {
    if (length < 4 || packet[1] < 2 || (uint8_t)(packet[1] + 2) != length) {
        return false;
    }
    return (crsf_crc8(&packet[2], packet[1] - 1) == packet[length - 1]);
}

void CRSF::begin(uint8_t rxPin, uint8_t txPin, bool halfDuplex) {
    moduleConnected=telemetryActive=syncPacketReceived=false;
    isHalfDuplex = halfDuplex;
    memset(&linkStats, 0, sizeof(linkStats));
    memset(&rxBattery, 0, sizeof(rxBattery));
    rxFramePos = 0;
    rxExpectedLen = 0;
    rxLastByteUs = 0;
    targetIntervalUs = CRSF_TIME_BETWEEN_FRAMES_US;
    pendingPhaseShiftUs = 0;
    currentPhaseShift = 0;
    averagePhaseShift = 0;
    cumulativePhaseShift = 0;
    syncPacketCount = 0;
    syncPacketReceived = false;
    crsfShotLocked = false;
    crcErrorCount = 0;
    lastValidFrameTime = 0;
    lastLinkStatsFrameTime = 0;
    lastBatteryFrameTime = 0;
    lastSyncPacketTime = 0;
    lastSyncPacketDisplay = 0;

#ifdef ARDUINO_ARCH_ESP32
    // Default UART RX FIFO is 256 bytes; at 921600 baud that is ~2.8 ms of traffic.
    // Size it for a full radio period of telemetry bursts before begin().
    ELRS_PORT.setRxBufferSize(1024);
#endif
    if (isHalfDuplex) {
        // 921600 baud, SERIAL_8N1, shared single wire
        ELRS_PORT.begin(SERIAL_BAUDRATE, SERIAL_8N1, txPin, txPin);
        pinMode(txPin, OUTPUT_OPEN_DRAIN);
        digitalWrite(txPin, HIGH);
    } else {
        // Full-duplex UART matching NanoTX PCB (RX=GPIO20, TX=GPIO21)
        ELRS_PORT.begin(SERIAL_BAUDRATE, SERIAL_8N1, rxPin, txPin);
    }
}

void CRSF::crsfSendChannels(int16_t channels[]) {
    uint8_t packet[CRSF_PACKET_SIZE];
    /*
     * Pack 16 channels into 22 bytes (11-bit little-endian bitstream).
     * ExpressLRS standard range: 172 (988us) .. 992 (1500us) .. 1811 (2012us).
     */
    packet[0]  = MODULE_ADDRESS;
    packet[1]  = 24; // type(1) + payload(22) + crc(1)
    packet[2]  = ELRS_CHANNELS;
    packet[3]  = (uint8_t)(channels[0] & 0x07FF);
    packet[4]  = (uint8_t)((channels[0] & 0x07FF) >> 8 | (channels[1] & 0x07FF) << 3);
    packet[5]  = (uint8_t)((channels[1] & 0x07FF) >> 5 | (channels[2] & 0x07FF) << 6);
    packet[6]  = (uint8_t)((channels[2] & 0x07FF) >> 2);
    packet[7]  = (uint8_t)((channels[2] & 0x07FF) >> 10 | (channels[3] & 0x07FF) << 1);
    packet[8]  = (uint8_t)((channels[3] & 0x07FF) >> 7 | (channels[4] & 0x07FF) << 4);
    packet[9]  = (uint8_t)((channels[4] & 0x07FF) >> 4 | (channels[5] & 0x07FF) << 7);
    packet[10] = (uint8_t)((channels[5] & 0x07FF) >> 1);
    packet[11] = (uint8_t)((channels[5] & 0x07FF) >> 9 | (channels[6] & 0x07FF) << 2);
    packet[12] = (uint8_t)((channels[6] & 0x07FF) >> 6 | (channels[7] & 0x07FF) << 5);
    packet[13] = (uint8_t)((channels[7] & 0x07FF) >> 3);
    packet[14] = (uint8_t)(channels[8] & 0x07FF);
    packet[15] = (uint8_t)((channels[8] & 0x07FF) >> 8 | (channels[9] & 0x07FF) << 3);
    packet[16] = (uint8_t)((channels[9] & 0x07FF) >> 5 | (channels[10] & 0x07FF) << 6);
    packet[17] = (uint8_t)((channels[10] & 0x07FF) >> 2);
    packet[18] = (uint8_t)((channels[10] & 0x07FF) >> 10 | (channels[11] & 0x07FF) << 1);
    packet[19] = (uint8_t)((channels[11] & 0x07FF) >> 7 | (channels[12] & 0x07FF) << 4);
    packet[20] = (uint8_t)((channels[12] & 0x07FF) >> 4 | (channels[13] & 0x07FF) << 7);
    packet[21] = (uint8_t)((channels[13] & 0x07FF) >> 1);
    packet[22] = (uint8_t)((channels[13] & 0x07FF) >> 9 | (channels[14] & 0x07FF) << 2);
    packet[23] = (uint8_t)((channels[14] & 0x07FF) >> 6 | (channels[15] & 0x07FF) << 5);
    packet[24] = (uint8_t)((channels[15] & 0x07FF) >> 3);
    packet[25] = crsf_crc8(&packet[2], packet[1] - 1);

    crsfWritePacket(packet, CRSF_PACKET_SIZE);
}

void CRSF::crsfSendCommand(uint8_t command, uint8_t value) {
    uint8_t packetCmd[CRSF_CMD_PACKET_SIZE];

    packetCmd[0] = MODULE_ADDRESS;
    packetCmd[1] = 6;
    packetCmd[2] = ELRS_SETTINGS_WRITE;
    packetCmd[3] = MODULE_ADDRESS;
    packetCmd[4] = HANDSET_ADDRESS;
    packetCmd[5] = command;
    packetCmd[6] = value;
    packetCmd[7] = crsf_crc8(&packetCmd[2], packetCmd[1] - 1);

    crsfQueuePacket(packetCmd, CRSF_CMD_PACKET_SIZE);
}

void CRSF::crsfSendQueuedCommand() {
    if (commandQueue.hasItems()) {
        crsfPacket pendingPacket;
        if (commandQueue.pop(pendingPacket)) {
            crsfWritePacket(pendingPacket.data, pendingPacket.length);
        }
    }
}

void CRSF::crsfQueuePacket(uint8_t packet[], uint8_t packetLength) {
    if (packetLength < 4 || packetLength > CRSF_MAX_PACKET_SIZE) return;
    packet[packetLength - 1] = crsf_crc8(&packet[2], packetLength - 3);
    commandQueue.push(packet, packetLength);
}

void CRSF::crsfWritePacket(uint8_t packet[], uint8_t packetLength) {
    ELRS_PORT.write(packet, packetLength);
    if (isHalfDuplex) {
        ELRS_PORT.flush();
        while (ELRS_PORT.available() > 0) {
            ELRS_PORT.read(); // Discard half-duplex echo
        }
    }
}

void CRSF::crsfParseLinkStatsPacket(uint8_t rxBuffer[]) {
    if (rxBuffer[1] < 12) return;
    if (!telemetryActive) {
        telemetryActive = true;
#ifdef CRSFDEBUG
        Serial.println("\n=================================");
        Serial.println("[INFO] -> TELEMETRY RECOVERED <-");
        Serial.println("=================================");
#endif
    }
    lastLinkStatsFrameTime = millis();

    linkStats.uplinkRssi1   = -(int16_t)rxBuffer[3];
    linkStats.uplinkRssi2   = -(int16_t)rxBuffer[4];
    linkStats.uplinkLQ      = rxBuffer[5];
    linkStats.uplinkSNR     = (int8_t)rxBuffer[6];
    linkStats.activeAntenna = rxBuffer[7];
    linkStats.rfMode        = rxBuffer[8];
    linkStats.txPower       = rxBuffer[9];
    linkStats.downlinkRssi  = -(int16_t)rxBuffer[10];
    linkStats.downlinkLQ    = rxBuffer[11];
    linkStats.downlinkSNR   = (int8_t)rxBuffer[12];
}

void CRSF::crsfParseBatteryPacket(uint8_t rxBuffer[]) {
    // CRSF 0x08 Battery Sensor payload: 8 bytes (voltage[2] current[2] cap[3] rem[1])
    if (rxBuffer[1] < 10) return;
    uint16_t rawVoltage = ((uint16_t)rxBuffer[3] << 8) | rxBuffer[4]; // 0.1V big-endian
    uint16_t rawCurrent = ((uint16_t)rxBuffer[5] << 8) | rxBuffer[6]; // 0.1A big-endian
    uint32_t rawCap     = ((uint32_t)rxBuffer[7] << 16) |
                          ((uint32_t)rxBuffer[8] << 8) |
                           (uint32_t)rxBuffer[9];

    rxBattery.voltageV     = (float)rawVoltage * 0.1f;
    rxBattery.currentA     = (float)rawCurrent * 0.1f;
    rxBattery.capacityMah  = rawCap;
    rxBattery.remainingPct = rxBuffer[10];
    rxBattery.active       = (rawVoltage > 0);
    lastBatteryFrameTime   = millis();
}

void CRSF::crsfParseElrsSyncPacket(uint8_t rxBuffer[]) {    // CRSF 0x3A RADIO_ID OpenTX/EdgeTX Timing Correction Frame (subtype 0x10)
    if (rxBuffer[1] >= 13 && rxBuffer[3]==HANDSET_ADDRESS && rxBuffer[4]==MODULE_ADDRESS && rxBuffer[5] == CRSF_SUBTYPE_OPENTX_SYNC) {
        uint32_t rawInterval = ((uint32_t)rxBuffer[6] << 24) |
                               ((uint32_t)rxBuffer[7] << 16) |
                               ((uint32_t)rxBuffer[8] << 8)  |
                                (uint32_t)rxBuffer[9];
        // Build the signed offset in unsigned arithmetic first: shifting a
        // negative int32_t left is undefined behavior in C++.
        uint32_t rawShiftBits = ((uint32_t)rxBuffer[10] << 24) |
                                ((uint32_t)rxBuffer[11] << 16) |
                                ((uint32_t)rxBuffer[12] << 8)  |
                                 (uint32_t)rxBuffer[13];
        int32_t rawShift = (int32_t)rawShiftBits;

        // ExpressLRS transmits interval and offset in 0.1us ticks
        uint32_t parsedInterval = rawInterval / 10;
        if (parsedInterval < CRSF_SYNC_MIN_INTERVAL_US || parsedInterval > CRSF_SYNC_MAX_INTERVAL_US) {
            return;
        }

        targetIntervalUs  = parsedInterval;
        currentPhaseShift = rawShift / 10;
        currentPhaseShift = constrain(currentPhaseShift, -(int32_t)targetIntervalUs, (int32_t)targetIntervalUs);

        if (currentPhaseShift > (int32_t)(targetIntervalUs / 2)) {
            currentPhaseShift -= (int32_t)targetIntervalUs;
        } else if (-currentPhaseShift > (int32_t)(targetIntervalUs / 2)) {
            currentPhaseShift += (int32_t)targetIntervalUs;
        }

        // Queue phase offset for EdgeTX-style consumed-lag CRSFShot PLL alignment
        pendingPhaseShiftUs = currentPhaseShift;
        syncPacketReceived  = true;
        crsfShotLocked      = true;
        lastSyncPacketTime  = micros();

        phaseShiftHistory[syncPacketCount++] = (int16_t)currentPhaseShift;
        if (syncPacketCount == 0) {
            cumulativePhaseShift = 0;
        } else {
            cumulativePhaseShift += currentPhaseShift;
        }

        if (millis() - lastSyncPacketDisplay > 1000) {
            averagePhaseShift = (syncPacketCount == 0) ? 0 : cumulativePhaseShift / (int16_t)syncPacketCount;
#ifdef CRSFDEBUG
            Serial.println("\n============ [CRSFShot] ============");
            Serial.print("Sync pkts/s: "); Serial.print(syncPacketCount);
            Serial.print(" | Interval: "); Serial.print(targetIntervalUs);
            Serial.print("us | Shift: "); Serial.print(currentPhaseShift);
            Serial.print("us | Avg: "); Serial.println(averagePhaseShift);
            Serial.println("====================================");
#endif
            memset(phaseShiftHistory, 0, sizeof(phaseShiftHistory));
            cumulativePhaseShift = 0;
            syncPacketCount = 0;
            lastSyncPacketDisplay = millis();
        }
    }
}

uint32_t CRSF::crsfNextInterval() {
    // EdgeTX ModuleSyncStatus CRSFShot PLL:
    // Automatically matches ExpressLRS RF packet rate (500Hz/333Hz/250Hz/100Hz)
    // and smoothly absorbs phase offset so RC packets arrive just before RF TX.
    uint32_t baseInterval = (targetIntervalUs >= CRSF_SYNC_MIN_INTERVAL_US &&
                             targetIntervalUs <= CRSF_SYNC_MAX_INTERVAL_US)
                            ? targetIntervalUs
                            : CRSF_TIME_BETWEEN_FRAMES_US;

    if (syncPacketReceived && (uint32_t)(micros() - lastSyncPacketTime) > 1000000UL) {
        syncPacketReceived = false;
        crsfShotLocked = false;
        pendingPhaseShiftUs = 0;
        baseInterval=targetIntervalUs=CRSF_TIME_BETWEEN_FRAMES_US;
    }

    if (!syncPacketReceived || pendingPhaseShiftUs == 0) {
        return baseInterval;
    }

    int32_t lag = pendingPhaseShiftUs;
    int32_t maxStep = (int32_t)(baseInterval / 2);
    if (lag > maxStep) lag = maxStep;
    if (lag < -maxStep) lag = -maxStep;

    int32_t newInterval = (int32_t)baseInterval + lag;
    if (newInterval < CRSF_SYNC_MIN_INTERVAL_US) newInterval = CRSF_SYNC_MIN_INTERVAL_US;
    if (newInterval > CRSF_SYNC_MAX_INTERVAL_US) newInterval = CRSF_SYNC_MAX_INTERVAL_US;

    // Consume only the applied portion of the lag to guarantee damped convergence
    pendingPhaseShiftUs -= (newInterval - (int32_t)baseInterval);
    return (uint32_t)newInterval;
}

void CRSF::passthroughBegin(uint32_t baud) {
    if (passthroughMode) return;
    commandQueue.clear();
    telemetryQueue.clear();
    rxFramePos = 0;
    rxExpectedLen = 0;
    syncPacketReceived = false;
    crsfShotLocked = false;
    telemetryActive = false;
    rxBattery.active = false;
    ELRS_PORT.updateBaudRate(baud);
    passthroughMode = true;
}

void CRSF::passthroughEnd() {
    if (!passthroughMode) return;
    passthroughMode = false;
    ELRS_PORT.updateBaudRate(SERIAL_BAUDRATE);
    rxFramePos = 0;
    rxExpectedLen = 0;
    moduleConnected = false;
    targetIntervalUs = CRSF_TIME_BETWEEN_FRAMES_US;
}

void CRSF::passthroughService() {
    while (ELRS_PORT.available() > 0) {
        int b = ELRS_PORT.read();
        if (b >= 0) Serial.write((uint8_t)b);
    }
    int avail = Serial.available();
    while (avail-- > 0) {
        int b = Serial.read();
        if (b >= 0) ELRS_PORT.write((uint8_t)b);
    }
    Serial.flush();
}

void CRSF::crsfProcessValidPacket(uint8_t rxBuffer[], uint8_t totalPacketBytesCount) {
    moduleConnected = true;
    lastValidFrameTime = millis();

    uint8_t packetType = rxBuffer[2];
    switch (packetType) {
        case ELRS_LINK_STATS:
            crsfParseLinkStatsPacket(rxBuffer);
            break;
        case ELRS_BATTERY_SENSOR:
            crsfParseBatteryPacket(rxBuffer);
            break;
        case ELRS_RADIO_ID:
            crsfParseElrsSyncPacket(rxBuffer);
            break;
        default:
            telemetryQueue.push(rxBuffer, totalPacketBytesCount);
            break;
    }
}

void CRSF::crsfReadTelemetry() {
    // Pure byte-wise non-blocking CRSF RX state machine (zero busy-wait loops).
    uint32_t nowUs = micros();
    if (passthroughMode) return; // verbatim byte pump handled by passthroughService()
    if (rxFramePos > 0 && (uint32_t)(nowUs - rxLastByteUs) > CRSF_RX_BYTE_TIMEOUT_US) {
        rxFramePos = 0;
        rxExpectedLen = 0;
    }

    uint16_t processed = 0;
    while (ELRS_PORT.available() > 0 && processed < CRSF_MAX_PACKET_SIZE * 8) {
        uint8_t b = (uint8_t)ELRS_PORT.read();
        processed++;
        rxLastByteUs = micros(); // per-byte timestamp: the call may start before the burst ends

        if (rxFramePos == 0) {
            if (b == HANDSET_ADDRESS || b == LUA_SCRIPT_ADDRESS || b == SYNC_BYTE) {
                rxFrameBuf[0] = b;
                rxFramePos = 1;
            }
            continue;
        }

        if (rxFramePos == 1) {
            if (b < 2 || b > (CRSF_MAX_PACKET_SIZE - 2)) {
                if (b == HANDSET_ADDRESS || b == LUA_SCRIPT_ADDRESS || b == SYNC_BYTE) {
                    rxFrameBuf[0] = b;
                    rxFramePos = 1;
                } else {
                    rxFramePos = 0;
                }
                rxExpectedLen = 0;
                continue;
            }
            rxFrameBuf[1] = b;
            rxExpectedLen = b + 2;
            rxFramePos = 2;
            continue;
        }

        if (rxFramePos >= CRSF_MAX_PACKET_SIZE) { // defensive: never write past the buffer
            rxFramePos = 0;
            rxExpectedLen = 0;
            continue;
        }
        rxFrameBuf[rxFramePos++] = b;

        if (rxFramePos >= rxExpectedLen) {
            if (checkCrc(rxFrameBuf, rxExpectedLen)) {
                crsfProcessValidPacket(rxFrameBuf, rxExpectedLen);
            } else {
                crcErrorCount++;
            }
            rxFramePos = 0;
            rxExpectedLen = 0;
        }
    }

    // Timeout watchdogs
    uint32_t now = millis();
    if (telemetryActive && (now - lastLinkStatsFrameTime > 1000)) {
        telemetryActive = false;
#ifdef CRSFDEBUG
        Serial.println("\n=================================");
        Serial.println("[ALERT] !!! TELEMETRY LOST !!!");
        Serial.println("=================================");
#endif
    }
    if (rxBattery.active && (now - lastBatteryFrameTime > 6500)) {
        rxBattery.active = false;
    }
    if (moduleConnected && (now - lastValidFrameTime > 2000)) {
        moduleConnected = false;
        syncPacketReceived = false;
        crsfShotLocked = false;
        pendingPhaseShiftUs = 0;
        targetIntervalUs=CRSF_TIME_BETWEEN_FRAMES_US;
        rxBattery.active=false;
    }
}
