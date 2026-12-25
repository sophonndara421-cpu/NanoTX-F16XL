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

#include <Arduino.h>
#include <stdint.h>

// NanoTX PCB uses non-inverted full-duplex UART0 at 921600 8N1.
//#define CRSFDEBUG

#define ELRS_PORT Serial0

// Basic setup
#define CRSF_MAX_CHANNEL        16
#define CRSF_FRAME_SIZE_MAX     64
// Define channel input limits
#define CRSF_DIGITAL_CHANNEL_MIN 172
#define CRSF_DIGITAL_CHANNEL_MID 992
#define CRSF_DIGITAL_CHANNEL_MAX 1811

// internal crsf variables
#define CRSF_TIME_NEEDED_PER_FRAME_US   1100 // 700 ms + 400 ms for potential ad-hoc request
#define SERIAL_BAUDRATE                 921600
#define CRSF_TIME_BETWEEN_FRAMES_US     2000   // 500Hz
#define CRSF_SYNC_MIN_INTERVAL_US       1000   // 1000Hz ceiling
#define CRSF_SYNC_MAX_INTERVAL_US       50000  // 20Hz floor
#define CRSF_RX_BYTE_TIMEOUT_US         12000  // Allow fragmented frames across 250Hz reads
#define CRSF_PAYLOAD_OFFSET             offsetof(crsfFrameDef_t, type)
#define CRSF_MAX_PACKET_SIZE            64
#define CRSF_QUEUE_SIZE                 8  // Must be a power of 2 (2, 4, 8, 16) for fast masking
#define CRSF_MSP_RX_BUF_SIZE            128
#define CRSF_MSP_TX_BUF_SIZE            128
#define CRSF_PAYLOAD_SIZE_MAX           60
#define CRSF_PACKET_LENGTH              22
#define CRSF_PACKET_SIZE                26
#define CRSF_FRAME_LENGTH               24 // length of type + payload + crc
#define CRSF_CMD_PACKET_SIZE            8
#define CRSF_TLM_PACKET_SIZE            10
#define CRSF_SUBTYPE_OPENTX_SYNC        0x10

// ELRS (CRSF) Frame types
#define ELRS_CHANNELS                   0x16
#define ELRS_BATTERY_SENSOR             0x08
#define ELRS_LINK_STATS                 0x14
#define ELRS_DEVICE_PING                0x28
#define ELRS_DEVICE_INFO                0x29
#define ELRS_SETTINGS_RESPONSE          0x2B
#define ELRS_SETTINGS_READ              0x2C
#define ELRS_HEARTBEAT                  0x2D
#define ELRS_STATUS                     0x2E
#define ELRS_RADIO_ID                   0x3A

// Device addressess
#define HANDSET_ADDRESS                 0xEA
#define MODULE_ADDRESS                  0xEE
#define LUA_SCRIPT_ADDRESS              0xEF
#define BROADCAST_ADDRESS               0x00

// ELRS commands (for Jumper Aion ELRS3.6.0)
#define ELRS_PKT_RATE_COMMAND           0x01
#define ELRS_TLM_RATIO_COMMAND          0x02
#define ELRS_SWITCH_MODE_COMMAND        0x03
#define ELRS_MODEL_MATCH_COMMAND        0x05
#define ELRS_POWER_COMMAND              0x07
#define ELRS_DYNAMIC_POWER_COMMAND      0x08
#define ELRS_WIFI_COMMAND               0x10
#define ELRS_RXWIFI_COMMAND             0x11
#define ELRS_BLE_JOYSTIC_COMMAND        0x12 //  Not on ESP8266
#define ELRS_BIND_COMMAND               0x13
#define ELRS_START_COMMAND              0x04
#define ELRS_END_COMMAND                0x05
#define ELRS_SETTINGS_WRITE             0x2D
#define SYNC_BYTE                       0xC8

// ELRS module UART0
extern HardwareSerial ELRS_PORT;

// Structure to hold an individual raw command packet
struct crsfPacket {
    uint8_t length;
    uint8_t data[CRSF_MAX_PACKET_SIZE];
};

class crsfPacketQueue {
private:
    crsfPacket _buffer[CRSF_QUEUE_SIZE];
    uint8_t _head; // Points to the next write slot
    uint8_t _tail; // Points to the next read slot
    // Mask helper for ultra-fast ring wrapping without using slow modulo (%) math
    static const uint8_t _mask = CRSF_QUEUE_SIZE - 1;

public:
    crsfPacketQueue() : _head(0), _tail(0) {}

    // Check if queue has data
    bool hasItems() {return _head != _tail;}

    // Push a raw packet into the queue
    bool push(const uint8_t* rawData, uint8_t len) {
        if (len > CRSF_MAX_PACKET_SIZE) return false; // Safety check
        uint8_t nextHead = (_head + 1) & _mask;
        if (nextHead == _tail) {
            return false; // Queue Overflow (Full)
        }
        _buffer[_head].length = len;
        memcpy(_buffer[_head].data, rawData, len);
        _head = nextHead; // Atomic index advance
        return true;
    }

    // Pull the next packet out of the queue
    bool pop(crsfPacket& outPacket) {
        if (_head == _tail) {
            return false; // Queue Underflow (Empty)
        }
        outPacket = _buffer[_tail];
        _tail = (_tail + 1) & _mask; // Atomic index advance
        return true;
    }

    // Single owner; task crossings use FreeRTOS queues.
    void clear() {
       _head = 0;
       _tail = 0;
    }
};


struct crsfLinkStats {
  int16_t uplinkRssi1;     // Antenna 1 RSSI (converted to negative dBm)
  int16_t uplinkRssi2;     // Antenna 2 RSSI (converted to negative dBm)
  uint8_t uplinkLQ;        // Link Quality (0 - 100%)
  int8_t  uplinkSNR;       // Signal to Noise Ratio (dB)
  uint8_t activeAntenna;   // 0 = Ant1, 1 = Ant2
  uint8_t rfMode;          // ExpressLRS Air Rate Index
  uint8_t txPower;         // Module Power Level Index
  int16_t downlinkRssi;    // Telemetry RSSI (converted to negative dBm)
  uint8_t downlinkLQ;      // Telemetry Link Quality (0 - 100%)
  int8_t  downlinkSNR;     // Telemetry SNR (dB)
};

struct crsfBatteryTelemetry {
  float voltageV;          // Flight battery voltage (e.g., RadioMaster ER6 4S VBAT wire)
  float currentA;          // Current draw in Amps (if ESC/FC sensor present)
  uint32_t capacityMah;    // Consumed mAh
  uint8_t remainingPct;    // Remaining %
  bool active;             // True while fresh 0x08 frames are arriving
};


class CRSF {
public:
   // Properties
   crsfLinkStats linkStats;
   crsfBatteryTelemetry rxBattery;
   bool moduleConnected = false;
   bool telemetryActive = false;
   bool crsfShotLocked = false;
   uint32_t lastValidFrameTime = 0;
   uint32_t crcErrorCount = 0;
   crsfPacketQueue commandQueue;    // Outgoing
   crsfPacketQueue telemetryQueue;  // Incoming

   // Methods
   void begin(uint8_t rxPin, uint8_t txPin, bool halfDuplex);
   void crsfSendChannels(int16_t channels[]);
   void crsfSendCommand(uint8_t command, uint8_t value);  // Enqueue command
   void crsfQueuePacket(uint8_t packet[], uint8_t packetLength);
   void crsfSendQueuedCommand();  // Send one command from command queue
   void crsfReadTelemetry();  //Read and enqueue telem packets
   uint32_t crsfNextInterval();
   uint32_t nominalUs() const {return targetIntervalUs;}

   // Raw UART passthrough (USB firmware updates for the radio module).
   // While active, no RC/config frames are produced and all traffic is
   // forwarded verbatim between Serial (USB CDC) and the module UART.
   void passthroughBegin(uint32_t baud);
   void passthroughEnd();
   void passthroughService();      // Move available bytes both directions
   bool passthroughActive() const { return passthroughMode; }

private:
   bool isHalfDuplex = false;
   bool passthroughMode = false;
   uint8_t uartRxPin = 0, uartTxPin = 0;
   // Variables to track sync offsets
   uint32_t targetIntervalUs = CRSF_TIME_BETWEEN_FRAMES_US;
   int32_t currentPhaseShift = 0;
   int32_t pendingPhaseShiftUs = 0;
   int32_t averagePhaseShift = 0;
   int32_t cumulativePhaseShift = 0;
   int16_t phaseShiftHistory[256];
   uint8_t syncPacketCount = 0;
   bool syncPacketReceived = false;
   uint32_t lastSyncPacketTime = 0;

   uint32_t lastLinkStatsFrameTime = 0;
   uint32_t lastBatteryFrameTime = 0;
   uint32_t lastLinkStatRequestTime = 0;
   uint32_t lastSyncPacketDisplay = 0;

   // Non-blocking byte-wise CRSF RX parser state
   uint8_t rxFrameBuf[CRSF_MAX_PACKET_SIZE];
   uint8_t rxFramePos = 0;
   uint8_t rxExpectedLen = 0;
   uint32_t rxLastByteUs = 0;

   void crsfWritePacket(uint8_t packet[], uint8_t packetLength);
   void crsfParseLinkStatsPacket(uint8_t rxBuffer[]);
   void crsfParseBatteryPacket(uint8_t rxBuffer[]);
   void crsfParseElrsSyncPacket(uint8_t rxBuffer[]);
   void crsfProcessValidPacket(uint8_t rxBuffer[], uint8_t totalPacketBytesCount);
};
