#include "LoadDetector.h"
#include "config.h"

LoadDetector loadDetector;

void LoadDetector::begin(Persistence& persistence) {
  persistence_ = &persistence;
  loadDetected_ = false;
  onCount_ = 0;
  offCount_ = 0;
  loadChanged_ = false;
  lastChangeMs_ = millis();
}

void LoadDetector::tick(float power) {
  const PlugConfig& cfg = persistence_->get();
  uint16_t threshold = cfg.loadThresholdW > 0 ? cfg.loadThresholdW : LOAD_THRESHOLD_W_DEFAULT;
  uint8_t pct = cfg.loadHysteresisPct > 0 ? cfg.loadHysteresisPct : LOAD_HYSTERESIS_PCT_DEFAULT;
  float offThreshold = threshold * (pct / 100.0f);

  // NaN / invalid readings are treated as "no power" - never as a load.
  if (isnan(power)) power = 0.0f;

  if (loadDetected_) {
    if (power < offThreshold) {
      if (++offCount_ >= LOAD_OFF_SAMPLES) {
        loadDetected_ = false;
        offCount_ = 0;
        onCount_ = 0;
        loadChanged_ = true;
        lastChangeMs_ = millis();
      }
    } else {
      offCount_ = 0;
    }
  } else {
    if (power > threshold) {
      if (++onCount_ >= LOAD_ON_SAMPLES) {
        loadDetected_ = true;
        onCount_ = 0;
        offCount_ = 0;
        loadChanged_ = true;
        lastChangeMs_ = millis();
      }
    } else {
      onCount_ = 0;
    }
  }
}

void LoadDetector::write(JsonWriter& out) const {
  const PlugConfig& cfg = persistence_->get();
  out.key("loadDetected"); out.valueBool(loadDetected_);
  out.key("loadThresholdW"); out.valueInt(cfg.loadThresholdW);
}
