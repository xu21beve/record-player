// record_detect.cpp - distance -> platter state (see record_detect.h)
#include "record_detect.h"                                // class

void RecordDetect::update(int mm) {                       // classify one filtered reading
  PlatterState s = PlatterState::Unknown;                 // raw classification
  int slot = 0;                                           // raw slot
  if (mm < 0 || mm >= EMPTY_MIN_MM) s = PlatterState::Empty;  // no echo or far: nothing there
  else if (mm < LIFTED_MAX_MM) s = PlatterState::Lifted;  // something very close: being lifted / hand
  else {                                                  // in the record range
    for (int i = 0; i < RECORD_COUNT; i++)                // find the band
      if (mm >= RECORD_BANDS[i].minMm && mm <= RECORD_BANDS[i].maxMm) { s = PlatterState::Record; slot = i + 1; break; }  // match
    if (s == PlatterState::Unknown) s = PlatterState::Lifted;  // between bands: treat as moving / lifted
  }
  uint32_t now = millis();                                // time
  if (s == candState_ && slot == candSlot_) candSeen_ = now;  // still agrees with the candidate
  else if (now - candSeen_ > GLITCH_MS) { candState_ = s; candSlot_ = slot; candSince_ = candSeen_ = now; return; }  // a real change: new candidate, start timing
  else return;                                            // brief odd reading: ignore, keep timing the candidate
  if (candState_ == state_ && candSlot_ == slot_) return; // nothing new to report
  uint32_t hold = candState_ == PlatterState::Record ? RECORD_ON_MS   // record placed (or swapped)
                : state_ == PlatterState::Record     ? RECORD_OFF_MS  // record removed
                                                     : DEBOUNCE_MS;   // empty <-> lifted
  if (now - candSince_ < hold) return;                    // not stable long enough yet
  state_ = candState_; slot_ = candSlot_; changed_ = true;  // report
}

const char* RecordDetect::name(PlatterState s) {          // state text
  switch (s) {                                            // each state
    case PlatterState::Empty: return "empty";             // nothing
    case PlatterState::Record: return "record";           // record present
    case PlatterState::Lifted: return "lifted";           // hand / lifting
    default: return "unknown";                            // not yet known
  }
}
