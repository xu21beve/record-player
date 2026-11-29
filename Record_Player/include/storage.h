// storage.h - song storage: the only module that touches the filesystem (LittleFS now; SD can be added behind this API)
#pragma once                                              // include once
#include <Arduino.h>                                      // String
#include <FS.h>                                           // fs::FS, File
#include <vector>                                         // song list
#include <ArduinoJson.h>                                  // lights JSON (index + manifest share one format)

struct Song {                                             // one stored song
  String id;                                              // cloud id (file is /songs/<id>.mp3)
  String title;                                           // display title
  uint32_t size = 0;                                      // bytes
  String etag;                                            // cloud version (re-download when it changes)
  int slot = 0;                                           // record slot 1..n (0 = none)
  String tag;                                             // NFC tag id (lowercase hex, "" = none); used when control() is "tags"
  String lights = "colors";                               // LED look while it plays: "colors", "rainbow" or "palette"
  std::vector<uint32_t> colors;                           // palette colours 0xRRGGBB (1-4; "palette" only)
};

namespace storage {                                       // module namespace
bool begin();                                             // mount (formats an empty partition on first use)
fs::FS& fs();                                             // filesystem for the audio player
std::vector<Song> songs();                                // songs on disk (index metadata merged with the files present)
bool saveIndex(const std::vector<Song>& list, const String& control = "slots");  // write /songs/index.json (+ the website's control mode)
String control();                                         // "slots" (records by distance band) or "tags" (records by NFC tag), from the last sync
String pathFor(const String& id);                         // "/songs/<id>.mp3"
bool findSlot(int slot, Song& out);                       // song assigned to a record slot; slot 0 = the first song (bring-up `p`)
bool findTag(const String& tag, Song& out);               // song assigned to an NFC tag (NFC integration; not connected yet)
size_t freeBytes();                                       // free space
size_t totalBytes();                                      // partition size
bool remove(const String& id);                            // delete a song file
File openTemp(const String& id);                          // open /songs/<id>.tmp for writing (download target)
bool commitTemp(const String& id, uint32_t expectedSize); // size check, then rename .tmp -> .mp3 (deletes the .tmp on mismatch)
void readLights(JsonVariantConst v, Song& s);             // {"mode":..., "colors":["#rrggbb",...]} -> s.lights / s.colors
void writeLights(JsonObject o, const Song& s);            // the reverse (adds "lights" to o)
}  // namespace storage
