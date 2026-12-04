#pragma once

#include <Arduino.h>
#include <EEPROM.h>
#include "JsonWriter.h"
#include "config.h"

// ---------------------------------------------------------------------------
// Persistent device configuration (stored in EEPROM/flash).
// Contains the WiFi credentials, user-assigned name, pairing token and the
// load-detection threshold. The relay ALWAYS boots OFF (safe state) and its
// state is intentionally NOT persisted.
// ---------------------------------------------------------------------------

struct PlugConfig {
  uint32_t magic;                    // CONFIG_MAGIC
  uint8_t  version;                  // CONFIG_VERSION
  char     ssid[33];                 // home WiFi SSID
  char     password[65];             // home WiFi password
  char     deviceName[33];           // user-assigned name ("" = default)
  char     token[TOKEN_LENGTH + 1];  // pairing token (hex)
  uint16_t loadThresholdW;           // watts above which a load is considered connected
  uint8_t  loadHysteresisPct;        // % of threshold at which the load is considered gone
  uint8_t  checksum;                 // XOR of all preceding bytes
};

class Persistence {
 public:
  void begin();
  bool hasConfig() { return valid_; }
  PlugConfig get() { return cfg_; }
  bool isProvisioned();   // true when a valid home-WiFi config exists
  void setWifi(const char* ssid, const char* password, const char* name);
  void setToken(const char* token);
  void setName(const char* name);
  void setLoadThreshold(uint16_t watts, uint8_t hysteresisPct);
  void clear();           // wipe config (used by /reset)
  void writeInfo(JsonWriter& out);  // identity + config summary (no token)

 private:
  PlugConfig cfg_;
  bool valid_ = false;
  void commit();
  uint8_t checksumOf(const PlugConfig& c) const;
  void defaults_();
};

extern Persistence persistence;

