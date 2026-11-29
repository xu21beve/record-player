// leds.h - WS2812 strip: solid colour, rainbow, and music mode (brightness follows the audio loudness, smoothed)
#pragma once                                              // include once
#include <Arduino.h>                                      // types
#include <vector>                                         // palette

namespace leds {                                          // module namespace
enum class Mode { Off, Solid, Rainbow, Music };           // display modes
enum class Style { Colors, Rainbow, Palette };            // how Music mode looks (set per song on the website)
void begin();                                             // start the strip (all off)
void setMode(Mode m);                                     // change mode
Mode mode();                                              // current mode
void setColor(uint8_t r, uint8_t g, uint8_t b);           // colour for Solid
void setStyle(Style s, const std::vector<uint32_t>& colors = {});  // Music look; Palette uses 1-4 0xRRGGBB colours (1 = a single colour)
void setStyle(const String& name, const std::vector<uint32_t>& colors);  // same, by website name: "colors", "rainbow", "palette"
void setSmoothing(uint16_t attackMs, uint16_t releaseMs); // music brightness damping (defaults LED_ATTACK_MS / LED_RELEASE_MS)
void update(float audioLevel);                            // call at ~50 Hz; audioLevel = audio::level() (0..1)
}  // namespace leds
