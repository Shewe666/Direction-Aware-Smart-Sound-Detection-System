# Smart Sound Direction Detector => Setup Guide

## Folder Structure

```
sound_detector/
├── sketch_may3a.ino                  ← Flash to ESP32-S3
├── server.py                         ← Run on your PC/laptop
└── smart_sound_detector_live.html    ← Dashboard (served by Flask)
```

---

## What Changed (Safe Edits Only)

| File | Change | Reason |
|---|---|---|
| `sketch_may3a.ino` | Direction label swap fixed | `left-louder` was labelled "Right Side" — now correctly "Left Side" |
| `smart_sound_detector_live.html` | Server comment updated; `stale` device badge | No logic change — cosmetic only |
| `server.py` | **NEW FILE** | This was the missing piece — bridges ESP32 → dashboard |

Everything else (I2S config, thresholds, margins, LCD, buzzer, GPIO pins, WiFi code, HTTP send interval) is **unchanged**.

---

## Required Arduino Libraries

Install in Arduino IDE → Tools → Manage Libraries:

| Library | Install name |
|---|---|
| LiquidCrystal I2C | `LiquidCrystal I2C` by Frank de Brabander |
| WiFi | Built-in (ESP32 core) |
| HTTPClient | Built-in (ESP32 core) |
| driver/i2s.h | Built-in (ESP-IDF, part of ESP32 core) |

**Board**: ESP32S3 Dev Module (Arduino IDE → Tools → Board → esp32 → ESP32S3 Dev Module)

---

## Required Python Packages

```bash
pip install flask flask-cors
```

Python 3.8+ required.

---

## WiFi / IP Configuration

### Step 1 — Find your laptop's LAN IP

**Windows:**
```
ipconfig
```
Look for `IPv4 Address` under your active adapter. Example: `172.20.10.2`

**Mac/Linux:**
```
ip a        # or: ifconfig
```

### Step 2 — Set IP in Arduino sketch

Open `sketch_may3a.ino`, find line 14:
```cpp
String serverIP = "172.20.10.2";   // ← replace with YOUR laptop IP
```

### Step 3 — Set WiFi credentials in Arduino sketch

Lines 8–9:
```cpp
char ssid[] = "your WiFi network name";        // ← your WiFi network name
char pass[] = "your WiFi password";      // ← your WiFi password
```

>  ESP32 and laptop **must be on the same WiFi network**.

### Step 4 — Dashboard URL

When Flask is running, open your browser to:
```
http://127.0.0.1:5000/
```
Flask serves the HTML file automatically — no separate HTTP server needed.

If you open the `.html` file directly (double-click), change the `SERVER` constant
inside `smart_sound_detector_live.html` (line ~1017):
```js
const SERVER = 'http://YOUR_LAPTOP_IP:5000';
```

---

## Exact Run Order

### 1. Flash ESP32

1. Open `sketch_may3a.ino` in Arduino IDE
2. Update `serverIP`, `ssid`, `pass` as above
3. Select board: ESP32S3 Dev Module
4. Upload to board
5. Open Serial Monitor (115200 baud) — confirm "WiFi Connected" and "ESP IP: …"

### 2. Start Flask server (on your laptop)

```bash
cd sound_detector/
python server.py
```

You should see:
```
Sound Detector Flask Server
Listening on  http://0.0.0.0:5000
Dashboard  →  http://127.0.0.1:5000/
```

### 3. Open dashboard

Open browser → `http://127.0.0.1:5000/`

Click **▶ Start** if not already running.

---

## How Live Data Flows

```
ESP32 (every 2 s)
  └─► HTTP GET  http://<PC_IP>:5000/update?left=…&right=…&dir=…
        └─► Flask stores {left, right, dir} in memory

Browser (every 500 ms)
  └─► HTTP GET  http://127.0.0.1:5000/data
        └─► Flask returns JSON: {"left": 423, "right": 891, "dir": "Right Side", "stale": false}
              └─► Dashboard updates level bars, direction arrows, buzzer state, event log
```

No serial cable. No MQTT broker. No WebSocket server. Pure HTTP — maximally stable.

---

## Dashboard Status Badges

| Badge | Meaning |
|---|---|
| 🟢 LIVE | Flask running + ESP32 sending data |
| 🟡 NO ESP32 | Flask running but ESP32 silent > 10 s |
| ⚫ OFFLINE | Cannot reach Flask server |

---

## Troubleshooting

| Symptom | Fix |
|---|---|
| Dashboard shows OFFLINE | Flask not running — do Step 2 |
| Dashboard shows NO ESP32 | ESP32 not sending — check Serial Monitor for HTTP errors |
| HTTP Response: -1 in Serial Monitor | Wrong `serverIP` in sketch, or laptop firewall blocking port 5000 |
| Wrong direction on LCD | Already fixed in the new sketch |
| LCD not showing anything | I2C address — try `0x3F` instead of `0x27` in sketch line 27 |
| WiFi not connecting | Check SSID/password; ESP32-S3 only supports 2.4 GHz networks |

**Windows firewall fix** (if HTTP Response: -1):
```
netsh advfirewall firewall add rule name="Flask5000" dir=in action=allow protocol=TCP localport=5000
```
