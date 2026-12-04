#include "NetworkManager.h"
#include "DeviceIdentity.h"
#include "config.h"

#include <ESP8266WiFi.h>
#include <ESP8266mDNS.h>

NetworkManager network;

void NetworkManager::begin(Persistence& persistence) {
  persistence_ = &persistence;
  WiFi.persistent(true);    // SDK saves credentials internally (was the working default)
  WiFi.setAutoReconnect(true);  // SDK auto-reconnects on disconnect (was the working default)
  WiFi.setSleepMode(WIFI_NONE_SLEEP);  // keep UDP beacons responsive

  if (persistence_->isProvisioned()) {
    enterSta_();
  } else {
    enterAp_();
  }
}

void NetworkManager::enterSta_() {
  mode_ = Mode::STA;
  modeChanged_ = true;
  const PlugConfig& cfg = persistence_->get();
  WiFi.mode(WIFI_STA);
  WiFi.begin(cfg.ssid, cfg.password);

  if (MDNS.begin(deviceIdentity.hostname().c_str())) {
    MDNS.addService("http", "tcp", HTTP_PORT);
  }
  lastStaCheck_ = 0;
  staStartedMs_ = millis();
}

void NetworkManager::enterAp_() {
  mode_ = Mode::AP;
  modeChanged_ = true;
  apSsid_ = deviceIdentity.apSsid();
  apPassword_ = String(SOFTAP_PASSWORD);

  WiFi.mode(WIFI_AP);
  WiFi.softAP(apSsid_.c_str(), apPassword_.c_str(), 1, 0, 1);
  MDNS.end();
  lastStaCheck_ = 0;
}

void NetworkManager::tick() {
  if (mode_ == Mode::STA) {
    bool connected = (WiFi.status() == WL_CONNECTED);
    unsigned long now = millis();
    if (connected != lastStaConnected_) {
      lastStaConnected_ = connected;
      modeChanged_ = true;
    }
    if (!connected && (now - lastStaCheck_ >= WIFI_RETRY_MS)) {
      lastStaCheck_ = now;
      staRetries_++;
      const PlugConfig& cfg = persistence_->get();
      if (cfg.ssid[0] != '\0') WiFi.begin(cfg.ssid, cfg.password);
    }
    MDNS.update();
  }
}

bool NetworkManager::staConnected() const {
  return mode_ == Mode::STA && WiFi.status() == WL_CONNECTED;
}

bool NetworkManager::modeChanged() { return modeChanged_; }

IPAddress NetworkManager::ip() const {
  if (mode_ == Mode::AP) return WiFi.softAPIP();
  return WiFi.localIP();
}

String NetworkManager::ipString() const {
  return ip().toString();
}

int NetworkManager::rssi() const {
  if (mode_ == Mode::AP) return 0;
  return WiFi.RSSI();
}

void NetworkManager::resetToAp() {
  // Generate a fresh token but KEEP the WiFi credentials so the plug
  // reconnects to the home network on the next power cycle or retry.
  {
    char token[TOKEN_LENGTH + 1];
    deviceIdentity.generateToken(token, sizeof(token));
    persistence_->setToken(token);
  }
  MDNS.end();
  WiFi.disconnect();
  enterAp_();
}

void NetworkManager::scanNetworks(JsonWriter& out) {
  // Disconnect before scanning is not required on ESP8266.
  int n = WiFi.scanNetworks();
  out.beginArray();
  for (int i = 0; i < n; i++) {
    out.beginObject();
    out.key("ssid"); out.valueString(WiFi.SSID(i));
    out.key("rssi"); out.valueInt(WiFi.RSSI(i));
    out.key("open");
    out.valueBool(WiFi.encryptionType(i) == ENC_TYPE_NONE);
    out.endObject();
  }
  out.endArray();
  WiFi.scanDelete();
}
