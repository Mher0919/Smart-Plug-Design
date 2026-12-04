#pragma once

#include <Arduino.h>
#include "JsonWriter.h"

// ---------------------------------------------------------------------------
// Energy monitor (PZEM-004T v3.0 on hardware Serial).
// Samples on a fixed 2 s schedule so the main loop is never blocked more than
// one sample's worth of serial I/O. Tracks sensor availability: after
// MISSING_SAMPLES consecutive failed reads the sensor is reported as
// unavailable (measurement values are then reported as null, never faked).
// ---------------------------------------------------------------------------

#define PZEM_MISSING_SAMPLES 5

class EnergyMonitor {
 public:
  struct Sample {
    bool  valid = false;
    float voltage = 0;
    float current = 0;
    float power = 0;
    float energy = 0;      // kWh cumulative since last reset
    float frequency = 0;
    float pf = 0;
  };

  void begin();            // starts Serial at 9600 and resets the PZEM energy counter
  void tick();             // non-blocking; reads one full sample every PZEM_SAMPLE_MS
  const Sample& latest() const { return latest_; }
  bool sensorAvailable() const { return sensorAvailable_; }
  bool sensorChanged() { bool c = sensorChanged_; sensorChanged_ = false; return c; }
  unsigned long lastSampleMs() const { return lastSampleMs_; }
  void write(JsonWriter& out) const;

 private:
  Sample latest_;
  bool sensorAvailable_ = false;
  bool sensorChanged_ = false;
  unsigned long lastSampleMs_ = 0;
  int missingCount_ = 0;
};

extern EnergyMonitor energyMonitor;
