#include "Persistence.h"

#include <stddef.h>

Persistence persistence;

void Persistence::begin() {
  EEPROM.begin(EEPROM_SIZE);
  EEPROM.get(0, cfg_);

  valid_ = (cfg_.magic == CONFIG_MAGIC) &&
           (cfg_.version == CONFIG_VERSION) &&
           (cfg_.checksum == checksumOf(cfg_));

  if (!valid_) {
    defaults_();
    commit();
  } else {
    if (cfg_.loadThresholdW == 0) cfg_.loadThresholdW = LOAD_THRESHOLD_W_DEFAULT;
    if (cfg_.loadHysteresisPct == 0) cfg_.loadHysteresisPct = LOAD_HYSTERESIS_PCT_DEFAULT;
    // Token regeneration is handled by setup() — do NOT wipe the config here.
  }
}

bool Persistence::isProvisioned() {
  return valid_ && strlen(cfg_.ssid) > 0;
}

void Persistence::defaults_() {
  memset(&cfg_, 0, sizeof(cfg_));
  cfg_.magic = CONFIG_MAGIC;
  cfg_.version = CONFIG_VERSION;
  cfg_.loadThresholdW = LOAD_THRESHOLD_W_DEFAULT;
  cfg_.loadHysteresisPct = LOAD_HYSTERESIS_PCT_DEFAULT;
  cfg_.checksum = checksumOf(cfg_);
}

void Persistence::setWifi(const char* ssid, const char* password, const char* name) {
  memset(cfg_.ssid, 0, sizeof(cfg_.ssid));
  memset(cfg_.password, 0, sizeof(cfg_.password));
  strncpy(cfg_.ssid, ssid, sizeof(cfg_.ssid) - 1);
  strncpy(cfg_.password, password, sizeof(cfg_.password) - 1);
  if (name != nullptr && name[0] != '\0') {
    memset(cfg_.deviceName, 0, sizeof(cfg_.deviceName));
    strncpy(cfg_.deviceName, name, sizeof(cfg_.deviceName) - 1);
  }
  valid_ = true;
  commit();
}

void Persistence::setToken(const char* token) {
  memset(cfg_.token, 0, sizeof(cfg_.token));
  strncpy(cfg_.token, token, sizeof(cfg_.token) - 1);
  commit();
}

void Persistence::setName(const char* name) {
  memset(cfg_.deviceName, 0, sizeof(cfg_.deviceName));
  strncpy(cfg_.deviceName, name, sizeof(cfg_.deviceName) - 1);
  commit();
}

void Persistence::setLoadThreshold(uint16_t watts, uint8_t hysteresisPct) {
  cfg_.loadThresholdW = watts;
  if (hysteresisPct >= 10 && hysteresisPct <= 100) cfg_.loadHysteresisPct = hysteresisPct;
  commit();
}

void Persistence::clear() {
  defaults_();
  commit();
}

void Persistence::commit() {
  cfg_.checksum = checksumOf(cfg_);
  EEPROM.put(0, cfg_);
  EEPROM.commit();
}

uint8_t Persistence::checksumOf(const PlugConfig& c) const {
  const uint8_t* p = reinterpret_cast<const uint8_t*>(&c);
  uint8_t sum = 0;
  // XOR every byte up to (but not including) the checksum field itself and
  // any struct padding - otherwise the second commit ever makes the config
  // permanently invalid on the next boot, wiping the pairing token each boot.
  for (size_t i = 0; i < offsetof(PlugConfig, checksum); i++) sum ^= p[i];
  return sum;
}

void Persistence::writeInfo(JsonWriter& out) {
  out.key("wifiConfigured"); out.valueBool(isProvisioned());
  out.key("name"); out.valueString(cfg_.deviceName[0] ? cfg_.deviceName : "");
  out.key("loadThresholdW"); out.valueInt(cfg_.loadThresholdW);
  out.key("loadHysteresisPct"); out.valueInt(cfg_.loadHysteresisPct);
}
