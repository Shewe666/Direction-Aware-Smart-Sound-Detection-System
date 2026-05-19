"""
sound_detector/server.py
========================
Lightweight Flask bridge between the ESP32 and the browser dashboard.

Flow:
  ESP32  ──GET──►  /update?left=…&right=…&dir=…   (pushes new reading every 2 s)
  Browser ──GET──►  /data                           (polls every 500 ms)
  Browser ──GET──►  /                               (serves the dashboard HTML)

Run:
  pip install flask flask-cors
  python server.py
"""

from flask import Flask, request, jsonify, send_from_directory
from flask_cors import CORS
import time, os, threading

app = Flask(__name__)
CORS(app)   # allow browser on any origin to reach us

# ── Shared state (protected by a lock for thread safety) ──────────────────────
_lock = threading.Lock()
_state = {
    "left":      0,
    "right":     0,
    "dir":       "None",
    "timestamp": 0.0,   # epoch seconds of last ESP32 push
}

# ── ESP32 pushes data here ────────────────────────────────────────────────────
@app.route("/update")
def update():
    left  = request.args.get("left",  "0")
    right = request.args.get("right", "0")
    dir_  = request.args.get("dir",   "None")

    with _lock:
        _state["left"]      = int(left)
        _state["right"]     = int(right)
        _state["dir"]       = dir_
        _state["timestamp"] = time.time()

    print(f"[ESP32] L:{left}  R:{right}  Dir:{dir_}")
    return "OK", 200

# ── Browser dashboard polls here ──────────────────────────────────────────────
@app.route("/data")
def data():
    with _lock:
        payload = dict(_state)

    # Tell the dashboard if the ESP32 has gone silent (> 10 s without a push)
    payload["stale"] = (time.time() - payload["timestamp"]) > 10
    return jsonify(payload)

# ── Serve the dashboard HTML directly from this folder ────────────────────────
@app.route("/")
def index():
    # Look for the HTML file next to server.py
    folder = os.path.dirname(os.path.abspath(__file__))
    return send_from_directory(folder, "smart_sound_detector_live.html")

# ── Health-check ──────────────────────────────────────────────────────────────
@app.route("/ping")
def ping():
    return "pong", 200

# ─────────────────────────────────────────────────────────────────────────────
if __name__ == "__main__":
    print("=" * 55)
    print("  Sound Detector Flask Server")
    print("  Listening on  http://0.0.0.0:5000")
    print("  Dashboard  →  http://127.0.0.1:5000/")
    print("  Data feed  →  http://127.0.0.1:5000/data")
    print("=" * 55)
    # host="0.0.0.0" so the ESP32 can reach us on the LAN
    app.run(host="0.0.0.0", port=5000, debug=False)
