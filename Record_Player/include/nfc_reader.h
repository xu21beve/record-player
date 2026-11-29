// nfc_reader.h - PN532 over I2C: which NFC tag (record) is on the platter. Non-blocking.
// NOT CONNECTED YET: nothing calls this. See CLAUDE.md "PN532 NFC integration" for the hookup steps.
#pragma once                                              // include once
#include <Arduino.h>                                      // String
#include <vector>                                         // recent tags

namespace nfc {                                           // module namespace
bool begin();                                             // start I2C + the PN532; false if the reader doesn't answer (prints the reason)
void update();                                            // call every loop(): polls without blocking
bool present();                                           // a tag is on the reader (debounced: NFC_ABSENT_MS after it was last read)
String uid();                                             // current tag id as lowercase hex ("" = none), e.g. "04a2b3c4d5e680"
bool changed();                                           // true once after each tag placed / removed / swapped
std::vector<String> recent();                             // tags seen since boot, newest first (max 8), for the website's tag picker
}  // namespace nfc
