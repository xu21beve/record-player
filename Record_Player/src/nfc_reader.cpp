// nfc_reader.cpp - PN532 tag reader (see nfc_reader.h). NOT CONNECTED YET: see CLAUDE.md.
// How it polls without blocking: send InListPassiveTarget (the PN532 then searches on its own), and watch the IRQ pin.
// IRQ low = a tag answered: read its id and search again. No answer for NFC_POLL_MS: restart the search.
// The tag counts as removed once it hasn't been read for NFC_ABSENT_MS.
#include "nfc_reader.h"                                   // API
#include "pins.h"                                         // pins, timings
#include <Wire.h>                                         // I2C
#include <Adafruit_PN532.h>                               // PN532 driver

namespace {                                               // private
Adafruit_PN532* g_pn = nullptr;                           // driver (made in begin(): its constructor touches pins)
bool g_ok = false;                                        // reader answered
bool g_searching = false;                                 // a search command is pending
uint32_t g_searchStart = 0;                               // when it was sent (ms)
String g_seenUid;                                         // tag read most recently
uint32_t g_seenAt = 0;                                    // when (ms)
String g_uid;                                             // reported (debounced) tag, "" = none
bool g_changed = false;                                   // change flag
std::vector<String> g_recent;                             // newest first

String hex(const uint8_t* b, uint8_t n) {                 // bytes -> lowercase hex
  String s; char h[3];                                    // result, one byte
  for (uint8_t i = 0; i < n; i++) { snprintf(h, sizeof h, "%02x", b[i]); s += h; }  // each byte
  return s;                                               // e.g. "04a2b3c4d5e680"
}

void remember(const String& u) {                          // add to the recent list
  for (size_t i = 0; i < g_recent.size(); i++) if (g_recent[i] == u) { g_recent.erase(g_recent.begin() + i); break; }  // move to front
  g_recent.insert(g_recent.begin(), u);                   // newest first
  if (g_recent.size() > 8) g_recent.pop_back();           // cap
}

void startSearch() {                                      // ask the PN532 to look for one ISO14443A tag (NTAG / MIFARE)
  g_searching = g_pn->startPassiveTargetIDDetection(PN532_MIFARE_ISO14443A);  // returns once the PN532 acks
  g_searchStart = millis();                               // timer
}
}  // namespace

namespace nfc {                                           // public API

bool begin() {                                            // start
  Wire.begin(PIN_NFC_SDA, PIN_NFC_SCL, 100000);           // I2C on the NFC pins, 100 kHz
  g_pn = new Adafruit_PN532(PIN_NFC_IRQ, PIN_NFC_RST, &Wire);  // driver
  g_pn->begin();                                          // reset + wake
  uint32_t v = g_pn->getFirmwareVersion();                // check it answers
  if (!v) { Serial.println("[nfc] PN532 not found (check wiring, I2C DIP switches, 3.3 V)"); return g_ok = false; }  // missing
  Serial.printf("[nfc] PN532 firmware %u.%u\n", (unsigned)((v >> 16) & 0xFF), (unsigned)((v >> 8) & 0xFF));  // found
  g_pn->SAMConfig();                                      // normal mode, IRQ enabled
  startSearch();                                          // first search
  return g_ok = true;                                     // ready
}

void update() {                                           // poll
  if (!g_ok) return;                                      // no reader
  uint32_t now = millis();                                // time
  if (g_searching && digitalRead(PIN_NFC_IRQ) == LOW) {   // a tag answered
    uint8_t id[10], n = 0;                                // up to 10-byte ids
    if (g_pn->readDetectedPassiveTargetID(id, &n) && n > 0) { g_seenUid = hex(id, n); g_seenAt = now; remember(g_seenUid); }  // read it
    startSearch();                                        // look again (the same tag answers again while it's there)
  } else if (!g_searching || now - g_searchStart > NFC_POLL_MS) {
    startSearch();                                        // no answer: restart (a new command cancels the old one)
  }
  bool here = g_seenUid.length() && now - g_seenAt < NFC_ABSENT_MS;  // read recently?
  String u = here ? g_seenUid : String("");               // debounced tag
  if (u != g_uid) { g_uid = u; g_changed = true; }        // placed / removed / swapped
}

bool present() { return g_uid.length() > 0; }             // tag on the reader
String uid() { return g_uid; }                            // current tag
bool changed() { bool c = g_changed; g_changed = false; return c; }  // once per change
std::vector<String> recent() { return g_recent; }         // for the website

}  // namespace nfc
