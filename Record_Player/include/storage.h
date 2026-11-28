// storage.h - song storage: the only module that touches the filesystem (LittleFS now; SD can be added behind this API)
#pragma once                                              // include once
#include <Arduino.h>                                      // String
#include <FS.h>                                           // fs::FS, File
#include <vector>                                         // song list

struct Song {                                             // one stored song
  String id;                                              // cloud id (file is /songs/<id>.mp3)
  String title;                                           // display title
  uint32_t size = 0;                                      // bytes
  String etag;                                            // cloud version (re-download when it changes)
  int slot = 0;                                           // record slot 1..n (0 = none)
};

namespace storage {                                       // module namespace
bool begin();                                             // mount (formats an empty partition on first use)
fs::FS& fs();                                             // filesystem for the audio player
std::vector<Song> songs();                                // songs on disk (index metadata merged with the files present)
bool saveIndex(const std::vector<Song>& list);            // write /songs/index.json
String pathFor(const String& id);                         // "/songs/<id>.mp3"
String pathForSlot(int slot);                             // song assigned to a record slot ("" = none)
String firstSong();                                       // any song (bring-up `p`)
size_t freeBytes();                                       // free space
size_t totalBytes();                                      // partition size
bool remove(const String& id);                            // delete a song file
File openTemp(const String& id);                          // open /songs/<id>.tmp for writing (download target)
bool commitTemp(const String& id, uint32_t expectedSize); // size check, then rename .tmp -> .mp3 (deletes the .tmp on mismatch)
}  // namespace storage
