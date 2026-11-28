// wifi_sync.h - Wi-Fi + song sync with the Cloudflare site (download new songs, delete removed ones, report status)
#pragma once                                              // include once
#include <Arduino.h>                                      // types

namespace wifisync {                                      // module namespace
void begin();                                             // start connecting (non-blocking)
bool connected();                                         // Wi-Fi up
bool due();                                               // a sync is due (boot, every 5 min, or requested)
void request();                                           // ask for a sync at the next idle moment (`s` command)
bool sync();                                              // run one sync now (blocking; call only when nothing is playing)
}  // namespace wifisync
