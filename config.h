#pragma once

// ---------------------------------------------------------------------------
// Smart Plug Firmware - Hardware configuration
//
// PRESERVED FROM THE ORIGINAL TEST SKETCH (do not change without rewiring):
//   - Relay  : GPIO5 (NodeMCU D1), active LOW (digitalWrite LOW = relay ON)
//   - OLED   : I2C on SDA=14 / SCL=12 (Wire.begin(14, 12)), address 0x3C
//   - PZEM   : PZEM-004T v3.0 on the ESP8266 hardware Serial port @ 9600 baud
//              (TX=GPIO1 / RX=GPIO3)
// ---------------------------------------------------------------------------

// Relay
#define RELAY_PIN             5      // GPIO5 = NodeMCU D1 -> relay IN
#define RELAY_ON_STATE        LOW    // module uses active-LOW optocoupler
#define RELAY_OFF_STATE       HIGH
#define RELAY_MIN_INTERVAL_MS 1000   // minimum time between relay commands
#define RELAY_CONFIRM_MS      50     // time after which a new GPIO state is "confirmed"

// OLED display
#define OLED_SDA_PIN          14
#define OLED_SCL_PIN          12
#define OLED_ADDR             0x3C

// PZEM-004T v3.0 energy monitor on hardware Serial
#define PZEM_BAUD             9600
#define PZEM_SAMPLE_MS        2000   // full measurement sample every 2 seconds

// Networking
#define SOFTAP_SSID_PREFIX    "SmartPlug-"
#define SOFTAP_PASSWORD       "smartplug"   // printed on the OLED during setup
#define UDP_BEACON_PORT       4210
#define HTTP_PORT             80
#define WIFI_RETRY_MS         10000  // STA reconnect check interval
#define WIFI_STA_TIMEOUT_MS   120000 // switch to AP after 2 min (keeps credentials for next retry)
#define BEACON_MS             2000   // UDP discovery beacon interval (STA only)
#define OLED_UPDATE_MS        1000

// Load detection (configurable at runtime via POST /configure)
#define LOAD_THRESHOLD_W_DEFAULT   10   // power above this (W) counts as a load
#define LOAD_ON_SAMPLES            3    // consecutive samples above threshold to switch ON
#define LOAD_OFF_SAMPLES           5    // consecutive samples below cut-off to switch OFF
#define LOAD_HYSTERESIS_PCT_DEFAULT 50  // OFF when power < threshold * 50% (hysteresis)

// Pairing token
#define TOKEN_LENGTH 16   // hexadecimal characters

// Cloud bridge (Render / Node backend). The plug POLLS the backend over
// HTTPS because it sits behind the router and cannot receive inbound
// connections. Set CLOUD_ENABLED 0 to keep the plug purely LAN-local.
#define CLOUD_ENABLED     1
#define CLOUD_URL         "https://smart-plug-backend-wt55.onrender.com"
#define CLOUD_POLL_MS     3000   // telemetry + command poll interval
#define CLOUD_RETRY_MS    10000  // backoff after a failed poll
#define CLOUD_TIMEOUT_MS  6000   // per-request timeout
#define CLOUD_INSECURE    1      // 1 = skip TLS cert verification (simplest
                                 //      for Render free tier / Let's Encrypt);
                                 // 0 = require a trusted certificate

// Bumped after every behavioral firmware fix; reported by /device so the app
// (and this debugging session) can confirm which binary is really running.
#define FIRMWARE_VERSION 4

// EEPROM layout
#define EEPROM_SIZE  512
#define CONFIG_MAGIC 0x53504C47  // "SPLG"
#define CONFIG_VERSION 1
