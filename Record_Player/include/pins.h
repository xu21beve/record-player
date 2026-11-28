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
constexpr uint16_t LED_COUNT = 24;                        // number of LEDs on the strip (set to your strip)
constexpr uint8_t LED_MAX_BRIGHTNESS = 80;                // 0-255 global cap (current budget: ~60 mA per LED at full white)

// ---- Continuous-rotation servo (platter motor) ----
constexpr uint8_t PIN_SERVO = 1;                          // servo signal
constexpr int SERVO_STOP_US = 1500;                       // pulse that should stop the servo
constexpr int SERVO_TRIM_US = 0;                          // adjust until `m 0` really stops it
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
