#pragma once

#include <Arduino.h>
#include "JsonWriter.h"

// ---------------------------------------------------------------------------
// Relay controller.
//   - Boots in the safe OFF state.
//   - Commands are rate-limited (no rapid toggling).
//   - The physical GPIO is switched immediately, and the state is considered
//     "confirmed" after RELAY_CONFIRM_MS (the app shows the confirmed state).
//   - Errors (rate limit, invalid state) are reported to the caller.
// ---------------------------------------------------------------------------

class RelayController {
 public:
  void begin();
  // Returns true when the command was applied. On failure, err is set.
  bool setRemote(bool on, String& err);
  bool relayOn() const { return relayOn_; }           // applied state
  bool confirmed() const;                             // >= RELAY_CONFIRM_MS elapsed
  unsigned long lastCommandMs() const { return lastCommandMs_; }
  void write(JsonWriter& out) const;

 private:
  bool relayOn_ = false;
  unsigned long lastCommandMs_ = 0;
  unsigned long appliedAtMs_ = 0;
  void apply_(bool on);
};

extern RelayController relayController;
