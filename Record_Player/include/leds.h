// leds.h - WS2812 strip: solid colour, rainbow, and music mode (brightness follows the audio loudness)
#pragma once                                              // include once
#include <Arduino.h>                                      // types

namespace leds {                                          // module namespace
enum class Mode { Off, Solid, Rainbow, Music };           // display modes
void begin();                                             // start the strip (all off)
void setMode(Mode m);                                     // change mode
Mode mode();                                              // current mode
void setColor(uint8_t r, uint8_t g, uint8_t b);           // colour for Solid (and the base hue for Music)
void update(float audioLevel);                            // call at ~50 Hz; audioLevel = audio::level() (0..1)
}  // namespace leds
