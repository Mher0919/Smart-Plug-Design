#pragma once

#include <Arduino.h>
#include "JsonWriter.h"
#include "Persistence.h"

// ---------------------------------------------------------------------------
// HTTP command server (port 80) - the communication contract with the phone:
//
//   GET  /device        identity + mode + state. In AP (setup) mode it also
//                       returns the pairing token (this is how pairing works).
//   GET  /status        connection/relay/load/sensor status
//   GET  /measurements  latest real PZEM measurement (null when unavailable)
//   GET  /networks      nearby WiFi networks (setup mode only)
//   POST /relay         {"state": true|false}   -> commands the physical relay
//   POST /name          {"name": "PC"}          -> renames the plug
//   POST /configure     {"ssid","password","name"?} -> provision (setup mode)
//   POST /reset         clears config + reboots into setup mode
//
// Commands require the pairing token in the "X-Plug-Token" header.
// ---------------------------------------------------------------------------

class ApiServer {
 public:
  void begin();
  void tick();   // call frequently from loop()

 private:
  bool authorized_() const;              // token check for commands
  void handleNotFound_();
  void handleDevice_();
  void handleStatus_();
  void handleMeasurements_();
  void handleNetworks_();
  void handleRelay_();
  void handleName_();
  void handleConfigure_();
  void handleReset_();
  void respondJson_(int code, JsonWriter& j);
  void respondError_(int code, const char* msg);
};

extern ApiServer apiServer;

// Diagnostic: set by authorized_() on every request so the OLED can show it.
extern String authDebug;
