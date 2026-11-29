// record_detect.h - turns the ultrasonic distance into "which record is on the platter" / empty / lifted
#pragma once                                              // include once
#include <Arduino.h>                                      // types

// Calibration (PLACEHOLDERS: measure each record with the `u` command and replace).
// The sensor looks at the record; each record's marker puts its surface at a different distance.
struct RecordBand { int minMm; int maxMm; };              // distance window for one record
constexpr RecordBand RECORD_BANDS[] = {                   // record 1, 2, 3... (slot = index + 1)
    {80, 90},                                             // record 1
    {68, 78},                                             // record 2
    {56, 66},                                             // record 3
};
constexpr int RECORD_COUNT = sizeof(RECORD_BANDS) / sizeof(RECORD_BANDS[0]);  // number of records
constexpr int EMPTY_MIN_MM = 100;                         // at or beyond this: nothing on the platter
constexpr int LIFTED_MAX_MM = 45;                         // closer than this: a hand / record being lifted
constexpr uint32_t RECORD_ON_MS = 1000;                   // "rise": a record must read steadily this long before it counts as placed (spin + play)
constexpr uint32_t RECORD_OFF_MS = 1500;                  // "fall": a record must be gone this long before it counts as removed (stop)
constexpr uint32_t DEBOUNCE_MS = 300;                     // other changes (empty <-> lifted) must hold this long
constexpr uint32_t GLITCH_MS = 200;                       // odd readings shorter than this don't restart the timers above

enum class PlatterState { Unknown, Empty, Record, Lifted };  // what the sensor sees

class RecordDetect {                                      // debounced classifier
 public:
  void update(int distanceMm);                            // feed the filtered distance (-1 = no echo)
  PlatterState state() const { return state_; }           // debounced state
  int slot() const { return slot_; }                      // record slot (1..RECORD_COUNT) when state is Record, else 0
  bool changed() { bool c = changed_; changed_ = false; return c; }  // true once after each state change
  static const char* name(PlatterState s);                // text for logs

 private:
  PlatterState state_ = PlatterState::Unknown;            // reported state
  int slot_ = 0;                                          // reported slot
  PlatterState candState_ = PlatterState::Unknown;        // state being debounced
  int candSlot_ = 0;                                      // slot being debounced
  uint32_t candSince_ = 0;                                // when the candidate first appeared
  uint32_t candSeen_ = 0;                                 // last reading that matched the candidate
  bool changed_ = false;                                  // change flag
};
