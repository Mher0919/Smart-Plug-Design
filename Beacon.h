#pragma once

#include <Arduino.h>
#include "JsonWriter.h"

// ---------------------------------------------------------------------------
// UDP discovery beacon. While connected to the home WiFi (STA mode) the plug
// broadcasts a small JSON packet to 255.255.255.255:4210 every BEACON_MS so
// the phone can find it automatically (no IP configuration needed, and the
// phone learns the plug's current IP - also after DHCP changes).
// ---------------------------------------------------------------------------

class Beacon {
 public:
  void begin();
  void tick(bool staConnected);
  void writePayload(JsonWriter& out);   // fields shared with /device

 private:
  unsigned long lastMs_ = 0;
  bool lastStaConnected_ = false;
};

extern Beacon beacon;
