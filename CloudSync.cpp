#include "CloudSync.h"
#include "config.h"
#include "DeviceIdentity.h"
#include "NetworkManager.h"
#include "RelayController.h"
#include "EnergyMonitor.h"
#include "LoadDetector.h"
#include "JsonWriter.h"

#include <WiFiClientSecure.h>
#include <ESP8266HTTPClient.h>

CloudSync cloudSync;

static WiFiClientSecure secureClient;
static HTTPClient http;

// Parse "key":"value" or "key":123 out of a JSON string.
static String jsonValueOf(const String& body, const char* key) {
  String k = String("\"") + key + "\"";
  int i = body.indexOf(k);
  if (i < 0) return String();
  i += k.length();
  while (i < (int)body.length() && (body[i] == ':' || body[i] == ' ' || body[i] == '\t' || body[i] == '\r' || body[i] == '\n')) i++;
  if (i >= (int)body.length()) return String();
  char c = body[i];
  if (c == '"') {
    int end = i + 1;
    while (end < (int)body.length() && body[end] != '"') {
      if (body[end] == '\\') end++;
      end++;
    }
    return body.substring(i + 1, end);
  }
  int end = i;
  while (end < (int)body.length() && body[end] != ',' && body[end] != '}' && body[end] != ' ' && body[end] != '\r' && body[end] != '\n') end++;
  return body.substring(i, end);
}

void CloudSync::begin() {
#if CLOUD_INSECURE
  secureClient.setInsecure();
#else
  // Certificate verification enabled but no trusted root provided: leave the
  // default trust store (system CA bundle) in place.
#endif
  http.setTimeout(CLOUD_TIMEOUT_MS);
  nextRetryMs_ = 0;
}

void CloudSync::tick(bool staConnected) {
  if (!CLOUD_ENABLED || !staConnected) {
    lastError_ = false;
    return;
  }
  unsigned long now = millis();
  if (now < nextRetryMs_) return;
  if (registered_ && (now - lastPollMs_) < CLOUD_POLL_MS) return;

  bool ok;
  if (!registered_) {
    ok = register_();
    if (!ok) {
      lastError_ = true;
      nextRetryMs_ = now + CLOUD_RETRY_MS;
      return;
    }
    registered_ = true;
  }
  ok = poll_();
  if (!ok) {
    lastError_ = true;
    nextRetryMs_ = now + CLOUD_RETRY_MS;
    return;
  }
  lastError_ = false;
  lastPollOkAt_ = now;
  lastPollMs_ = now;
  nextRetryMs_ = 0;
}

String CloudSync::buildRegisterBody_() const {
  JsonWriter j;
  j.beginObject();
  j.key("deviceId"); j.valueString(deviceIdentity.deviceId());
  j.key("token"); j.valueString(persistence.get().token);
  j.key("fw"); j.valueString(String(FIRMWARE_VERSION));
  j.key("name"); j.valueString(persistence.get().deviceName);
  j.key("ip"); j.valueString(network.ipString());
  j.endObject();
  return j.str();
}

String CloudSync::buildPollBody_() const {
  const EnergyMonitor::Sample& s = energyMonitor.latest();
  JsonWriter j;
  j.beginObject();
  j.key("deviceId"); j.valueString(deviceIdentity.deviceId());
  j.key("token"); j.valueString(persistence.get().token);
  j.key("relayOn"); j.valueBool(relayController.relayOn());
  j.key("relayConfirmed"); j.valueBool(relayController.confirmed());
  j.key("loadDetected"); j.valueBool(loadDetector.loadDetected());
  j.key("sensorAvailable"); j.valueBool(energyMonitor.sensorAvailable());
  j.key("uptimeMs"); j.valueUInt(millis());
  if (s.valid) {
    j.key("power"); j.valueFloat(s.power, 1);
    j.key("voltage"); j.valueFloat(s.voltage, 1);
    j.key("current"); j.valueFloat(s.current, 3);
    j.key("energyKwh"); j.valueFloat(s.energy, 4);
  } else {
    j.key("power"); j.raw("null");
    j.key("voltage"); j.raw("null");
    j.key("current"); j.raw("null");
    j.key("energyKwh"); j.raw("null");
  }
  if (lastCommandId_ > 0) {
    j.key("lastCommandId"); j.valueUInt(lastCommandId_);
  }
  j.endObject();
  return j.str();
}

bool CloudSync::httpPost_(const String& path, const String& body, String& response) {
  String url = String(CLOUD_URL) + path;
  http.begin(secureClient, url);
  http.addHeader("Content-Type", "application/json");
  http.addHeader("Connection", "close");
  int code = http.POST(body);
  if (code == 200) {
    response = http.getString();
    http.end();
    return true;
  }
  http.end();
  return false;
}

bool CloudSync::register_() {
  String resp;
  if (!httpPost_("/api/plugs/register", buildRegisterBody_(), resp)) return false;
  return jsonValueOf(resp, "ok") == "true";
}

bool CloudSync::poll_() {
  String resp;
  if (!httpPost_("/api/plugs/poll", buildPollBody_(), resp)) return false;
  return applyCommand_(resp);
}

bool CloudSync::applyCommand_(const String& body) {
  // {"ok":true,"command":{"id":123,"type":"relay","state":true}|null}
  String cmdType = jsonValueOf(body, "type");
  String okFlag = jsonValueOf(body, "ok");
  if (okFlag != "true") return false;
  if (cmdType.isEmpty() || cmdType == "relay") {
    String idStr = jsonValueOf(body, "id");
    String stateStr = jsonValueOf(body, "state");
    if (idStr.length() > 0 && !stateStr.isEmpty()) {
      unsigned long id = strtoul(idStr.c_str(), nullptr, 10);
      if (id != lastCommandId_) {
        String err;
        bool on = (stateStr == "true");
        relayController.setRemote(on, err);
        lastCommandId_ = id;
      }
    }
  }
  return true;
}

void CloudSync::setLastCommandId(unsigned long id) { lastCommandId_ = id; }