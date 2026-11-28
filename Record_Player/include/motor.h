// motor.h - continuous-rotation servo (platter) on LEDC: speed -1..1, ramped
#pragma once                                              // include once
#include <Arduino.h>                                      // types

namespace motor {                                         // module namespace
void begin();                                             // start 50 Hz PWM, stopped
void setSpeed(float s);                                   // target speed -1..1 (0 = stop); approached gradually by update()
void stopNow();                                           // immediate stop (no ramp)
void update();                                            // call often: ramps toward the target
float speed();                                            // current (ramped) speed
int pulseUs();                                            // current pulse width (debug / trim)
}  // namespace motor
