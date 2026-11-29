// audio_player.cpp - ESP8266Audio MP3 chain + I2S output in a FreeRTOS task (see audio_player.h)
#include "audio_player.h"                                 // API
#include "pins.h"                                         // I2S pins
#include <AudioOutputI2S.h>                               // I2S output (MAX98357A)
#include <driver/i2s.h>                                   // i2s_zero_dma_buffer
#include <AudioGeneratorMP3.h>                            // MP3 decoder
#include <AudioFileSourceFS.h>                            // file source on any fs::FS
#include <AudioFileSourceBuffer.h>                        // read-ahead buffer (keeps playback smooth during flash reads)

namespace {                                               // private to this file

class LevelMeterI2S : public AudioOutputI2S {             // I2S output that also measures loudness
 public:
  LevelMeterI2S() : AudioOutputI2S(0, EXTERNAL_I2S) {}    // I2S port 0, external DAC/amp
  bool ConsumeSample(int16_t sample[2]) override {        // called for every stereo sample
    if (!AudioOutputI2S::ConsumeSample(sample)) return false;  // DMA full: the decoder will offer the same sample again
    int32_t m = (abs((int32_t)sample[0]) + abs((int32_t)sample[1])) / 2;  // mono magnitude
    if (m > peak_) peak_ = m;                             // block peak
    if (++count_ >= 512) {                                // every 512 samples (~12 ms at 44.1 kHz)
      float l = peak_ / 32768.0f;                         // block peak 0..1
      if (!fresh || l > held) held = l;                   // keep the loudest block since the LEDs last read
      fresh = true;                                       // new data for level()
      peak_ = 0; count_ = 0;                              // next block
    }
    return true;                                          // sample accepted
  }
  // The library's stop() marks I2S off without uninstalling the driver, so the next begin()
  // reinstalls it and IDF logs "register I2S object to platform failed". Keep the driver
  // installed and just silence it; begin() then only updates the sample rate.
  bool stop() override {
    if (i2sOn) i2s_zero_dma_buffer((i2s_port_t)portNo);   // flush to silence
    silence();                                            // LEDs see silence
    return true;                                          // driver stays installed
  }
  void silence() { held = 0.0f; fresh = true; }           // report 0 at the next read
  volatile float held = 0.0f;                             // loudest block peak since the last level() read
  volatile bool fresh = false;                            // held has data the LED code hasn't read yet
 private:
  int32_t peak_ = 0;                                      // running peak
  uint16_t count_ = 0;                                    // samples in this block
};

enum : uint8_t { CMD_PLAY, CMD_STOP, CMD_TONE };          // commands sent to the audio task
struct Cmd { uint8_t type; char path[96]; uint16_t hz; uint32_t ms; };  // one command

constexpr size_t BUFFER_BYTES = 64 * 1024;                // MP3 read-ahead buffer (PSRAM)
fs::FS* g_fs = nullptr;                                   // song filesystem
LevelMeterI2S* g_out = nullptr;                           // I2S output
AudioGeneratorMP3* g_mp3 = nullptr;                       // decoder (null when idle)
AudioFileSourceFS* g_file = nullptr;                      // open song
AudioFileSourceBuffer* g_buf = nullptr;                   // buffered source
uint8_t* g_bufMem = nullptr;                              // buffer memory
QueueHandle_t g_q = nullptr;                              // command queue
volatile bool g_playing = false;                          // MP3 or tone active (read from other tasks)
bool g_tone = false;                                      // tone active
uint16_t g_toneHz = 0;                                    // tone frequency
uint32_t g_toneEnd = 0;                                   // tone end (millis)
uint32_t g_tonePhase = 0;                                 // tone phase in samples
constexpr uint32_t TONE_RATE = 44100;                     // tone sample rate

void stopAll() {                                          // stop and free everything (audio task only)
  if (g_mp3) { if (g_mp3->isRunning()) g_mp3->stop(); delete g_mp3; g_mp3 = nullptr; }  // decoder (stop() also closes the source)
  if (g_buf) { delete g_buf; g_buf = nullptr; }           // buffer wrapper (memory is reused)
  if (g_file) { delete g_file; g_file = nullptr; }        // file
  if (g_tone) { g_out->stop(); g_tone = false; }          // tone: silence the output
  g_out->silence();                                       // LEDs see silence
  g_playing = false;                                      // idle
}

void startPlay(const char* path) {                        // open and start an MP3 (audio task only)
  stopAll();                                              // one thing at a time
  g_file = new AudioFileSourceFS(*g_fs, path);            // open the file
  if (!g_file->isOpen()) { Serial.printf("[audio] cannot open %s\n", path); stopAll(); return; }  // missing
  g_buf = new AudioFileSourceBuffer(g_file, g_bufMem, BUFFER_BYTES);  // read-ahead
  g_mp3 = new AudioGeneratorMP3();                        // decoder
  if (!g_mp3->begin(g_buf, g_out)) { Serial.printf("[audio] not an MP3? %s\n", path); stopAll(); return; }  // bad file
  g_playing = true;                                       // running
  Serial.printf("[audio] playing %s\n", path);            // log
}

void startTone(uint16_t hz, uint32_t ms) {                // sine test tone (audio task only)
  stopAll();                                              // one thing at a time
  g_out->SetRate(TONE_RATE); g_out->SetBitsPerSample(16); g_out->SetChannels(2);  // format
  if (!g_out->begin()) { Serial.println("[audio] I2S begin failed"); return; }  // start I2S
  g_toneHz = hz; g_toneEnd = millis() + ms; g_tonePhase = 0;  // parameters
  g_tone = true; g_playing = true;                        // running
  Serial.printf("[audio] tone %u Hz for %u ms (BCLK %d, LRC %d, DIN %d)\n", hz, (unsigned)ms, PIN_I2S_BCLK, PIN_I2S_LRCLK, PIN_I2S_DOUT);  // log
}

void pumpTone() {                                         // feed sine samples until the DMA is full
  while (true) {                                          // fill
    float s = sinf(2.0f * PI * g_toneHz * g_tonePhase / TONE_RATE);  // sample
    int16_t v = (int16_t)(s * 8000);                      // about -12 dBFS
    int16_t frame[2] = {v, v};                            // stereo
    if (!g_out->ConsumeSample(frame)) return;             // DMA full: try again next pass
    g_tonePhase = (g_tonePhase + 1) % TONE_RATE;          // advance (wraps each second)
  }
}

void task(void*) {                                        // audio task (core 1)
  Cmd c;                                                  // incoming command
  for (;;) {                                              // forever
    TickType_t wait = g_playing ? 0 : pdMS_TO_TICKS(50);  // idle: sleep on the queue
    if (xQueueReceive(g_q, &c, wait) == pdTRUE) {         // a command arrived
      if (c.type == CMD_PLAY) startPlay(c.path);          // play
      else if (c.type == CMD_TONE) startTone(c.hz, c.ms); // tone
      else stopAll();                                     // stop
    }
    if (g_mp3) {                                          // MP3 active
      if (!g_mp3->loop()) { Serial.println("[audio] finished"); stopAll(); }  // decode; false = end of file
    } else if (g_tone) {                                  // tone active
      pumpTone();                                         // feed samples
      if ((int32_t)(millis() - g_toneEnd) >= 0) { Serial.println("[audio] tone done"); stopAll(); }  // done
    }
    if (g_playing) vTaskDelay(1);                         // let other tasks run (DMA holds ~20 ms)
  }
}

bool send(const Cmd& c) { return g_q && xQueueSend(g_q, &c, pdMS_TO_TICKS(100)) == pdTRUE; }  // queue a command

}  // namespace

namespace audio {                                         // public API

bool begin(fs::FS& fs) {                                  // set up
  g_fs = &fs;                                             // song storage
  g_bufMem = (uint8_t*)ps_malloc(BUFFER_BYTES);           // PSRAM buffer
  if (!g_bufMem) g_bufMem = (uint8_t*)malloc(BUFFER_BYTES);  // fall back to internal RAM
  if (!g_bufMem) return false;                            // out of memory
  g_out = new LevelMeterI2S();                            // output
  g_out->SetPinout(PIN_I2S_BCLK, PIN_I2S_LRCLK, PIN_I2S_DOUT);  // BCLK, LRCLK (WS), DIN
  g_out->SetGain(0.3f);                                   // start quiet
  g_q = xQueueCreate(4, sizeof(Cmd));                     // command queue
  return xTaskCreatePinnedToCore(task, "audio", 8192, nullptr, 3, nullptr, 1) == pdPASS;  // core 1, above loop()
}

bool play(const char* path) {                             // play a file
  if (!g_fs || !g_fs->exists(path)) return false;         // missing
  Cmd c{CMD_PLAY, {0}, 0, 0};                             // command
  strlcpy(c.path, path, sizeof c.path);                   // path
  return send(c);                                         // queue
}

void stop() { Cmd c{CMD_STOP, {0}, 0, 0}; send(c); }      // stop
void tone(uint16_t hz, uint32_t ms) { Cmd c{CMD_TONE, {0}, hz, ms}; send(c); }  // tone
bool isPlaying() { return g_playing; }                    // state
void setVolume(float v) { if (g_out) g_out->SetGain(constrain(v, 0.0f, 1.0f)); }  // gain (library range 0-4; 1.0 is already loud on the MAX98357A)
float level() {                                           // loudness: peak since the last call, so the LEDs never miss a beat
  static float last = 0.0f;                               // repeated when no new block finished since the last call
  if (g_out && g_out->fresh) { last = g_out->held; g_out->fresh = false; }  // take it
  return last;                                            // 0..1
}

}  // namespace audio
