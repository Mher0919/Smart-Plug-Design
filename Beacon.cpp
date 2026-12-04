#include "Beacon.h"
#include "config.h"
#include "NetworkManager.h"
#include "DeviceIdentity.h"
#include "Persistence.h"
#include "RelayController.h"
#include "LoadDetector.h"
#include "EnergyMonitor.h"

#include <WiFiUdp.h>

Beacon beacon;

WiFiUDP udp;

void Beacon::begin() {
  udp.begin(UDP_BEACON_PORT);
  lastMs_ = 0;
  lastStaConnected_ = false;
}

void Beacon::tick(bool staConnected) {
  unsigned long now = millis();
  if (!staConnected) {
    lastStaConnected_ = false;
    return;
  }
  if (!lastStaConnected_) {
    // Just connected - send an immediate beacon so the app recovers fast.
    lastStaConnected_ = true;
    lastMs_ = 0;
  }
  if (now - lastMs_ < BEACON_MS) return;
  lastMs_ = now;

  JsonWriter j;
  j.beginObject();
  writePayload(j);
  j.endObject();

  udp.beginPacket(IPAddress(255, 255, 255, 255), UDP_BEACON_PORT);
  udp.write(reinterpret_cast<const uint8_t*>(j.str().c_str()), j.str().length());
  udp.endPacket();
}

void Beacon::writePayload(JsonWriter& out) {
  deviceIdentity.write(out);
  out.key("name");
  {
    // Copy locally: persistence.get() returns a temporary, so a pointer into
    // it would dangle and produce garbage (e.g. corrupted device names).
    PlugConfig cfg = persistence.get();
    const char* n = cfg.deviceName;
    out.valueString(n[0] != '\0' ? n : "Smart Plug");
  }
  out.key("ip"); out.valueString(network.ipString());
  out.key("port"); out.valueInt(HTTP_PORT);
  out.key("rssi"); out.valueInt(network.rssi());
  relayController.write(out);
  out.key("loadDetected"); out.valueBool(loadDetector.loadDetected());
  out.key("sensorAvailable"); out.valueBool(energyMonitor.sensorAvailable());
  out.key("uptimeMs"); out.valueUInt(millis());
  // Include the pairing token so the app can register with the correct token
  // after discovering the plug via beacon on the home network.
  out.key("pairingToken"); out.valueString(persistence.get().token);
}
