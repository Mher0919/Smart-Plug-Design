#include "DeviceIdentity.h"
#include "config.h"

#include <ESP8266WiFi.h>

extern "C" unsigned long os_random(void);

DeviceIdentity deviceIdentity;

void DeviceIdentity::begin() {
  mac_ = WiFi.macAddress();
  char buf[16];
  snprintf(buf, sizeof(buf), "%08lx", (unsigned long)ESP.getChipId());
  deviceId_ = "SP-";
  deviceId_ += buf;
  model_ = "SmartPlug-ESP8266-v1";
  firmware_ = "1.0.0";

  String shortId = deviceId_.substring(deviceId_.length() - 4);
  shortId.toLowerCase();
  hostname_ = "smartplug-" + shortId;
  apSsid_ = String(SOFTAP_SSID_PREFIX) + shortId;
}

void DeviceIdentity::generateToken(char* out, size_t len) {
  static const char hex[] = "0123456789abcdef";
  size_t i = 0;
  while (i < len - 1) {
    unsigned long r = os_random();
    for (int b = 0; b < 4 && i < len - 1; b++) {
      out[i++] = hex[(r >> (b * 8)) & 0x0F];
    }
  }
  out[i] = '\0';
}

void DeviceIdentity::write(JsonWriter& out) {
  out.key("deviceId"); out.valueString(deviceId_);
  out.key("model"); out.valueString(model_);
  out.key("firmwareVersion"); out.valueString(firmware_);
  out.key("macAddress"); out.valueString(mac_);
}
