// storage.cpp - LittleFS song store (see storage.h)
#include "storage.h"                                      // API
#include <LittleFS.h>                                     // flash filesystem
#include <ArduinoJson.h>                                  // index file

namespace {                                               // private
const char* DIR = "/songs";                               // song folder
const char* INDEX = "/songs/index.json";                  // metadata (title, etag, slot per id)

String baseName(const char* name) {                       // "/songs/x.mp3" or "x.mp3" -> "x.mp3"
  String s(name);                                         // copy
  int i = s.lastIndexOf('/');                             // last separator
  return i >= 0 ? s.substring(i + 1) : s;                 // base name
}

std::vector<Song> readIndex() {                           // metadata from index.json
  std::vector<Song> out;                                  // result
  File f = LittleFS.open(INDEX, "r");                     // open
  if (!f) return out;                                     // no index yet
  JsonDocument doc;                                       // parsed JSON
  if (deserializeJson(doc, f)) return out;                // corrupt: start over
  for (JsonObject o : doc["songs"].as<JsonArray>()) {     // each entry
    Song s;                                               // one song
    s.id = o["id"] | ""; s.title = o["title"] | "";       // id, title
    s.size = o["size"] | 0; s.etag = o["etag"] | "";      // size, version
    s.slot = o["slot"] | 0;                               // record slot
    if (s.id.length()) out.push_back(s);                  // keep valid entries
  }
  return out;                                             // list
}
}  // namespace

namespace storage {                                       // public API

bool begin() {                                            // mount
  if (!LittleFS.begin(true)) return false;                // true = format if it can't mount (first boot)
  if (!LittleFS.exists(DIR)) LittleFS.mkdir(DIR);         // song folder
  return true;                                            // ready
}

fs::FS& fs() { return LittleFS; }                         // for the audio player

std::vector<Song> songs() {                               // index merged with the files actually present
  std::vector<Song> idx = readIndex(), out;               // metadata, result
  File dir = LittleFS.open(DIR);                          // folder
  for (File f = dir.openNextFile(); f; f = dir.openNextFile()) {  // each file
    String name = baseName(f.name());                     // file name
    if (!name.endsWith(".mp3")) continue;                 // songs only (skips index.json, .tmp)
    String id = name.substring(0, name.length() - 4);     // id = name without .mp3
    Song s; s.id = id; s.title = id; s.size = f.size();   // defaults (e.g. a file put there by uploadfs)
    for (const Song& m : idx) if (m.id == id) { s.title = m.title; s.etag = m.etag; s.slot = m.slot; break; }  // cloud metadata
    out.push_back(s);                                     // keep
  }
  return out;                                             // list
}

bool saveIndex(const std::vector<Song>& list) {           // write metadata
  JsonDocument doc;                                       // JSON
  JsonArray a = doc["songs"].to<JsonArray>();             // array
  for (const Song& s : list) {                            // each song
    JsonObject o = a.add<JsonObject>();                   // entry
    o["id"] = s.id; o["title"] = s.title; o["size"] = s.size; o["etag"] = s.etag; o["slot"] = s.slot;  // fields
  }
  File f = LittleFS.open(INDEX, "w");                     // overwrite
  if (!f) return false;                                   // write failed
  bool ok = serializeJson(doc, f) > 0;                    // write
  f.close();                                              // flush
  return ok;                                              // result
}

String pathFor(const String& id) { return String(DIR) + "/" + id + ".mp3"; }  // song path

String pathForSlot(int slot) {                            // song for a record
  if (slot <= 0) return "";                               // no slot
  for (const Song& s : songs()) if (s.slot == slot) return pathFor(s.id);  // assigned
  return "";                                              // nothing assigned
}

String firstSong() {                                      // any song
  std::vector<Song> l = songs();                          // list
  return l.empty() ? String("") : pathFor(l.front().id);  // first or none
}

size_t freeBytes() { return LittleFS.totalBytes() - LittleFS.usedBytes(); }  // free space
size_t totalBytes() { return LittleFS.totalBytes(); }     // partition size
bool remove(const String& id) { return LittleFS.remove(pathFor(id)); }  // delete a song

File openTemp(const String& id) {                         // download target
  String p = String(DIR) + "/" + id + ".tmp";             // temp path
  LittleFS.remove(p);                                     // clear a failed earlier attempt
  return LittleFS.open(p, "w");                           // open for writing
}

bool commitTemp(const String& id, uint32_t expectedSize) {  // finish a download
  String tmp = String(DIR) + "/" + id + ".tmp";           // temp path
  File f = LittleFS.open(tmp, "r");                       // check size
  size_t got = f ? f.size() : 0; if (f) f.close();        // bytes written
  if (got != expectedSize) { LittleFS.remove(tmp); return false; }  // incomplete: discard
  LittleFS.remove(pathFor(id));                           // replace an older version
  return LittleFS.rename(tmp, pathFor(id));               // publish
}

}  // namespace storage
