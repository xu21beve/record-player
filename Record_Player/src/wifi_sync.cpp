// wifi_sync.cpp - song sync with the Cloudflare site (see wifi_sync.h and web/README.md for the API)
#include "wifi_sync.h"                                    // API
#include "storage.h"                                      // song files
#include <WiFi.h>                                         // Wi-Fi
#include <WiFiClientSecure.h>                             // HTTPS
#include <HTTPClient.h>                                   // HTTP requests
#include <ArduinoJson.h>                                  // manifest / status JSON

#if __has_include("secrets.h")                            // real credentials present?
#include "secrets.h"                                      // yes (gitignored)
#else                                                     // no: build with placeholders so the drivers can still be tested
#warning "include/secrets.h missing: copy secrets.example.h to secrets.h; Wi-Fi sync will not work"
#include "secrets.example.h"                              // placeholders
#endif

namespace {                                               // private
constexpr const char* FW_VERSION = "0.1.0";               // reported to the site
constexpr uint32_t SYNC_PERIOD_MS = 5UL * 60UL * 1000UL;  // regular sync interval
constexpr size_t FREE_MARGIN = 64 * 1024;                 // keep this much flash free after a download
bool g_requested = true;                                  // sync once after boot
uint32_t g_lastSync = 0;                                  // last sync attempt (ms)
constexpr uint32_t RETRY_MS = 30000;                      // retry Wi-Fi this often while disconnected
uint32_t g_lastTry = 0;                                   // last WiFi.begin (ms)
volatile uint8_t g_reason = 0;                            // last disconnect reason (0 = none yet)

const char* reasonText(uint8_t r) {                       // ESP-IDF disconnect reason -> likely cause
  switch (r) {                                            // common ones
    case 201: return "network not found: check WIFI_SSID; on an iPhone hotspot keep the Personal Hotspot screen open and turn on Maximize Compatibility (2.4 GHz)";
    case 2: case 15: case 202: case 204: return "wrong password (WIFI_PASS) or unsupported security";
    case 203: return "network refused the connection";
    case 200: case 8: return "lost the network (out of range?)";
    default: return "";                                   // other
  }
}

void onWifi(WiFiEvent_t e, WiFiEventInfo_t info) {        // Wi-Fi events (runs in the Wi-Fi task)
  if (e == ARDUINO_EVENT_WIFI_STA_GOT_IP) {               // connected
    g_reason = 0;                                         // clear
    Serial.printf("[wifi] connected to \"%s\", IP %s, signal %d dBm\n", WIFI_SSID, WiFi.localIP().toString().c_str(), WiFi.RSSI());  // log
  } else if (e == ARDUINO_EVENT_WIFI_STA_DISCONNECTED) {  // failed or dropped
    uint8_t r = info.wifi_sta_disconnected.reason;        // why
    if (r != g_reason) Serial.printf("[wifi] not connected to \"%s\": reason %u %s\n", WIFI_SSID, r, reasonText(r));  // log once per reason
    g_reason = r;                                         // remember
  }
}

String url(const String& path) { return String("https://") + SITE_HOST + path; }  // full URL

void setupTls(WiFiClientSecure& c) {                      // certificate check
#ifdef SITE_ROOT_CA                                       // root CA configured
  c.setCACert(SITE_ROOT_CA);                              // verify the site
#else                                                     // not configured
  c.setInsecure();                                        // bring-up only: no server check (see secrets.example.h)
#endif
  c.setTimeout(15);                                       // seconds
}

bool beginReq(HTTPClient& http, WiFiClientSecure& c, const String& path) {  // authorised request
  if (!http.begin(c, url(path))) return false;            // bad URL
  http.addHeader("Authorization", String("Bearer ") + DEVICE_TOKEN);  // device token
  http.setTimeout(15000);                                 // ms
  return true;                                            // ready
}

bool download(WiFiClientSecure& c, const Song& s) {       // fetch one song into flash
  if (s.size + FREE_MARGIN > storage::freeBytes()) {      // would not fit
    Serial.printf("[sync] %s (%u B) does not fit: %u B free\n", s.title.c_str(), s.size, (unsigned)storage::freeBytes());  // report
    return false;                                         // skip
  }
  HTTPClient http;                                        // request
  if (!beginReq(http, c, "/api/songs/" + s.id)) return false;  // set up
  int code = http.GET();                                  // fetch
  if (code != 200) { Serial.printf("[sync] %s: HTTP %d\n", s.id.c_str(), code); http.end(); return false; }  // failed
  File f = storage::openTemp(s.id);                       // temp file
  if (!f) { http.end(); return false; }                   // can't write
  Serial.printf("[sync] downloading %s (%u B)...\n", s.title.c_str(), s.size);  // progress
  int len = http.getSize();                               // Content-Length (-1 = chunked)
  if (len < 0) {                                          // chunked: let the library decode it
    int n = http.writeToStream(&f);                       // stream body to flash
    f.close(); http.end();                                // finish
    bool ok = n > 0 && storage::commitTemp(s.id, s.size); // size check + rename
    Serial.printf("[sync] %s %s\n", s.id.c_str(), ok ? "ok" : "FAILED (incomplete)");  // result
    return ok;                                            // result
  }
  constexpr size_t BUF = 16 * 1024;                       // bigger writes = fewer slow flash operations
  static uint8_t* buf = (uint8_t*)ps_malloc(BUF);         // PSRAM, kept between downloads
  WiFiClient* st = http.getStreamPtr();                   // body
  uint32_t got = 0, t0 = millis(), lastData = t0;         // progress
  uint8_t nextPct = 10;                                   // next progress print
  const char* err = nullptr;                              // failure reason
  while (buf && got < (uint32_t)len) {                    // until all bytes arrive
    size_t avail = st->available();                       // buffered bytes
    if (!avail) {                                         // nothing yet
      if (!st->connected()) { err = "connection closed"; break; }  // server hung up
      if (millis() - lastData > 20000) { err = "stalled for 20 s"; break; }  // dead link
      delay(2); continue;                                 // wait
    }
    int n = st->readBytes(buf, min(avail, BUF));          // read
    if (n <= 0) continue;                                 // nothing read
    if (f.write(buf, n) != (size_t)n) { err = "flash write failed (full?)"; break; }  // store
    got += n; lastData = millis();                        // count
    if (got * 100ULL / len >= nextPct) {                  // every 10 %
      uint32_t ms = millis() - t0;                        // elapsed
      Serial.printf("[sync]   %3u%%  %u KB  %u KB/s\n", nextPct, (unsigned)(got / 1024), ms ? (unsigned)(got / ms) : 0);  // bytes per ms ~ KB/s
      nextPct += 10;                                      // next step
    }
  }
  if (!buf) err = "out of memory";                        // no buffer
  f.close(); http.end();                                  // finish
  bool ok = !err && storage::commitTemp(s.id, s.size);    // size check + rename
  Serial.printf("[sync] %s %s%s (%u s)\n", s.id.c_str(), ok ? "ok" : "FAILED: ", ok ? "" : (err ? err : "incomplete"), (unsigned)((millis() - t0) / 1000));  // result
  return ok;                                              // result
}

void postStatus(WiFiClientSecure& c) {                    // tell the site what the device has
  JsonDocument doc;                                       // status
  doc["fw"] = FW_VERSION; doc["free"] = storage::freeBytes(); doc["total"] = storage::totalBytes();  // version, space
  doc["ip"] = WiFi.localIP().toString(); doc["rssi"] = WiFi.RSSI();  // network
  JsonArray a = doc["songs"].to<JsonArray>();             // songs on the device
  for (const Song& s : storage::songs()) { JsonObject o = a.add<JsonObject>(); o["id"] = s.id; o["size"] = s.size; }  // id + size
  String body; serializeJson(doc, body);                  // text
  HTTPClient http;                                        // request
  if (!beginReq(http, c, "/api/device/status")) return;   // set up
  http.addHeader("Content-Type", "application/json");     // JSON
  int code = http.POST(body);                             // send
  if (code != 200) Serial.printf("[sync] status POST: HTTP %d\n", code);  // report failures
  http.end();                                             // done
}
}  // namespace

namespace wifisync {                                      // public API

void begin() {                                            // connect
  WiFi.mode(WIFI_STA);                                    // station
  WiFi.setHostname("recordplayer");                       // name on the router
  WiFi.setAutoReconnect(true);                            // reconnect after drop-outs
  WiFi.onEvent(onWifi);                                   // log connects / failures
  Serial.printf("[wifi] connecting to \"%s\"...\n", WIFI_SSID);  // log
  WiFi.begin(WIFI_SSID, WIFI_PASS);                       // start (non-blocking)
  g_lastTry = millis();                                   // retry timer
}

bool connected() { return WiFi.status() == WL_CONNECTED; }  // link up

void request() {                                          // manual sync (`s`)
  g_requested = true;                                     // runs at the next idle moment
  if (connected()) Serial.printf("[sync] requested: on \"%s\" (%d dBm), runs when nothing is playing\n", WIFI_SSID, WiFi.RSSI());  // ok
  else Serial.printf("[sync] requested, but not on Wi-Fi yet (\"%s\"%s%s): it runs once connected\n", WIFI_SSID,
                     g_reason ? ", last error: " : ", still trying", g_reason ? reasonText(g_reason) : "");  // why it's waiting
}

bool due() {                                              // polled from loop()
  if (!connected()) {                                     // offline
    if (millis() - g_lastTry > RETRY_MS) { g_lastTry = millis(); WiFi.disconnect(); WiFi.begin(WIFI_SSID, WIFI_PASS); }  // retry (the core gives up after some errors)
    return false;                                         // can't sync
  }
  return g_requested || millis() - g_lastSync > SYNC_PERIOD_MS;  // requested or periodic
}

bool sync() {                                             // one full sync (blocking)
  g_requested = false; g_lastSync = millis();             // count this attempt
  if (!connected()) { Serial.println("[sync] no Wi-Fi"); return false; }  // offline
  WiFiClientSecure c; setupTls(c);                        // HTTPS client
  HTTPClient http;                                        // manifest request
  if (!beginReq(http, c, "/api/manifest")) return false;  // set up
  int code = http.GET();                                  // fetch the song list
  if (code != 200) { Serial.printf("[sync] manifest: HTTP %d\n", code); http.end(); return false; }  // failed (401 = token mismatch)
  JsonDocument doc;                                       // parsed manifest
  DeserializationError err = deserializeJson(doc, http.getString());  // parse
  http.end();                                             // done
  if (err) { Serial.printf("[sync] bad manifest: %s\n", err.c_str()); return false; }  // corrupt
  std::vector<Song> cloud;                                // songs the site wants on the device
  for (JsonObject o : doc["songs"].as<JsonArray>()) {     // each
    Song s; s.id = o["id"] | ""; s.title = o["title"] | ""; s.size = o["size"] | 0;  // id, title, size
    s.etag = o["etag"] | ""; s.slot = o["slot"] | 0;      // version, record slot
    storage::readLights(o["lights"], s);                  // LED look (updates without re-downloading)
    s.tag = o["tag"] | "";                                // NFC tag (used in "tags" control mode)
    if (s.id.length()) cloud.push_back(s);                // keep valid
  }
  std::vector<Song> local = storage::songs();             // what is on flash
  for (const Song& l : local) {                           // delete songs removed on the site (frees space first)
    bool keep = false;                                    // still wanted?
    for (const Song& s : cloud) if (s.id == l.id) keep = true;  // listed
    if (!keep) { storage::remove(l.id); Serial.printf("[sync] removed %s\n", l.id.c_str()); }  // delete
  }
  std::vector<Song> index;                                // songs present after this sync
  for (const Song& s : cloud) {                           // each wanted song
    bool have = false;                                    // already on flash and unchanged?
    for (const Song& l : local) if (l.id == s.id && l.size == s.size && (l.etag == s.etag || l.etag.isEmpty())) have = true;  // same version
    if (have || download(c, s)) index.push_back(s);       // keep (title / slot / lights come from the site)
  }
  storage::saveIndex(index, doc["control"] | "slots");    // metadata + control mode (records by number or by NFC tag)
  postStatus(c);                                          // report
  Serial.printf("[sync] done: %u songs, %u B free\n", (unsigned)index.size(), (unsigned)storage::freeBytes());  // summary
  return true;                                            // ok
}

}  // namespace wifisync
