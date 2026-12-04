#pragma once

#include <Arduino.h>
#include <IPAddress.h>
#include "Persistence.h"

// ---------------------------------------------------------------------------
// Network manager.
//   - Provisioned  -> STA mode, connects to the home WiFi, auto-reconnect,
//                     mDNS advertisement (smartplug-xxxx.local).
//   - Unprovisioned -> SoftAP mode ("SmartPlug-XXXX", password "smartplug",
//                     IP 192.168.4.1) for phone-based provisioning.
// Non-blocking: never calls delay().
// ---------------------------------------------------------------------------

class NetworkManager {
 public:
  enum class Mode { AP, STA };

  void begin(Persistence& persistence);
  void tick();                     // call frequently from loop()

  Mode mode() const { return mode_; }
  bool staConnected() const;
  bool modeChanged();              // true once after mode transitions
  void consumeModeChanged() { modeChanged_ = false; }

  IPAddress ip() const;
  String ipString() const;
  int rssi() const;
  unsigned long staRetries() const { return staRetries_; }

  String apSsid() const { return apSsid_; }
  String apPassword() const { return apPassword_; }

  // Reboot into AP mode (clears credentials first).
  void resetToAp();

  // Scan nearby networks; returns "<ssid>|<open:0/1>|<rssi>" lines (STA+AP).
  void scanNetworks(JsonWriter& out);

 private:
  Persistence* persistence_ = nullptr;
  Mode mode_ = Mode::AP;
  bool modeChanged_ = false;
  String apSsid_;
  String apPassword_;
  unsigned long lastStaCheck_ = 0;
  unsigned long staStartedMs_ = 0;
  unsigned long staRetries_ = 0;
  bool lastStaConnected_ = false;

  void enterSta_();
  void enterAp_();
};

extern NetworkManager network;
