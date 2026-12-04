#pragma once

#include <Arduino.h>
#include "Persistence.h"

// ---------------------------------------------------------------------------
// Load detector.
//
// Detects whether a real electrical appliance is plugged in based on the
// measured power. Uses:
//   - threshold     : power above LOAD_ON_SAMPLES consecutive samples -> ON
//   - hysteresis    : power below (threshold * pct%) for LOAD_OFF_SAMPLES
//                     consecutive samples -> OFF
// This debounce prevents measurement noise from flipping the state.
// Threshold is configurable at runtime (POST /configure) and persisted.
// ---------------------------------------------------------------------------

class LoadDetector {
 public:
  void begin(Persistence& persistence);
  void tick(float power);        // feed a valid power reading (W)
  bool loadDetected() const { return loadDetected_; }
  bool loadChanged() { bool c = loadChanged_; loadChanged_ = false; return c; }
  void write(JsonWriter& out) const;

 private:
  Persistence* persistence_ = nullptr;
  bool loadDetected_ = false;
  bool loadChanged_ = false;
  int onCount_ = 0;
  int offCount_ = 0;
  unsigned long lastChangeMs_ = 0;
};

extern LoadDetector loadDetector;
