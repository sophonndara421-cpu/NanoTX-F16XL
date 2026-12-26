#pragma once
#ifndef OLED_H
#define OLED_H
//#define TIMINGDEBUG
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
#include <Wire.h>
#include "crsf.h"
#include "elrs.h"
#include "config.h"
#include "params.h"
#include <U8g2lib.h>

// NanoTX hardware: 0.42" 72x40 SSD1306 "ER" panel on the shared I2C pins.
// Some sellers ship a 128x64 controller with the visible area offset; if your
// screen shows a garbled or displaced image, the panel is the wrong variant —
// swap the module rather than rebuilding for a different driver.
extern U8G2_SSD1306_72X40_ER_F_HW_I2C display;
//----- OLED Screen setup  -------------------
const int OLED_X_OFFSET = 0; // Standard alignment for 0.42" 72x40 on 128px space
const int OLED_Y_OFFSET = 0; // Adjusted to shift the 40px matrix vertically if needed
const int OLED_WIDTH = 72;
const int OLED_HEIGHT = 40;

enum displayState {MAIN_PAGE, ELRS_STATS, ELRS_MENU, CHANNEL_OUTPUTS, CHANNEL_MENU, DIAGNOSTICS, MODEL_FINDER, CALIBRATION};
extern displayState currentScreen;
enum menuMode { MENU_BROWSE, MENU_EDIT };
extern menuMode menuState;

void initDisplay();
void drawBootLogo();
void nextScreen();

// Double-buffered display path: draw into `display` (loop task), hand the finished
// frame to the display task with copyFrameToPanel(), which sits in its own U8g2
// object and flushes over I2C with flushDisplay(). The render path never blocks
// on I2C and the two tasks never touch the same U8g2 instance.
uint16_t displayFrameBytes();
void copyFrameToPanel();
void flushDisplay();

void drawHomeScreen(float volts,const CRSF &rx,bool armed,bool low,bool reflex,const char *warning,uint32_t sec,int throttle);
void drawDiagnostics(uint32_t period,uint32_t late,uint32_t missed,uint32_t crc,uint32_t drops=0);
void drawElrsStatsScreen(const ELRS& elrs, const CRSF& crsf);
void drawChannelOutputsScreen(int16_t channels[], int16_t min, int16_t max, bool elevonMix);


void drawCalibrationScreen(int stage, int secondsLeft, const int *raw);

void drawMenuScreen(const ParamCollection& menu);
void drawScrollingMenuValue(const char* text, int textX, int textY, int displayAreaWidth);
void drawMenuItem(const crsfParameter& menuItem, int offsetX, int offsetY);
void animateMenu(const ParamCollection& menu);
void drawEditValue(const crsfParameter& menuItem, int32_t editValue, int offsetX, int offsetY);
void animateEditValue(const ParamCollection& menu);
void drawScrollingPopupText(const char* text, int textX, int textY, int displayAreaWidth);
void drawPopup(const ParamCollection& menu);
int  navigateMenu(ParamCollection &menu, uint8_t direction);
void handleNavigation(int navigate, Handset& handset, ELRS& elrs, bool& startCalibration );
void drawModelFinderScreen(int raw, int avg, int strength);


// NanoTX Logo
// Dimensions: 72 x 40 pixels
const uint8_t nanotx_logo_72x40[] U8X8_PROGMEM = {
  0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b00000000,
  0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b00000000,
  0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b00000000,
  0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b00000000,
  0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b00000000,
  0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b00000000,
  0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b00001100, 0b00000000,
  0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b00000010, 0b00001000,
  0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b00001010, 0b00010000,
  0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b00100101, 0b00100100,
  0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b10010100, 0b00101001,
  0b00000000, 0b11111100, 0b11111111, 0b11111111, 0b11111111, 0b11111111, 0b11111111, 0b11010100, 0b00101001,
  0b10000000, 0b11111111, 0b11111111, 0b11111111, 0b11111111, 0b11111111, 0b11111111, 0b11000100, 0b00101000,
  0b11000000, 0b00000001, 0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b01100000, 0b00100100,
  0b11100000, 0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b00110000, 0b00010000,
  0b01100000, 0b00111000, 0b00000110, 0b00000000, 0b00000000, 0b11000000, 0b10011111, 0b00010001, 0b00000000,
  0b00110000, 0b01111000, 0b00000110, 0b00000000, 0b00000000, 0b00000000, 0b10000111, 0b00001011, 0b00100000,
  0b00110000, 0b01111000, 0b11000110, 0b11001111, 0b10001111, 0b00001111, 0b00000111, 0b00001111, 0b01100000,
  0b00110000, 0b10011000, 0b01100110, 0b11001100, 0b11011100, 0b00011000, 0b00000111, 0b00001110, 0b01100000,
  0b00110000, 0b10011000, 0b01100111, 0b11001100, 0b11011000, 0b00011000, 0b00000111, 0b00011111, 0b01100000,
  0b00110000, 0b00011000, 0b01100111, 0b11001100, 0b11011000, 0b00011000, 0b10000111, 0b00011001, 0b00110000,
  0b01100000, 0b00011000, 0b11000110, 0b11001111, 0b10011000, 0b00001111, 0b11000111, 0b00110000, 0b00110000,
  0b11100000, 0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b00011000,
  0b11000000, 0b00000001, 0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b00001110,
  0b00000000, 0b11111111, 0b11111111, 0b11111111, 0b11111111, 0b11111111, 0b11111111, 0b11111111, 0b00000111,
  0b00000000, 0b11111100, 0b11111111, 0b11111111, 0b11111111, 0b11111111, 0b11111111, 0b11111111, 0b00000000,
  0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b00000000,
  0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b00000000,
  0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b00000000,
  0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b00000000,
  0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b00000000,
  0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b00000000,
  0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b00000000,
  0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b00000000,
  0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b00000000,
  0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b00000000,
  0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b00000000,
  0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b00000000,
  0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b00000000,
  0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b00000000, 0b00000000,
};

#endif
