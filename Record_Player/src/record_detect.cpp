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
  if (s != candState_ || slot != candSlot_) { candState_ = s; candSlot_ = slot; candSince_ = now; return; }  // new candidate: start timing
  if (now - candSince_ < DEBOUNCE_MS) return;             // not stable yet
  if (s != state_ || slot != slot_) { state_ = s; slot_ = slot; changed_ = true; }  // stable and different: report
}

const char* RecordDetect::name(PlatterState s) {          // state text
  switch (s) {                                            // each state
    case PlatterState::Empty: return "empty";             // nothing
    case PlatterState::Record: return "record";           // record present
    case PlatterState::Lifted: return "lifted";           // hand / lifting
    default: return "unknown";                            // not yet known
  }
}
