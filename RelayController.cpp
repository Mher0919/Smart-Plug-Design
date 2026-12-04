#include "RelayController.h"
#include "config.h"

RelayController relayController;

void RelayController::begin() {
  // Safe init: pin as output, relay OFF before anything else happens.
  pinMode(RELAY_PIN, OUTPUT);
  digitalWrite(RELAY_PIN, RELAY_OFF_STATE);
  relayOn_ = false;
  lastCommandMs_ = 0;
  appliedAtMs_ = 0;
}

void RelayController::apply_(bool on) {
  digitalWrite(RELAY_PIN, on ? RELAY_ON_STATE : RELAY_OFF_STATE);
  relayOn_ = on;
  appliedAtMs_ = millis();
}

bool RelayController::setRemote(bool on, String& err) {
  unsigned long now = millis();
  if (now - lastCommandMs_ < RELAY_MIN_INTERVAL_MS) {
    err = "rate_limited";
    return false;
  }
  if (on == relayOn_ && now - lastCommandMs_ < RELAY_MIN_INTERVAL_MS * 3) {
    // Idempotent repeated command - allow, but keep the rate limit.
  }
  lastCommandMs_ = now;
  apply_(on);
  return true;
}

bool RelayController::confirmed() const {
  return (millis() - appliedAtMs_) >= RELAY_CONFIRM_MS;
}

void RelayController::write(JsonWriter& out) const {
  out.key("relay"); out.valueBool(relayOn_);
  out.key("relayConfirmed"); out.valueBool(confirmed());
}
