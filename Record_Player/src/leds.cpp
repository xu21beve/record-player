// leds.cpp - Adafruit NeoPixel driver (see leds.h)
#include "leds.h"                                         // API
#include "pins.h"                                         // pin, count, brightness cap
#include <Adafruit_NeoPixel.h>                            // WS2812 (RMT on the ESP32-S3)

namespace {                                               // private
Adafruit_NeoPixel strip(LED_COUNT, PIN_LED_DATA, NEO_GRB + NEO_KHZ800);  // the strip
leds::Mode g_mode = leds::Mode::Off;                      // current mode
uint8_t g_r = 255, g_g = 120, g_b = 40;                   // solid colour (warm white default)
float g_env = 0.0f;                                       // music envelope 0..1
float g_norm = 0.2f;                                      // running loudness reference (auto-gain for quiet songs)
uint16_t g_hue = 0;                                       // rainbow / music hue (0-65535)
}  // namespace

namespace leds {                                          // public API

void begin() {                                            // start
  strip.begin();                                          // RMT setup
  strip.setBrightness(LED_MAX_BRIGHTNESS);                // global current cap
  strip.clear(); strip.show();                            // all off
}

void setMode(Mode m) { g_mode = m; if (m == Mode::Off) { strip.clear(); strip.show(); } }  // change mode (Off clears now)
Mode mode() { return g_mode; }                            // current mode
void setColor(uint8_t r, uint8_t g, uint8_t b) { g_r = r; g_g = g; g_b = b; }  // solid colour

void update(float level) {                                // one animation frame (~50 Hz)
  switch (g_mode) {                                       // per mode
    case Mode::Off: return;                               // nothing to draw
    case Mode::Solid:                                     // one colour
      strip.fill(strip.Color(g_r, g_g, g_b));             // fill
      break;                                              // show below
    case Mode::Rainbow:                                   // moving rainbow
      g_hue += 256;                                       // ~5 s per cycle at 50 Hz
      for (uint16_t i = 0; i < LED_COUNT; i++)            // each LED
        strip.setPixelColor(i, strip.gamma32(strip.ColorHSV(g_hue + i * 65536UL / LED_COUNT)));  // spread the hues
      break;                                              // show below
    case Mode::Music: {                                   // brightness follows the music
      g_env = level > g_env ? level : g_env * 0.90f;      // fast attack, ~200 ms decay
      g_norm = max(g_env, g_norm * 0.999f);               // slow-falling reference (adapts to the song's loudness)
      g_norm = max(g_norm, 0.05f);                        // don't amplify near-silence
      float b = constrain(g_env / g_norm, 0.0f, 1.0f);    // 0..1 relative loudness
      g_hue += 40 + (uint16_t)(b * 400);                  // hue drifts faster on loud passages
      uint8_t v = (uint8_t)(20 + b * 235);                // brightness with a dim floor
      strip.fill(strip.gamma32(strip.ColorHSV(g_hue, 220, v)));  // whole strip
      break;                                              // show below
    }
  }
  strip.show();                                           // push to the strip
}

}  // namespace leds
