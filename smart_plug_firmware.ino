// ===========================================================================
// Smart Plug Firmware - ESP8266
//
// Real hardware smart-plug controller. Connects a physical relay (GPIO5) and
// a PZEM-004T v3.0 energy monitor to the phone app via local Wi-Fi.
//
// Preserved from the original working test sketch:
//   - Relay on GPIO5 (D1), LOW = ON (active-LOW module)
//   - PZEM-004T v3.0 on hardware Serial @ 9600
//   - OLED SSD1306 on I2C SDA=14 / SCL=12
//
// Architecture:
//   - SoftAP provisioning mode ("SmartPlug-XXXX", pw "smartplug") with an
//     HTTP setup server on 192.168.4.1 for pairing and WiFi configuration
//   - STA mode with HTTP API + UDP discovery beacons on the home network
//   - Non-blocking loop (no excessive delay())
// ===========================================================================

#include "config.h"

#include "DeviceIdentity.h"
#include "Persistence.h"
#include "NetworkManager.h"
#include "RelayController.h"
#include "EnergyMonitor.h"
#include "LoadDetector.h"
#include "ApiServer.h"
#include "Beacon.h"
#include "CloudSync.h"
#include "JsonWriter.h"

#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <ESP8266WiFi.h>

#define SCREEN_WIDTH  128
#define SCREEN_HEIGHT 64
#define OLED_RESET    -1

Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, OLED_RESET);
bool oledReady = false;

void setup() {
  // 1. Relay first: safe OFF before anything else can energize the load.
  relayController.begin();

  // 2. Persistent configuration (WiFi creds, name, token, load threshold).
  persistence.begin();

  // 3. Pairing token: generated immediately after persistence init so the
  //    API server never serves an empty token. If missing, this is either a
  //    fresh device or a factory-reset one.
  {
    PlugConfig cfg = persistence.get();
    if (cfg.token[0] == '\0') {
      char token[TOKEN_LENGTH + 1];
      deviceIdentity.generateToken(token, sizeof(token));
      persistence.setToken(token);
    }
  }

  // 4. Hardware identity (deviceId from the ESP8266 chip - stable forever).
  WiFi.mode(WIFI_STA);          // lets WiFi.macAddress() work reliably
  deviceIdentity.begin();

  // 5. Networking (AP when unprovisioned, STA + auto-reconnect otherwise).
  network.begin(persistence);

  // 6. Energy monitor on hardware Serial (PZEM-004T).
  energyMonitor.begin();

  // 7. Load detection (threshold + hysteresis + debounce).
  loadDetector.begin(persistence);

  // 8. HTTP command server + UDP discovery beacon + cloud bridge.
  apiServer.begin();
  beacon.begin();
  cloudSync.begin();

  // 9. OLED (optional - continue without it if the display is missing).
  Wire.begin(OLED_SDA_PIN, OLED_SCL_PIN);
  if (display.begin(SSD1306_SWITCHCAPVCC, OLED_ADDR)) {
    oledReady = true;
    display.clearDisplay();
    display.setTextSize(1);
    display.setTextColor(SSD1306_WHITE);
    display.setCursor(0, 0);
    display.println("Smart Plug FW " + String(FIRMWARE_VERSION));
    display.println(deviceIdentity.deviceId());
    display.display();
  }
}

unsigned long lastOledMs = 0;

void loop() {
  network.tick();
  apiServer.tick();
  cloudSync.tick(network.staConnected());
  energyMonitor.tick();
  beacon.tick(network.staConnected());

  if (energyMonitor.latest().valid) {
    loadDetector.tick(energyMonitor.latest().power);
  }

  updateDisplay();
}

void updateDisplay() {
  if (!oledReady) return;
  unsigned long now = millis();
  if (now - lastOledMs < OLED_UPDATE_MS) return;
  lastOledMs = now;

  display.clearDisplay();
  display.setCursor(0, 0);

  if (network.mode() == NetworkManager::Mode::AP) {
    display.println("SETUP MODE");
    display.println(network.apSsid());
    display.println("PW: " + network.apPassword());
    display.println("IP: " + network.ipString());
  } else {
    if (network.staConnected()) {
      display.println("IP: " + network.ipString());
    } else {
      display.println("WIFI: connecting...");
      const PlugConfig& cfg = persistence.get();
      display.println("SSID: " + String(cfg.ssid));
      display.println("Status: " + String(WiFi.status()));
      display.println("Retry: " + String(network.staRetries()));
    }
  }

  display.println("Relay: " + String(relayController.relayOn() ? "ON " : "OFF"));
  const EnergyMonitor::Sample& s = energyMonitor.latest();
  if (energyMonitor.sensorAvailable() && s.valid) {
    display.println("P: " + String(s.power, 1) + " W");
    display.println("V: " + String(s.voltage, 1) + " I: " + String(s.current, 2));
    display.println("E: " + String(s.energy, 3) + " kWh");
    display.println("Load: " + String(loadDetector.loadDetected() ? "DETECTED" : "none"));
  } else {
    display.println("Measurement unavailable");
    display.println("(PZEM-004T)");
  }
  if (authDebug.length() > 0) {
    display.setCursor(0, display.height() - 10);
    display.print(authDebug);
  }
  display.display();
}
