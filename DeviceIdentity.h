#pragma once

#include <Arduino.h>
#include "JsonWriter.h"

// ---------------------------------------------------------------------------
// Device identity. The device ID is derived from the physical ESP8266 chip
// (unique per chip) and never changes, even after re-provisioning or the
// phone reconnecting. Model / firmware version are static build info.
// ---------------------------------------------------------------------------

class DeviceIdentity {
 public:
  const String& deviceId() const { return deviceId_; }
  const String& macAddress() const { return mac_; }
  const String& model() const { return model_; }
  const String& firmwareVersion() const { return firmware_; }
  const String& hostname() const { return hostname_; }   // mDNS .local name
  const String& apSsid() const { return apSsid_; }
  void generateToken(char* out, size_t len);             // random hex token
  void begin();
  void write(JsonWriter& out);

 private:
  String deviceId_;
  String mac_;
  String model_;
  String firmware_;
  String hostname_;
  String apSsid_;
};

extern DeviceIdentity deviceIdentity;
