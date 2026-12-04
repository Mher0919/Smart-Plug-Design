#include "ApiServer.h"
#include "config.h"
#include "DeviceIdentity.h"
#include "NetworkManager.h"
#include "RelayController.h"
#include "EnergyMonitor.h"
#include "LoadDetector.h"

#include <ESP8266WebServer.h>

ApiServer apiServer;
String authDebug;

ESP8266WebServer server(HTTP_PORT);

// --- tiny helpers for parsing POST bodies --------------------------------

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

static bool jsonBoolValueOf(const String& body, const char* key) {
  String v = jsonValueOf(body, key);
  v.toLowerCase();
  return v == "true" || v == "1";
}

// Reads a command parameter. The ESP8266 core 3.1.x does not reliably
// expose POST bodies via server.arg("plain"), so the app also sends the
// parameters as query/form fields (server.arg(...)) - prefer those, and
// fall back to JSON body parsing for older clients.
static String commandArg(const String& key) {
  if (server.hasArg(key)) return server.arg(key);
  return jsonValueOf(server.arg("plain"), key.c_str());
}

void ApiServer::begin() {
  // ESP8266WebServer only makes headers available that were explicitly
  // collected; without this, server.header("X-Plug-Token") returns empty
  // even when the app sends the token correctly.
  server.collectHeaders("X-Plug-Token");
  server.on("/device", HTTP_GET, [this]() { handleDevice_(); });
  server.on("/status", HTTP_GET, [this]() { handleStatus_(); });
  server.on("/measurements", HTTP_GET, [this]() { handleMeasurements_(); });
  server.on("/networks", HTTP_GET, [this]() { handleNetworks_(); });
  server.on("/relay", HTTP_POST, [this]() { handleRelay_(); });
  server.on("/name", HTTP_POST, [this]() { handleName_(); });
  server.on("/configure", HTTP_ANY, [this]() { handleConfigure_(); });
  server.on("/reset", HTTP_POST, [this]() { handleReset_(); });
  server.onNotFound([this]() { handleNotFound_(); });
  server.begin();
}

void ApiServer::tick() {
  server.handleClient();
}

bool ApiServer::authorized_() const {
  // While the plug is in setup (AP) mode, reaching it already requires
  // joining its own network - the physical proof of holding the device.
  // No token dance needed for provisioning, and it cannot be blocked by
  // phone network stacks mangling custom headers.
  if (network.mode() == NetworkManager::Mode::AP) {
    authDebug = "AP_OK";
    return true;
  }
  // Copy the config locally: persistence.get() returns a temporary, so a
  // pointer into it would dangle and the token comparison would read garbage.
  PlugConfig cfg = persistence.get();
  const char* token = cfg.token;
  if (token[0] == '\0') {
    authDebug = "AUTH:NO_TKN";
    return false;
  }
  String probe = server.header("X-Plug-Token");
  if (probe.length() != strlen(token) || strcmp(probe.c_str(), token) != 0) {
    // Some HTTP clients / phone network stacks silently drop custom headers,
    // so the app also sends the token as a query/form field and inside the
    // POST body ("token" field).
    probe = commandArg("token");
    if (probe.length() != strlen(token) || strcmp(probe.c_str(), token) != 0) {
      authDebug = "AUTH:HDR=" + String(server.header("X-Plug-Token").length())
                + " BODY=" + String(probe.length())
                + " STORED=" + String(strlen(token));
      Serial.printf("[api] auth DENIED  header_len=%u body_len=%u stored_len=%u\n",
                    (unsigned)server.header("X-Plug-Token").length(),
                    (unsigned)probe.length(),
                    (unsigned)strlen(token));
      return false;
    }
  }
  authDebug = "AUTH:TOK_OK";
  return true;
}

void ApiServer::respondJson_(int code, JsonWriter& j) {
  server.sendHeader("Access-Control-Allow-Origin", "*");
  server.sendHeader("Access-Control-Allow-Headers", "Content-Type, X-Plug-Token");
  server.sendHeader("Access-Control-Allow-Methods", "GET, POST, OPTIONS");
  server.send(code, "application/json", j.str());
}

void ApiServer::respondError_(int code, const char* msg) {
  JsonWriter j;
  j.beginObject();
  j.key("ok"); j.valueBool(false);
  j.key("error"); j.valueString(msg);
  j.endObject();
  respondJson_(code, j);
}

void ApiServer::handleNotFound_() {
  respondError_(404, "not_found");
}

void ApiServer::handleDevice_() {
  JsonWriter j;
  j.beginObject();
  j.key("ok"); j.valueBool(true);
  j.key("fw"); j.valueInt(FIRMWARE_VERSION);
  deviceIdentity.write(j);
  persistence.writeInfo(j);
  j.key("mode");
  j.valueString(network.mode() == NetworkManager::Mode::AP ? "ap" : "sta");
  j.key("ip"); j.valueString(network.ipString());
  j.key("rssi"); j.valueInt(network.rssi());
  relayController.write(j);
  j.key("loadDetected"); j.valueBool(loadDetector.loadDetected());
  j.key("sensorAvailable"); j.valueBool(energyMonitor.sensorAvailable());
  j.key("uptimeMs"); j.valueUInt(millis());
  // Expose the token in all modes so the app can always re-probe and
  // update a stale token after a reset-reboot cycle.
  j.key("pairingToken");
  j.valueString(persistence.get().token);
  j.endObject();
  respondJson_(200, j);
}

void ApiServer::handleStatus_() {
  JsonWriter j;
  j.beginObject();
  j.key("ok"); j.valueBool(true);
  j.key("deviceId"); j.valueString(deviceIdentity.deviceId());
  j.key("mode");
  j.valueString(network.mode() == NetworkManager::Mode::AP ? "ap" : "sta");
  j.key("wifiConnected"); j.valueBool(network.staConnected());
  j.key("ip"); j.valueString(network.ipString());
  j.key("rssi"); j.valueInt(network.rssi());
  relayController.write(j);
  j.key("loadDetected"); j.valueBool(loadDetector.loadDetected());
  j.key("sensorAvailable"); j.valueBool(energyMonitor.sensorAvailable());
  j.key("lastSampleMs"); j.valueUInt(energyMonitor.lastSampleMs());
  j.key("uptimeMs"); j.valueUInt(millis());
  j.endObject();
  respondJson_(200, j);
}

void ApiServer::handleMeasurements_() {
  JsonWriter j;
  j.beginObject();
  j.key("ok"); j.valueBool(true);
  j.key("deviceId"); j.valueString(deviceIdentity.deviceId());
  energyMonitor.write(j);
  relayController.write(j);
  j.key("loadDetected"); j.valueBool(loadDetector.loadDetected());
  j.endObject();
  respondJson_(200, j);
}

void ApiServer::handleNetworks_() {
  if (network.mode() != NetworkManager::Mode::AP) {
    respondError_(403, "only_in_setup_mode");
    return;
  }
  JsonWriter j;
  j.beginObject();
  j.key("ok"); j.valueBool(true);
  j.key("networks");
  network.scanNetworks(j);
  j.endObject();
  respondJson_(200, j);
}

void ApiServer::handleRelay_() {
  if (!authorized_()) {
    respondError_(401, "unauthorized");
    return;
  }
  String body = server.arg("plain");
  String stateArg = commandArg("state");
  stateArg.toLowerCase();
  bool state = stateArg.length() > 0
      ? (stateArg == "true" || stateArg == "1")
      : jsonBoolValueOf(body, "state");
  String err;
  if (!relayController.setRemote(state, err)) {
    respondError_(429, err.c_str());
    return;
  }
  JsonWriter j;
  j.beginObject();
  j.key("ok"); j.valueBool(true);
  relayController.write(j);
  j.endObject();
  respondJson_(200, j);
}

void ApiServer::handleName_() {
  if (!authorized_()) {
    respondError_(401, "unauthorized");
    return;
  }
  String name = commandArg("name");
  name.trim();
  if (name.length() == 0 || name.length() > 32) {
    respondError_(400, "invalid_name");
    return;
  }
  persistence.setName(name.c_str());
  JsonWriter j;
  j.beginObject();
  j.key("ok"); j.valueBool(true);
  j.key("name"); j.valueString(name);
  j.endObject();
  respondJson_(200, j);
}

void ApiServer::handleConfigure_() {
  if (network.mode() != NetworkManager::Mode::AP) {
    respondError_(403, "only_in_setup_mode");
    return;
  }
  if (!authorized_()) {
    respondError_(401, "unauthorized");
    return;
  }
  // Prefer query/form fields (most compatible with various Content-Type
  // headers and the ESP8266 core's unreliable plain-body parsing); fall back
  // to JSON body parsing when fields are absent.
  String ssid = server.arg("ssid");
  String password = server.arg("password");
  String name = server.arg("name");
  authDebug = "cfg: ssid=[" + ssid + "] plain=" + String(server.arg("plain").length());
  if (ssid.length() == 0) {
    ssid = jsonValueOf(server.arg("plain"), "ssid");
    password = jsonValueOf(server.arg("plain"), "password");
    name = jsonValueOf(server.arg("plain"), "name");
  }
  ssid.trim();
  password.trim();
  if (ssid.length() == 0 || ssid.length() > 32) {
    respondError_(400, "invalid_ssid");
    return;
  }
  if (password.length() > 64) {
    respondError_(400, "invalid_password");
    return;
  }

  persistence.setWifi(ssid.c_str(), password.c_str(), name.length() ? name.c_str() : nullptr);

  JsonWriter j;
  j.beginObject();
  j.key("ok"); j.valueBool(true);
  j.key("message"); j.valueString("provisioned");
  j.endObject();
  respondJson_(200, j);

  // Flush the response and wait for TCP delivery before rebooting,
  // otherwise the phone never sees the 200 and thinks provisioning failed.
  server.sendContent("");
  delay(1000);
  ESP.restart();
}

void ApiServer::handleReset_() {
  if (!authorized_()) {
    respondError_(401, "unauthorized");
    return;
  }
  JsonWriter j;
  j.beginObject();
  j.key("ok"); j.valueBool(true);
  j.endObject();
  respondJson_(200, j);
  // Full factory reset: erase the WiFi credentials, device name, pairing
  // token and load threshold, then reboot. On the next boot the plug is
  // unprovisioned and boots straight into pairing (AP) mode.
  delay(300);
  persistence.clear();
  ESP.restart();
}
