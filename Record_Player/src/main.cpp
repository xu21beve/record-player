// main.cpp - record player: bring-up commands over serial + record-driven playback (auto mode)
#include <Arduino.h>                                      // core
#include "pins.h"                                         // pins and constants
#include "ultrasonic.h"                                   // HC-SR04
#include "record_detect.h"                                // distance -> record / empty / lifted
#include "audio_player.h"                                 // MP3 + tone over I2S
#include "leds.h"                                         // WS2812
#include "motor.h"                                        // platter servo
#include "thermal.h"                                      // thermistor + fan
#include "storage.h"                                      // songs on flash
#include "wifi_sync.h"                                    // cloud song sync

Ultrasonic sonar;                                         // distance sensor
RecordDetect detect;                                      // platter state
bool autoMode = false;                                    // record-driven playback (off during bring-up; `a` toggles)
bool streamDist = false;                                  // `u`: print distances
String line;                                              // serial input buffer

void help() {                                             // command list
  Serial.println(F(
      "commands:\n"
      "  u            stream distance + platter state (again to stop)\n"
      "  t [hz]       2 s test tone (default 1000 Hz)\n"
      "  p            play the first stored song      x  stop\n"
      "  v <0-1>      volume\n"
      "  l r g b      LEDs solid colour   l rainbow | l music | l off\n"
      "  l style colors|rainbow   l palette ff0000 0000ff ...   music look (songs set their own)\n"
      "  l smooth <attack ms> <release ms>   music brightness damping\n"
      "  m <-1..1>    platter servo speed (0 = stop)\n"
      "  f            temperature, divider voltage, fan\n"
      "  d            list stored songs and free space\n"
      "  s            sync songs with the website now\n"
      "  a            auto mode on/off (record on platter -> spin + play its song)\n"
      "  h            this help"));
}

void listSongs() {                                        // `d`
  for (const Song& s : storage::songs())                  // each song
    Serial.printf("  %-12s slot %d  %7u B  %s\n", s.id.c_str(), s.slot, s.size, s.title.c_str());  // one line
  Serial.printf("  free %u of %u B\n", (unsigned)storage::freeBytes(), (unsigned)storage::totalBytes());  // space
}

bool playSong(int slot) {                                 // play a record's song (0 = first stored) with its light look
  Song s;                                                 // the song
  if (!storage::findSlot(slot, s) || !audio::play(storage::pathFor(s.id).c_str())) return false;  // none / missing
  leds::setStyle(s.lights, s.colors);                     // its look (from the website)
  leds::setMode(leds::Mode::Music);                       // LEDs follow the music
  Serial.printf("[play] %s  lights %s\n", s.title.c_str(), s.lights.c_str());  // log
  return true;                                            // playing
}

void ledCommand(String arg) {                             // `l ...`
  if (arg == "rainbow") leds::setMode(leds::Mode::Rainbow);  // rainbow
  else if (arg == "music") leds::setMode(leds::Mode::Music);  // music
  else if (arg == "off") leds::setMode(leds::Mode::Off);  // off
  else if (arg.startsWith("style")) { arg.remove(0, 5); arg.trim(); leds::setStyle(arg, {}); leds::setMode(leds::Mode::Music); }  // colors / rainbow
  else if (arg.startsWith("palette")) {                   // palette of hex colours
    std::vector<uint32_t> cols;                           // parsed
    char buf[81]; strlcpy(buf, arg.c_str() + 7, sizeof buf);  // copy after the word
    for (char* t = strtok(buf, " ,#"); t && cols.size() < 4; t = strtok(nullptr, " ,#")) cols.push_back(strtoul(t, nullptr, 16));  // each
    leds::setStyle(leds::Style::Palette, cols); leds::setMode(leds::Mode::Music);  // show
  } else if (arg.startsWith("smooth")) {                  // damping
    int a = LED_ATTACK_MS, r = LED_RELEASE_MS;            // defaults
    sscanf(arg.c_str() + 6, "%d %d", &a, &r);             // parse
    leds::setSmoothing(a, r); Serial.printf("smoothing: attack %d ms, release %d ms\n", a, r);  // set
  } else {                                                // r g b
    int r = 0, g = 0, b = 0;                              // components
    sscanf(arg.c_str(), "%d %d %d", &r, &g, &b);          // parse
    leds::setColor(r, g, b); leds::setMode(leds::Mode::Solid);  // show
  }
}

void command(String c) {                                  // handle one serial line
  c.trim();                                               // strip CR/spaces
  if (c.isEmpty()) return;                                // blank
  char k = c[0];                                          // command letter
  String arg = c.substring(1); arg.trim();                // rest of the line
  switch (k) {                                            // dispatch
    case 'u': streamDist = !streamDist; break;            // toggle distance stream
    case 't': audio::tone(arg.length() ? arg.toInt() : 1000, 2000); break;  // tone
    case 'p':                                             // play first song
      if (!playSong(0)) Serial.println("no song stored (uploadfs data/songs/*.mp3 or sync)");  // none
      break;                                              // done
    case 'x': audio::stop(); break;                       // stop
    case 'v': audio::setVolume(arg.toFloat()); break;     // volume
    case 'l': ledCommand(arg); break;                     // LEDs
    case 'm': motor::setSpeed(arg.toFloat()); break;      // servo speed
    case 'f':                                             // thermal
      Serial.printf("temp %.1f C  divider %u mV  fan %s%s\n", thermal::tempC(), thermal::millivolts(),
                    !FAN_ENABLED ? "disabled (FAN_ENABLED in pins.h)" : thermal::fanOn() ? "ON" : "off",  // fan state
                    thermal::sensorFault() ? (FAN_ENABLED ? "  (SENSOR FAULT: fan forced on)" : "  (SENSOR FAULT)") : "");  // report
      break;                                              // done
    case 'd': listSongs(); break;                         // songs
    case 's': wifisync::request(); break;                 // sync (prints the Wi-Fi state)
    case 'a': autoMode = !autoMode; Serial.printf("auto mode %s\n", autoMode ? "ON" : "off"); break;  // auto
    default: help(); break;                               // help / unknown
  }
}

void onPlatterChange() {                                  // auto mode: react to the record sensor
  PlatterState s = detect.state();                        // new state
  Serial.printf("[platter] %s %d\n", RecordDetect::name(s), detect.slot());  // log
  if (!autoMode) return;                                  // bring-up: just log
  if (s == PlatterState::Record) {                        // a record was placed
    if (detect.slot() <= 0 || !playSong(detect.slot())) { Serial.printf("no song assigned to record %d (set it on the website)\n", detect.slot()); return; }  // unassigned
    motor::setSpeed(PLAY_SPEED);                          // spin
  } else {                                                // empty or lifted
    audio::stop();                                        // silence
    motor::setSpeed(0.0f);                                // stop spinning (ramped)
    leds::setColor(255, 120, 40); leds::setMode(leds::Mode::Solid);  // idle glow
  }
}

void setup() {                                            // start-up
  Serial.begin(115200);                                   // USB serial
  delay(500);                                             // let the monitor attach
  Serial.println("\n== record player ==");               // banner
  thermal::begin();                                       // fan off first
  motor::begin();                                         // servo stopped
  leds::begin();                                          // LEDs off
  sonar.begin(PIN_US_TRIG, PIN_US_ECHO);                  // distance sensor
  if (!storage::begin()) Serial.println("LittleFS mount FAILED");  // songs
  if (!audio::begin(storage::fs())) Serial.println("audio init FAILED");  // I2S + task
  wifisync::begin();                                      // Wi-Fi (connects in the background)
  listSongs();                                            // what we have
  help();                                                 // commands
}

void loop() {                                             // main loop (audio runs in its own task)
  static uint32_t tLed = 0, tTherm = 0, tPrint = 0;       // timers
  uint32_t now = millis();                                // time
  while (Serial.available()) {                            // serial input
    char ch = Serial.read();                              // one char
    if (ch == '\n') { command(line); line = ""; }         // end of line: run it
    else if (line.length() < 80) line += ch;              // collect
  }
  sonar.update();                                         // ping / collect echo
  detect.update(sonar.distanceMm());                      // classify
  if (detect.changed()) onPlatterChange();                // react
  motor::update();                                        // ramp
  if (now - tLed >= 20) { tLed = now; leds::update(audio::level()); }  // 50 Hz LEDs
  if (now - tTherm >= 1000) { tTherm = now; thermal::update(); }  // 1 Hz thermal + fan
  if (streamDist && now - tPrint >= 100) {                // 10 Hz distance print
    tPrint = now;                                         // timer
    Serial.printf("dist %4d mm (raw %4d)  %s %d\n", sonar.distanceMm(), sonar.lastRawMm(), RecordDetect::name(detect.state()), detect.slot());  // line
  }
  if (!audio::isPlaying() && wifisync::due()) wifisync::sync();  // sync only when silent (flash writes would stall playback)
}
