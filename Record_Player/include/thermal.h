// thermal.h - NTC thermistor on an ADC pin + on/off fan with hysteresis (fan forced on if the sensor reading is impossible)
#pragma once                                              // include once
#include <Arduino.h>                                      // types

namespace thermal {                                       // module namespace
void begin();                                             // set up ADC and fan pin (fan off)
void update();                                            // read the temperature and switch the fan (call ~1 Hz)
float tempC();                                            // last temperature (NAN if the sensor is faulty)
uint32_t millivolts();                                    // last divider voltage
bool fanOn();                                             // fan state
bool sensorFault();                                       // open or shorted thermistor (fan forced on)
}  // namespace thermal
