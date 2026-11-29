// leds.cpp - Adafruit NeoPixel driver (see leds.h)
#include "leds.h"                                         // API
#include "pins.h"                                         // pin, count, brightness cap, smoothing defaults
#include <Adafruit_NeoPixel.h>                            // WS2812 (RMT on the ESP32-S3)

namespace {                                               // private
constexpr float FRAME_MS = 20.0f;                         // update() period (main.cpp calls it at 50 Hz)
constexpr uint8_t MAX_COLORS = 4;                         // palette size the website allows
Adafruit_NeoPixel strip(LED_COUNT, PIN_LED_DATA, NEO_GRB + NEO_KHZ800);  // the strip
leds::Mode g_mode = leds::Mode::Off;                      // current mode
leds::Style g_style = leds::Style::Colors;                // music look
uint32_t g_pal[MAX_COLORS] = {0xFF7A1A};                  // palette (warm orange default)
uint8_t g_palN = 1;                                       // colours in the palette
uint8_t g_r = 255, g_g = 120, g_b = 40;                   // solid colour (warm white default)
float g_attack = 0.0f, g_release = 0.0f;                  // per-frame smoothing factors (set in begin)
float g_env = 0.0f;                                       // smoothed loudness
float g_norm = 0.2f;                                      // running loudness reference (auto-gain for quiet songs)
uint16_t g_hue = 0;                                       // rainbow / colour-shift hue (0-65535)
float g_phase = 0.0f;                                     // palette position (in colours, wraps at g_palN)

float factor(uint16_t ms) { return ms ? 1.0f - expf(-FRAME_MS / ms) : 1.0f; }  // one-pole step for a time constant

uint32_t scaled(uint32_t c, uint8_t v) {                  // colour at brightness v (0-255), gamma corrected
  uint8_t r = ((c >> 16) & 0xFF) * v / 255, g = ((c >> 8) & 0xFF) * v / 255, b = (c & 0xFF) * v / 255;  // scale
  return strip.gamma32(strip.Color(r, g, b));             // perceptual
}

uint32_t blend(uint32_t a, uint32_t b, float t) {         // a..b at t (0..1)
  auto ch = [&](int s) { return (uint8_t)(((a >> s) & 0xFF) + (((int)((b >> s) & 0xFF) - (int)((a >> s) & 0xFF)) * t)); };  // one channel
  return ((uint32_t)ch(16) << 16) | ((uint32_t)ch(8) << 8) | ch(0);  // packed
}

uint32_t paletteAt(float pos) {                           // smooth colour at palette position pos (wraps)
  pos = fmodf(pos, (float)g_palN); if (pos < 0) pos += g_palN;  // wrap
  uint8_t i = (uint8_t)pos;                               // this colour
  return blend(g_pal[i], g_pal[(i + 1) % g_palN], pos - i);  // towards the next
}
}  // namespace

namespace leds {                                          // public API

void begin() {                                            // start
  strip.begin();                                          // RMT setup
  strip.setBrightness(LED_MAX_BRIGHTNESS);                // global current cap
  strip.clear(); strip.show();                            // all off
  setSmoothing(LED_ATTACK_MS, LED_RELEASE_MS);            // damping
}

void setMode(Mode m) { g_mode = m; if (m == Mode::Off) { strip.clear(); strip.show(); } }  // change mode (Off clears now)
Mode mode() { return g_mode; }                            // current mode
void setColor(uint8_t r, uint8_t g, uint8_t b) { g_r = r; g_g = g; g_b = b; }  // solid colour

void setStyle(Style s, const std::vector<uint32_t>& colors) {  // music look
  if (s == Style::Palette && colors.empty()) s = Style::Colors;  // nothing to show: fall back
  g_style = s;                                            // set
  if (s != Style::Palette) return;                        // palette only below
  g_palN = min<size_t>(colors.size(), MAX_COLORS);        // count
  for (uint8_t i = 0; i < g_palN; i++) g_pal[i] = colors[i] & 0xFFFFFF;  // copy
  g_phase = 0.0f;                                         // start at the first colour
}

void setStyle(const String& name, const std::vector<uint32_t>& colors) {  // by website name
  setStyle(name == "rainbow" ? Style::Rainbow : name == "palette" ? Style::Palette : Style::Colors, colors);  // unknown = colors
}

void setSmoothing(uint16_t attackMs, uint16_t releaseMs) { g_attack = factor(attackMs); g_release = factor(releaseMs); }  // damping

void update(float level) {                                // one animation frame (~50 Hz)
  switch (g_mode) {                                       // per mode
    case Mode::Off: return;                               // nothing to draw
    case Mode::Solid:                                     // one colour
      strip.fill(strip.Color(g_r, g_g, g_b));             // fill
      break;                                              // show below
    case Mode::Rainbow:                                   // moving rainbow (not music driven)
      g_hue += 256;                                       // ~5 s per cycle at 50 Hz
      for (uint16_t i = 0; i < LED_COUNT; i++)            // each LED
        strip.setPixelColor(i, strip.gamma32(strip.ColorHSV(g_hue + i * 65536UL / LED_COUNT)));  // spread the hues
      break;                                              // show below
    case Mode::Music: {                                   // brightness follows the music, damped
      g_env += (level - g_env) * (level > g_env ? g_attack : g_release);  // smoothed rise and fall
      g_norm = max(g_env, g_norm * 0.999f);               // slow-falling reference (adapts to the song's loudness)
      g_norm = max(g_norm, 0.05f);                        // don't amplify near-silence
      float b = constrain(g_env / g_norm, 0.0f, 1.0f);    // 0..1 relative loudness
      uint8_t v = (uint8_t)(20 + b * 235);                // brightness with a dim floor
      if (g_style == Style::Colors) {                     // whole strip, hue drifting
        g_hue += 40 + (uint16_t)(b * 400);                // faster on loud passages
        strip.fill(strip.gamma32(strip.ColorHSV(g_hue, 220, v)));  // fill
      } else if (g_style == Style::Rainbow) {             // rainbow around the strip
        g_hue += 96 + (uint16_t)(b * 300);                // turns faster on loud passages
        for (uint16_t i = 0; i < LED_COUNT; i++)          // each LED
          strip.setPixelColor(i, strip.gamma32(strip.ColorHSV(g_hue + i * 65536UL / LED_COUNT, 255, v)));  // spread
      } else {                                            // palette spread around the strip, slowly rotating
        g_phase += 0.003f + b * 0.012f;                   // ~5-15 s per colour
        if (g_phase >= g_palN) g_phase -= g_palN;         // wrap
        for (uint16_t i = 0; i < LED_COUNT; i++)          // each LED
          strip.setPixelColor(i, scaled(paletteAt(g_phase + (float)i * g_palN / LED_COUNT), v));  // its colour
      }
      break;                                              // show below
    }
  }
  strip.show();                                           // push to the strip
}

}  // namespace leds
