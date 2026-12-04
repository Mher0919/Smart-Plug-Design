#include "EnergyMonitor.h"
#include "config.h"

#include <PZEM004Tv30.h>

EnergyMonitor energyMonitor;

PZEM004Tv30 pzem(Serial);

void EnergyMonitor::begin() {
  Serial.begin(PZEM_BAUD);   // hardware Serial for the PZEM-004T
  latest_ = Sample();
  sensorAvailable_ = false;
  sensorChanged_ = false;
  missingCount_ = PZEM_MISSING_SAMPLES;
  lastSampleMs_ = 0;
  // Reset the cumulative energy counter at every boot so the reported value
  // always describes "energy since this boot". The app keeps its own
  // persistent history, so this is the cleanest source of truth.
  pzem.resetEnergy();
}

void EnergyMonitor::tick() {
  unsigned long now = millis();
  if (now - lastSampleMs_ < PZEM_SAMPLE_MS) return;
  lastSampleMs_ = now;

  Sample s;
  s.voltage = pzem.voltage();
  s.current = pzem.current();
  s.power = pzem.power();
  s.energy = pzem.energy();
  s.frequency = pzem.frequency();
  s.pf = pzem.pf();

  bool valid = !isnan(s.voltage) && !isnan(s.current) && !isnan(s.power);
  s.valid = valid;

  if (valid) {
    missingCount_ = 0;
  } else {
    missingCount_++;
  }

  bool available = missingCount_ < PZEM_MISSING_SAMPLES;
  if (available != sensorAvailable_) {
    sensorAvailable_ = available;
    sensorChanged_ = true;
  }
  if (valid) {
    latest_ = s;
  } else {
    latest_.valid = false;  // do not serve stale values as fresh
  }
}

void EnergyMonitor::write(JsonWriter& out) const {
  if (latest_.valid && sensorAvailable_) {
    out.key("voltage"); out.valueFloat(latest_.voltage, 1);
    out.key("current"); out.valueFloat(latest_.current, 3);
    out.key("power"); out.valueFloat(latest_.power, 1);
    out.key("energy"); out.valueFloat(latest_.energy, 4);   // kWh
    out.key("frequency"); out.valueFloat(latest_.frequency, 1);
    out.key("powerFactor"); out.valueFloat(latest_.pf, 2);
  } else {
    out.key("voltage"); out.raw("null");
    out.key("current"); out.raw("null");
    out.key("power"); out.raw("null");
    out.key("energy"); out.raw("null");
    out.key("frequency"); out.raw("null");
    out.key("powerFactor"); out.raw("null");
  }
  out.key("sensorAvailable"); out.valueBool(sensorAvailable_);
  out.key("measuredAtMs"); out.valueUInt(lastSampleMs_);
}
