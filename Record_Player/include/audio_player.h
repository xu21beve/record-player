// audio_player.h - MP3 playback to the MAX98357A over I2S, in its own task, with a loudness meter for the LEDs
#pragma once                                              // include once
#include <Arduino.h>                                      // types
#include <FS.h>                                           // fs::FS (LittleFS now, SD later)

namespace audio {                                         // module namespace
bool begin(fs::FS& fs);                                   // start the I2S output and the audio task (core 1)
bool play(const char* path);                              // play an MP3 file from the filesystem (stops anything playing)
void stop();                                              // stop playback / tone
void tone(uint16_t hz, uint32_t ms);                      // sine test tone (bring-up)
bool isPlaying();                                         // MP3 or tone active
void setVolume(float v);                                  // 0.0-1.0 (I2S gain)
float level();                                            // loudest block peak 0..1 since the last call (for the LEDs; call from one place)
}  // namespace audio
