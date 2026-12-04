# Smart Plug Firmware (ESP8266)

This is the firmware for a small Wi-Fi smart plug. The plug can:

- turn an appliance on and off with a relay,
- measure voltage, current, power and energy with a PZEM-004T v3.0,
- show its state on a small OLED screen,
- talk to your own app over Wi-Fi (simple HTTP/JSON API), and
- optionally sync with a cloud backend.

The wiring diagram is included in this folder as `smart_plug_schematic.png`.

![Smart Plug schematic](smart_plug_schematic.png)

## 1. The schematic, in plain words

Power enters at the **AC plug** on the left and leaves at the **socket** on the right.

- **Live (L, orange)** goes through a fuse, then through the PZEM-004T
  (`Lin` to `Lout`), then through the relay, and finally to the socket.
  The relay is the switch that turns the appliance on and off.
- **Neutral (N, blue)** passes straight through the PZEM (`Nin` to `Nout`)
  and goes to the socket.
- **Earth (G, green)** is connected directly from the plug to the socket.
- The **blue part across L and N** is a varistor. It protects the circuit
  from voltage spikes.
- The **HLK-PM01** is a small AC-to-5V power supply. It is connected before
  the relay, so the electronics stay powered even when the plug is OFF.
- The HLK-PM01 gives **5V and GND** to the MCU (ESP8266/NodeMCU) and to the
  relay module.
- The **MCU talks to the PZEM** over a serial UART link (`Tx`/`Rx`) at
  9600 baud.
- The **MCU switches the relay** with GPIO5 (D1). The relay module is
  active-LOW, so a LOW signal means ON.

### Pin connections

| ESP8266 pin | Connected to | Notes |
|-------------|--------------|-------|
| GPIO5 (D1) | Relay IN | LOW = relay ON |
| GPIO1 (TX) | PZEM RX | 9600 baud |
| GPIO3 (RX) | PZEM TX | 9600 baud |
| GPIO14 (D2) | OLED SDA | I2C, address 0x3C |
| GPIO12 (D6) | OLED SCL | I2C |
| 5V / GND | HLK-PM01 output | powers MCU and relay |

The PZEM uses the hardware serial port, which is also the USB debug port.
Disconnect the PZEM from RX/TX while flashing if uploads fail.

## 2. How the firmware works

### Startup

When the plug powers on, the firmware does this in order:

1. **Turns the relay OFF first.** This is a safety step so the load cannot
   switch on unexpectedly during boot.
2. **Loads saved settings** from EEPROM: Wi-Fi name and password, device
   name, pairing token and load threshold.
3. **Creates a pairing token** (16 hex characters) if the plug is new or was
   factory reset.
4. **Creates a device ID** from the ESP8266 chip ID, for example
   `SP-00a1b2c3`. This ID never changes.
5. **Starts networking:**
   - If no Wi-Fi is saved, the plug starts a setup hotspot.
   - If Wi-Fi is saved, the plug joins the home network.
6. **Starts the rest:** energy sampling, load detection, HTTP server,
   discovery beacon, cloud sync and OLED.
7. **Runs in a loop** with no long blocking delays, so the API stays
   responsive while everything else keeps working.

### The main parts

| Part | What it does |
|------|--------------|
| `DeviceIdentity` | Builds the stable device ID, MAC address and hostname. |
| `Persistence` | Stores Wi-Fi credentials, name, token and thresholds in EEPROM. |
| `NetworkManager` | Runs setup (AP) mode or home (STA) mode, reconnects every 10 s, starts mDNS. |
| `RelayController` | Switches the relay safely, boots it OFF, allows at most one command per second. |
| `EnergyMonitor` | Reads the PZEM every 2 s. Marks the sensor unavailable if readings stop. Energy is counted from the last boot. |
| `LoadDetector` | Decides if an appliance is plugged in using a power threshold, hysteresis and a few confirmations in a row. |
| `ApiServer` | Serves the HTTP/JSON API on port 80. |
| `Beacon` | Broadcasts a UDP discovery packet on port 4210 every 2 s while on the home Wi-Fi. |
| `CloudSync` | Optionally polls the cloud backend every 3 s and applies relay commands. |
| OLED | Shows setup info, IP address, relay state, live measurements and load state. |

### Setup mode vs. normal mode

- **Setup mode (AP):** the plug creates a Wi-Fi hotspot named
  `SmartPlug-XXXX` with password `smartplug`. The OLED shows the SSID,
  password and IP `192.168.4.1`.
- **Normal mode (STA):** the plug joins your home Wi-Fi and gets an IP from
  your router. The OLED shows that IP. The plug also sends UDP discovery
  beacons so your app can find it automatically.

### Load detection

The plug considers an appliance "connected" when the measured power stays
above the threshold (default **10 W**) for 3 samples in a row. It considers
the appliance "removed" when power stays below 50% of the threshold for 5
samples in a row. The threshold can be changed in `config.h`.

## 3. Connecting it to your custom app

Your app can talk to the plug in two ways:

1. **Locally**, over your home Wi-Fi using the HTTP API (simplest).
2. **Through the cloud**, using the optional backend bridge.

### Step 1: First-time setup (pair the plug)

1. Power on a new plug. It starts the hotspot `SmartPlug-XXXX`.
2. Connect your phone or computer to that hotspot. Password: `smartplug`.
3. Optionally list nearby Wi-Fi networks:
   `GET http://192.168.4.1/networks`
4. Send your home Wi-Fi details:

   ```http
   POST http://192.168.4.1/configure
   Content-Type: application/json

   {"ssid": "MyHomeWiFi", "password": "mysecret", "name": "TV Plug"}
   ```

   In setup mode no pairing token is needed.
5. The plug saves the settings, reboots and joins your home Wi-Fi. The OLED
   now shows its new IP address.

### Step 2: Find the plug on the home network

Use any of these methods:

- **Read the IP from the OLED.**
- **Listen for UDP beacons** on port 4210. The plug broadcasts a JSON
  packet every 2 s containing `deviceId`, `ip`, `port`, `name`, relay state
  and measurements.
- **Use the mDNS hostname:** `http://smartplug-xxxx.local` (the last four
  characters come from the device ID).

### Step 3: Use the HTTP API

All responses are JSON. Commands need the pairing token, which you can get
from `GET /device` (`pairingToken` field) or from the UDP beacon. Send the
token in the `X-Plug-Token` header, or as a `token` field in the body or
query string.

| Method | Path | What it does | Needs token |
|--------|------|--------------|-------------|
| GET | `/device` | Identity, mode, IP, token, settings | No |
| GET | `/status` | Relay, Wi-Fi, load and sensor state | No |
| GET | `/measurements` | Voltage, current, power, energy, frequency, power factor | No |
| GET | `/networks` | Nearby Wi-Fi networks | No (setup mode only) |
| POST | `/relay` | Switch the relay: `{"state": true}` | Yes |
| POST | `/name` | Save a display name: `{"name": "TV Plug"}` | Yes |
| POST | `/configure` | Save home Wi-Fi (setup mode only) | No in setup mode |
| POST | `/reset` | Factory reset and reboot | Yes |

Example calls with `curl` (replace the IP and token):

```bash
# Read live measurements
curl http://192.168.1.42/measurements

# Turn the relay ON
curl -X POST http://192.168.1.42/relay \
  -H "Content-Type: application/json" \
  -H "X-Plug-Token: YOURTOKEN" \
  -d "{\"state\": true}"

# Rename the plug
curl -X POST http://192.168.1.42/name \
  -H "Content-Type: application/json" \
  -H "X-Plug-Token: YOURTOKEN" \
  -d "{\"name\": \"TV Plug\"}"
```

Example `GET /measurements` response:

```json
{
  "ok": true,
  "deviceId": "SP-00a1b2c3",
  "voltage": 230.4,
  "current": 0.612,
  "power": 141.2,
  "energy": 12.34,
  "frequency": 50.0,
  "powerFactor": 0.97,
  "sensorAvailable": true,
  "measuredAtMs": 52410,
  "relay": true,
  "relayConfirmed": true,
  "loadDetected": true
}
```

### Typical app flow

1. Discover the plug (UDP beacon, mDNS, or manual IP).
2. Call `GET /device` and save the `deviceId`, `pairingToken` and `ip`.
3. Poll `GET /measurements` and `GET /status` to show live data.
4. Control the plug with `POST /relay`.
5. Optionally set a friendly name with `POST /name`.

### Good to know

- Relay commands are rate-limited to one per second. If you send them too
  fast, the plug replies with HTTP 429 `rate_limited`.
- The energy value starts again from 0 after every reboot. The app should
  keep its own long-term history if needed.
- If the PZEM is not connected or stops responding, measurement fields are
  `null` and `sensorAvailable` is `false`.
- Factory reset: `POST /reset` wipes Wi-Fi settings, name, token and
  thresholds, then reboots into setup mode.

### Optional: cloud connection

The firmware can also poll a cloud backend, which is useful when the app is
not on the same Wi-Fi network. It is enabled in `config.h`:

```cpp
#define CLOUD_ENABLED 1
#define CLOUD_URL "https://smart-plug-backend-wt55.onrender.com"
```

While on Wi-Fi, the plug calls:

- `POST /api/plugs/register` once, sending `deviceId`, `token`, firmware
  version, name and IP.
- `POST /api/plugs/poll` every 3 seconds, sending telemetry and receiving an
  optional relay command.

Set `CLOUD_ENABLED` to `0` if you want a completely local, offline plug.

## 4. Building and flashing

1. Open `smart_plug_firmware/smart_plug_firmware.ino` in the Arduino IDE.
2. Select board **NodeMCU 1.0 (ESP-12E Module)**.
3. Install these libraries from the Library Manager:
   - Adafruit GFX
   - Adafruit SSD1306
   - PZEM004Tv30
4. Connect the board over USB and upload.
5. Pins and defaults are all in `config.h` if you need to change them.

Firmware version is defined as `FIRMWARE_VERSION` in `config.h` and is
reported as `fw` by `GET /device`.
