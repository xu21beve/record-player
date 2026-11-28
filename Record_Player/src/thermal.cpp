// thermal.cpp - thermistor + fan (see thermal.h)
#include "thermal.h"                                      // API
#include "pins.h"                                         // pins and thermistor constants

namespace {                                               // private
float g_temp = NAN;                                       // last temperature (C)
uint32_t g_mv = 0;                                        // last divider voltage (mV)
bool g_fan = false;                                       // fan state
bool g_fault = false;                                     // sensor fault
constexpr uint32_t FAULT_LOW_MV = 50;                     // below: shorted to GND (or open, depending on the side)
constexpr uint32_t FAULT_HIGH_MV = 3250;                  // above: open (or shorted to 3V3)

void setFan(bool on) {                                    // drive the MOSFET gate
  if (!FAN_ENABLED) { g_fan = false; return; }            // fan disabled (no MOSFET yet): never touch the pin
  g_fan = on; digitalWrite(PIN_FAN, on ? HIGH : LOW);     // switch
}
}  // namespace

namespace thermal {                                       // public API
void begin() {                                            // set up
  if (FAN_ENABLED) pinMode(PIN_FAN, OUTPUT);              // fan pin only when the fan is fitted
  setFan(false);                                          // fan off
  analogReadResolution(12);                               // 12-bit ADC
  analogSetPinAttenuation(PIN_THERM, ADC_11db);           // full 0-3.1 V range
}

void update() {                                           // read and control
  uint32_t sum = 0;                                       // average 16 readings (ADC noise)
  for (int i = 0; i < 16; i++) sum += analogReadMilliVolts(PIN_THERM);  // calibrated mV
  g_mv = sum / 16;                                        // mean
  g_fault = g_mv < FAULT_LOW_MV || g_mv > FAULT_HIGH_MV;  // impossible reading
  if (g_fault) { g_temp = NAN; setFan(true); return; }    // failsafe: cool anyway
  float v = (float)g_mv;                                  // node voltage
  float r = THERM_NTC_TO_GND ? THERM_R_FIXED * v / (THERM_VCC_MV - v)  // NTC on the bottom
                             : THERM_R_FIXED * (THERM_VCC_MV - v) / v; // NTC on top
  g_temp = 1.0f / (1.0f / 298.15f + logf(r / THERM_R0) / THERM_BETA) - 273.15f;  // Beta equation
  if (!g_fan && g_temp >= FAN_ON_C) setFan(true);         // too warm: on
  else if (g_fan && g_temp <= FAN_OFF_C) setFan(false);   // cooled down: off
}

float tempC() { return g_temp; }                          // temperature
uint32_t millivolts() { return g_mv; }                    // divider voltage
bool fanOn() { return g_fan; }                            // fan
bool sensorFault() { return g_fault; }                    // fault
}  // namespace thermal
