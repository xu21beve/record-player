// pins.h - every pin and hardware constant in one place (edit here, not in the drivers)
#pragma once                                              // include once
#include <Arduino.h>                                      // uint8_t etc.

// ---- HC-SR04 ultrasonic sensor (ECHO is 5 V: use a divider, e.g. 1k series + 2k to GND, before GPIO4) ----
constexpr uint8_t PIN_US_TRIG = 6;                        // trigger output
constexpr uint8_t PIN_US_ECHO = 4;                        // echo input (through the divider)

// ---- MAX98357A I2S amplifier ----
constexpr uint8_t PIN_I2S_DOUT = 7;                       // amp DIN
constexpr uint8_t PIN_I2S_BCLK = 8;                       // amp BCLK
constexpr uint8_t PIN_I2S_LRCLK = 9;                      // amp LRC (word select)

// ---- WS2812 LED strip ----
constexpr uint8_t PIN_LED_DATA = 17;                      // strip DIN (3.3 V data; add a 74AHCT125 if the first LED flickers)
constexpr uint16_t LED_COUNT = 30;                        // number of LEDs on the strip (set to your strip)
constexpr uint8_t LED_MAX_BRIGHTNESS = 80;                // 0-255 global cap (current budget: ~60 mA per LED at full white)
constexpr uint16_t LED_ATTACK_MS = 80;                    // music brightness rise time constant (higher = smoother, slower to react to beats)
constexpr uint16_t LED_RELEASE_MS = 400;                  // music brightness fall time constant (higher = longer glow after a beat)

// ---- PN532 NFC reader (I2C; record tags). NOT CONNECTED YET: see CLAUDE.md "PN532 NFC integration" ----
// Pins are suggestions: check they're broken out and free on your Freenove board. Set the PN532's DIP switches to I2C.
constexpr bool NFC_ENABLED = false;                       // true once the reader is wired and hooked up in main.cpp
constexpr uint8_t PIN_NFC_SDA = 15;                       // PN532 SDA
constexpr uint8_t PIN_NFC_SCL = 16;                       // PN532 SCL
constexpr uint8_t PIN_NFC_IRQ = 18;                       // PN532 IRQ (goes low when a tag is read)
constexpr uint8_t PIN_NFC_RST = 21;                       // PN532 RSTO/RST
constexpr uint32_t NFC_POLL_MS = 300;                     // restart a tag search this often while no tag answers
constexpr uint32_t NFC_ABSENT_MS = 1500;                  // tag unseen this long = record removed ("fall" time, like RECORD_OFF_MS)

// ---- Continuous-rotation servo (platter motor) ----
constexpr uint8_t PIN_SERVO = 1;                          // servo signal
constexpr int SERVO_STOP_US = 1500;                       // pulse that should stop the servo
constexpr int SERVO_TRIM_US = 0;                          // adjust until `m 0` really stops it (set SERVO_OFF_WHEN_STOPPED false while trimming)
constexpr bool SERVO_OFF_WHEN_STOPPED = true;             // at speed 0, send no pulses at all so the servo can't creep or twitch
constexpr int SERVO_RANGE_US = 500;                       // +/- span for full speed (1000-2000 us)
constexpr float PLAY_SPEED = 0.10f;                       // platter speed while playing (-1..1), low while powered from the Arduino 5 V

// ---- Thermistor (voltage divider on an ADC1 pin, which still works with Wi-Fi on) + fan ----
constexpr uint8_t PIN_THERM = 10;                         // ADC1_CH9: divider midpoint
constexpr bool THERM_NTC_TO_GND = true;                   // true: 3V3 - R_fixed - node - NTC - GND; false: NTC on top
constexpr float THERM_R_FIXED = 10000.0f;                 // fixed divider resistor (ohm)
constexpr float THERM_R0 = 10000.0f;                      // NTC resistance at 25 C (ohm)
constexpr float THERM_BETA = 3950.0f;                     // NTC Beta value (K)
constexpr float THERM_VCC_MV = 3300.0f;                   // divider supply (mV)
constexpr bool FAN_ENABLED = false;                       // false until the MOSFET is fitted: temperature is still read, GPIO11 is left untouched
constexpr uint8_t PIN_FAN = 11;                           // fan MOSFET gate (assumed pin; flyback diode across the fan)
constexpr float FAN_ON_C = 40.0f;                         // fan on at or above this temperature
constexpr float FAN_OFF_C = 35.0f;                        // fan off at or below this temperature
