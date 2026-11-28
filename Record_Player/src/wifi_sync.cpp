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
  int n = http.writeToStream(&f);                         // stream body to flash (handles chunked encoding)
  f.close(); http.end();                                  // finish
  bool ok = n > 0 && storage::commitTemp(s.id, s.size);   // size check + rename
  Serial.printf("[sync] %s %s\n", s.id.c_str(), ok ? "ok" : "FAILED (incomplete)");  // result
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
  WiFi.begin(WIFI_SSID, WIFI_PASS);                       // start (non-blocking)
}

bool connected() { return WiFi.status() == WL_CONNECTED; }  // link up
void request() { g_requested = true; }                    // manual sync
bool due() { return connected() && (g_requested || millis() - g_lastSync > SYNC_PERIOD_MS); }  // time to sync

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
    if (have || download(c, s)) index.push_back(s);       // keep (title / slot come from the site)
  }
  storage::saveIndex(index);                              // metadata
  postStatus(c);                                          // report
  Serial.printf("[sync] done: %u songs, %u B free\n", (unsigned)index.size(), (unsigned)storage::freeBytes());  // summary
  return true;                                            // ok
}

}  // namespace wifisync
