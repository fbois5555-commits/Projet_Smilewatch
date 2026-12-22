"""
SmileWatch Studio - Logiciel de gestion interactif PC (BLE + Dashboard Web local)
Usage:
    python Code/smilewatch_manager.py
"""

import asyncio
import json
import secrets
import sys
import threading
import time
import webbrowser
from datetime import datetime
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
from bleak import BleakClient, BleakScanner

ALLOWED_HOST = "127.0.0.1:8765"
ALLOWED_ORIGIN = f"http://{ALLOWED_HOST}"
CSRF_TOKEN = secrets.token_urlsafe(24)
MAX_POST_BYTES = 65536

CHAR_TELEM_UUID = "534d5731-0001-4c45-8000-00805f9b34fb"
CHAR_TIME_UUID  = "534d5732-0001-4c45-8000-00805f9b34fb"
CHAR_CMD_UUID   = "534d5733-0001-4c45-8000-00805f9b34fb"

OTA_BASE_ADDR_UUID = "0000fe22-8e22-4541-9d4c-21edae82ed19"
OTA_CONF_UUID      = "0000fe23-8e22-4541-9d4c-21edae82ed19"
OTA_RAW_DATA_UUID  = "0000fe24-8e22-4541-9d4c-21edae82ed19"

DEFAULT_BIN = Path(__file__).parent / "SmileWatch1" / "Debug" / "SmileWatch1.bin"

SCREENS = [
    "1: Accueil", "2: Coeur", "3: Sante", "4: Activite",
    "5: Sport", "6: Chrono", "7: Smart", "8: Config"
]

state_lock = threading.Lock()
app_state = {
    "connected": False,
    "status": "Pret. Clique sur Connecter.",
    "ota_progress": 0,
    "ota_running": False,
    "last_update": 0.0,
    "telemetry": {
        "steps": 0, "battery_mv": 0, "battery_pct": 0,
        "hr_bpm": 0, "spo2": 0, "temp_c": 0.0, "lux": 0,
        "hw": {"imu": False, "temp": False, "als": False, "hr": False, "drv": False, "flash": False},
        "cfg": {"nv": False, "so": False, "dx": False, "nu": False, "ag": False, "sd": False, "cinema": False, "auto_bright": True},
        "screen": 0, "time": "--:--:--", "day": 1
    }
}

ble_loop = None
cmd_queue = None


def set_status(msg: str):
    with state_lock:
        app_state["status"] = msg


def parse_telemetry(data: bytearray):
    if len(data) < 20:
        return
    steps = int.from_bytes(data[0:4], "little")
    vbat_mv = int.from_bytes(data[4:6], "little")
    bat_pct = data[6]
    hr = data[7]
    spo2 = data[8]
    temp_deci = int.from_bytes(data[9:11], "little", signed=True)
    lux = int.from_bytes(data[11:13], "little")
    hw = data[13]
    cfg = data[14]
    scr = data[15] & 0x7F
    s2_sport = bool(data[15] & 0x80)
    hh, mm, ss, day = data[16], data[17], data[18], data[19]

    with state_lock:
        app_state["last_update"] = time.time()
        app_state["telemetry"] = {
            "steps": steps,
            "battery_mv": vbat_mv,
            "battery_pct": bat_pct,
            "hr_bpm": hr,
            "spo2": spo2,
            "temp_c": round(temp_deci / 10.0, 1),
            "lux": lux,
            "hw": {
                "imu": bool(hw & (1 << 0)),
                "temp": bool(hw & (1 << 1)),
                "als": bool(hw & (1 << 2)),
                "hr": bool(hw & (1 << 3)),
                "drv": bool(hw & (1 << 4)),
                "flash": bool(hw & (1 << 5)),
            },
            "cfg": {
                "nv": bool(cfg & (1 << 0)),
                "so": bool(cfg & (1 << 1)),
                "dx": bool(cfg & (1 << 2)),
                "nu": bool(cfg & (1 << 3)),
                "ag": bool(cfg & (1 << 4)),
                "sd": bool(cfg & (1 << 5)),
                "cinema": bool(cfg & (1 << 6)),
                "auto_bright": bool(cfg & (1 << 7)),
            },
            "screen": scr,
            "s2_long_sport": s2_sport,
            "time": f"{hh:02d}:{mm:02d}:{ss:02d}",
            "day": day,
        }


async def ble_worker():
    global cmd_queue
    cmd_queue = asyncio.Queue()
    client = None

    while True:
        try:
            action = await cmd_queue.get()
            kind = action.get("action")

            if kind == "connect":
                if client and client.is_connected:
                    await client.disconnect()
                set_status("Recherche de 'SmileWatch' en Bluetooth...")
                dev = await BleakScanner.find_device_by_filter(
                    lambda d, adv: d.name and ("smilewatch" in d.name.lower() or "bangle.js" in d.name.lower()),
                    timeout=10.0,
                )
                if not dev:
                    set_status("Montre 'SmileWatch' introuvable. Verifie qu'elle est allumee.")
                    continue

                def on_disc(_c):
                    with state_lock:
                        app_state["connected"] = False
                        app_state["status"] = "Deconnecte."

                client = BleakClient(dev, disconnected_callback=on_disc)
                await client.connect()
                await client.start_notify(CHAR_TELEM_UUID, lambda _s, p: parse_telemetry(p))
                raw = await client.read_gatt_char(CHAR_TELEM_UUID)
                parse_telemetry(raw)
                with state_lock:
                    app_state["connected"] = True
                    app_state["status"] = f"Connecte a {dev.name} [{dev.address}]"

            elif kind == "disconnect":
                if client and client.is_connected:
                    await client.disconnect()
                with state_lock:
                    app_state["connected"] = False
                    app_state["status"] = "Deconnecte."

            elif kind == "sync_time":
                if client and client.is_connected:
                    now = datetime.now()
                    payload = bytes([now.hour, now.minute, now.second, now.day, now.month, 2])
                    await client.write_gatt_char(CHAR_TIME_UUID, payload, response=False)
                    set_status(f"Heure synchronisee ({now.strftime('%H:%M:%S')})")

            elif kind == "cmd":
                if client and client.is_connected:
                    payload = bytes(action["bytes"])
                    await client.write_gatt_char(CHAR_CMD_UUID, payload, response=False)
                    raw = await client.read_gatt_char(CHAR_TELEM_UUID)
                    parse_telemetry(raw)
                    set_status(action.get("msg", "Commande envoyee."))

            elif kind == "ota":
                with state_lock:
                    app_state["ota_running"] = True
                    app_state["ota_progress"] = 0
                if client and client.is_connected:
                    set_status("Passage de la montre en STM_OTA...")
                    await client.write_gatt_char(CHAR_CMD_UUID, bytes([0x04]), response=False)
                    await asyncio.sleep(1.5)
                    if client.is_connected:
                        await client.disconnect()

                set_status("Recherche de 'STM_OTA'...")
                ota_dev = await BleakScanner.find_device_by_filter(
                    lambda d, adv: d.name and "stm_ota" in d.name.lower(),
                    timeout=15.0,
                )
                if not ota_dev:
                    set_status("STM_OTA introuvable. Recommence ou maintiens S1 7s.")
                    with state_lock:
                        app_state["ota_running"] = False
                    continue

                if not DEFAULT_BIN.exists():
                    set_status(f"Binaire introuvable: {DEFAULT_BIN}")
                    with state_lock:
                        app_state["ota_running"] = False
                    continue

                data = DEFAULT_BIN.read_bytes()
                if len(data) % 8 != 0:
                    data += b"\xFF" * (8 - (len(data) % 8))

                reboot_ev = asyncio.Event()
                async with BleakClient(ota_dev) as ota_client:
                    await ota_client.start_notify(OTA_CONF_UUID, lambda _s, p: reboot_ev.set() if p and p[0] == 1 else None)
                    await ota_client.write_gatt_char(OTA_BASE_ADDR_UUID, bytes([0x02, 0x00, 0x70, 0x00]), response=False)
                    await asyncio.sleep(0.2)
                    mtu = getattr(ota_client, "mtu_size", 23) or 23
                    chunk_sz = max(20, min(mtu - 3, 240))
                    sent = 0
                    for i in range(0, len(data), chunk_sz):
                        await ota_client.write_gatt_char(OTA_RAW_DATA_UUID, data[i : i + chunk_sz], response=False)
                        sent += len(data[i : i + chunk_sz])
                        pct = (sent * 100) // len(data)
                        with state_lock:
                            app_state["ota_progress"] = pct
                            app_state["status"] = f"Flashage OTA: {pct}% ({sent}/{len(data)} o)"
                        await asyncio.sleep(0.035)
                    await asyncio.sleep(0.3)
                    await ota_client.write_gatt_char(OTA_BASE_ADDR_UUID, bytes([0x07, 0, 0, 0]), response=False)
                    try:
                        await asyncio.wait_for(reboot_ev.wait(), timeout=5.0)
                    except asyncio.TimeoutError:
                        pass
                with state_lock:
                    app_state["ota_running"] = False
                    app_state["ota_progress"] = 100
                    app_state["connected"] = False
                    app_state["status"] = "OTA termine ! La montre redemarre..."

        except Exception as e:
            with state_lock:
                app_state["ota_running"] = False
                app_state["status"] = f"Erreur BLE: {e}"


HTML_PAGE = """<!doctype html>
<html lang="fr">
<head>
<meta charset="utf-8">
<title>SmileWatch Studio</title>
<style>
  body { font-family: system-ui, -apple-system, sans-serif; background: #0f172a; color: #e2e8f0; margin: 0; padding: 24px; }
  .wrap { max-width: 960px; margin: 0 auto; }
  .top { display: flex; flex-wrap: wrap; gap: 12px; align-items: center; justify-content: space-between; margin-bottom: 20px; }
  .badge { padding: 6px 12px; border-radius: 999px; font-weight: 600; font-size: 14px; background: #334155; }
  .badge.on { background: #166534; color: #bbf7d0; }
  button { background: #2563eb; color: #fff; border: 0; padding: 9px 14px; border-radius: 8px; cursor: pointer; font-weight: 600; }
  button:hover { background: #1d4ed8; }
  button.sec { background: #334155; }
  button.warn { background: #b45309; }
  .grid { display: grid; grid-template-columns: repeat(auto-fit, minmax(200px, 1fr)); gap: 14px; margin-bottom: 18px; }
  .card { background: #1e293b; border: 1px solid #334155; border-radius: 12px; padding: 16px; }
  .lbl { font-size: 12px; text-transform: uppercase; color: #94a3b8; letter-spacing: .05em; }
  .val { font-size: 28px; font-weight: 700; margin-top: 6px; }
  .sub { font-size: 13px; color: #94a3b8; margin-top: 4px; }
  .pills { display: flex; flex-wrap: wrap; gap: 8px; margin-top: 10px; }
  .pill { padding: 5px 10px; border-radius: 6px; font-size: 12px; font-weight: 600; background: #7f1d1d; color: #fecaca; }
  .pill.ok { background: #14532d; color: #bbf7d0; }
  .cfg-grid { display: grid; grid-template-columns: repeat(auto-fit, minmax(170px, 1fr)); gap: 10px; margin-top: 12px; }
  .tgl { display: flex; justify-content: space-between; align-items: center; background: #0f172a; padding: 10px 12px; border-radius: 8px; cursor: pointer; border: 1px solid #334155; }
  .tgl.on { border-color: #22c55e; }
  .dot { width: 12px; height: 12px; border-radius: 50%; background: #475569; }
  .tgl.on .dot { background: #22c55e; }
  .status { background: #1e293b; border-left: 4px solid #3b82f6; padding: 10px 14px; border-radius: 6px; margin-bottom: 18px; font-size: 14px; }
  progress { width: 100%; height: 14px; margin-top: 8px; }
</style>
</head>
<body>
<div class="wrap">
  <div class="top">
    <div>
      <h1 style="margin:0;font-size:24px;">SmileWatch Studio</h1>
      <div style="font-size:13px;color:#94a3b8;">Gestion en direct Bluetooth LE + Mise a jour OTA</div>
    </div>
    <div style="display:flex;gap:8px;flex-wrap:wrap;align-items:center;">
      <span id="conn" class="badge">Deconnecte</span>
      <button onclick="post('/api/connect')">Connecter</button>
      <button class="sec" onclick="post('/api/sync_time')">Sync Heure PC</button>
      <button class="warn" onclick="post('/api/ota')">Flasher OTA (.bin)</button>
    </div>
  </div>

  <div class="status" id="status">Initialisation...</div>
  <div id="otaBox" style="display:none;margin-bottom:16px;" class="card">
    <div class="lbl">Progression Mise a jour OTA</div>
    <progress id="otaProg" max="100" value="0"></progress>
  </div>

  <div class="grid">
    <div class="card"><div class="lbl">Pas</div><div class="val" id="steps">0</div><div class="sub"><button class="sec" style="padding:4px 8px;font-size:12px;" onclick="cmd([5],'Pas remis a zero')">Reset Pas</button></div></div>
    <div class="card"><div class="lbl">Batterie</div><div class="val" id="bat">0%</div><div class="sub" id="batmv">0 mV</div></div>
    <div class="card"><div class="lbl">Cardio / SpO2</div><div class="val" id="hr">0 BPM</div><div class="sub" id="spo2">SpO2: 0%</div></div>
    <div class="card"><div class="lbl">Temp / Lumiere</div><div class="val" id="temp">0.0 C</div><div class="sub" id="lux">0 lux</div></div>
    <div class="card"><div class="lbl">Montre</div><div class="val" id="wtime">--:--:--</div><div class="sub" id="wscr">Ecran 1</div></div>
  </div>

  <div class="card" style="margin-bottom:16px;">
    <div class="lbl">Capteurs Hardware</div>
    <div class="pills" id="hw"></div>
  </div>

  <div class="card" style="margin-bottom:16px;">
    <div class="lbl">Configuration - sauvegarde Flash automatique</div>
    <div class="cfg-grid" id="cfgs"></div>
  </div>

  <div class="card" style="margin-bottom:16px;">
    <div style="display:flex;justify-content:space-between;align-items:center;flex-wrap:wrap;gap:8px;">
      <div>
        <div class="lbl">Ordre des 19 Sports (Defilement Montre) & Raccourci S2 Long</div>
        <div class="sub">Mets tes sports favoris en premier pour y acceder en 1 clic sur la montre.</div>
      </div>
      <div style="display:flex;gap:8px;flex-wrap:wrap;">
        <button class="sec" id="s2ModeBtn" onclick="toggleS2Mode()">S1 Long Accueil: Chrono</button>
        <button onclick="syncSports()">Envoyer l'ordre a la montre</button>
      </div>
    </div>
    <div class="cfg-grid" id="sportsList" style="grid-template-columns:repeat(auto-fit,minmax(220px,1fr));margin-top:12px;"></div>
  </div>

  <div class="card">
    <div class="lbl">Navigation 6 Ecrans & Actions Rapides</div>
    <div class="pills" style="margin-top:10px;">
      <button class="sec" onclick="cmd([3, 0], '1. Accueil')">1. Accueil</button>
      <button class="sec" onclick="cmd([3, 1], '2. Sante')">2. Sante</button>
      <button class="sec" onclick="cmd([3, 2], '3. Sport')">3. Sport</button>
      <button class="sec" onclick="cmd([3, 3], '4. Temps')">4. Temps</button>
      <button class="sec" onclick="cmd([3, 4], '5. Outils')">5. Outils</button>
      <button class="sec" onclick="cmd([3, 5], '6. Reglages')">6. Reglages</button>
      <button class="sec" onclick="cmd([2, 50], 'Vibration Start/Stop (50 ms)')">Test Vibreur (50 ms)</button>
      <button class="sec" onclick="cmd([2, 140], 'Vibration Notification (140 ms)')">Test Notif (140 ms)</button>
      <button class="warn" onclick="cmd([4], 'Passage en mode STM_OTA...')">Rebooter en STM_OTA</button>
    </div>
  </div>
</div>
<script>
const SCREENS = ["1. Accueil","2. Sante","3. Sport","4. Temps","5. Outils","6. Reglages"];
const SPORT_NAMES = [
  "Muscu","Course","Nage 25m","Velo","HIIT","Rando","Tennis","Boxe","Rameur","Yoga",
  "Corde","Grimpe","Marche","Trail","Gainage","Padel","Golf","Ski","Collectif"
];
const CFG_LABELS = [
  ["nu", "Mode Nuit", 3], ["auto_bright", "Luminosite Auto", 7],
  ["ag", "Pause Aiguilles", 4], ["nv", "Nav. Poignet", 0],
  ["dx", "Reveil Doux", 2], ["sd", "Alerte Sedentarite", 5],
  ["so", "Chute SOS", 1], ["cinema", "Mode Cinema", 6]
];
let lastCfgMask = 0;
let s2LongSport = false;
let sportOrder = JSON.parse(localStorage.getItem("sw_sport_order") || "null");
if (!Array.isArray(sportOrder) || sportOrder.length !== 19) {
  sportOrder = Array.from({length: 19}, (_, i) => i);
}

function saveLocalSports() {
  localStorage.setItem("sw_sport_order", JSON.stringify(sportOrder));
  renderSports();
}
function moveSport(pos, dir) {
  const np = pos + dir;
  if (np < 0 || np >= 19) return;
  const tmp = sportOrder[pos]; sportOrder[pos] = sportOrder[np]; sportOrder[np] = tmp;
  saveLocalSports();
}
function pinSport(pos) {
  const sp = sportOrder.splice(pos, 1)[0];
  sportOrder.unshift(sp);
  saveLocalSports();
}
function syncSports() {
  cmd([6, ...sportOrder], "Ordre des 19 sports sauvegarde en Flash !");
}
function toggleS2Mode() {
  const next = s2LongSport ? 0 : 1;
  cmd([7, next], next ? "S2 Long Accueil -> Sport Favori #1" : "S2 Long Accueil -> Chronometre");
}
function renderSports() {
  document.getElementById("sportsList").innerHTML = sportOrder.map((sp, idx) => `
    <div style="display:flex;justify-content:space-between;align-items:center;background:#0f172a;padding:7px 10px;border-radius:8px;border:1px solid ${idx===0?'#3b82f6':'#334155'};">
      <span style="font-size:13px;font-weight:${idx<3?'700':'500'};">#${idx+1} ${SPORT_NAMES[sp]}</span>
      <span style="display:flex;gap:4px;">
        <button class="sec" style="padding:3px 6px;font-size:11px;" title="Mettre #1" onclick="pinSport(${idx})">★</button>
        <button class="sec" style="padding:3px 6px;font-size:11px;" onclick="moveSport(${idx},-1)">↑</button>
        <button class="sec" style="padding:3px 6px;font-size:11px;" onclick="moveSport(${idx},1)">↓</button>
        <button style="padding:3px 7px;font-size:11px;" title="Lancer sur la montre" onclick="cmd([8,${sp}],'Sport lance: ${SPORT_NAMES[sp]}')">▶</button>
      </span>
    </div>`).join("");
}

async function post(url, body={}) {
  await fetch(url, {method:"POST", headers:{"Content-Type":"application/json","X-SW-Token":"__CSRF_TOKEN__"}, body:JSON.stringify(body)});
  refresh();
}
function cmd(bytes, msg) { post("/api/cmd", {bytes, msg}); }
function toggleCfg(bit) {
  const next = lastCfgMask ^ (1 << bit);
  cmd([1, next], "Config mise a jour");
}
async function refresh() {
  try {
    const r = await fetch("/api/state");
    const s = await r.json();
    const t = s.telemetry;
    document.getElementById("conn").textContent = s.connected ? "Connecte" : "Deconnecte";
    document.getElementById("conn").className = "badge" + (s.connected ? " on" : "");
    document.getElementById("status").textContent = s.status;
    document.getElementById("otaBox").style.display = s.ota_running ? "block" : "none";
    document.getElementById("otaProg").value = s.ota_progress;
    document.getElementById("steps").textContent = t.steps;
    document.getElementById("bat").textContent = t.battery_pct + "%";
    document.getElementById("batmv").textContent = t.battery_mv + " mV";
    document.getElementById("hr").textContent = t.hr_bpm + " BPM";
    document.getElementById("spo2").textContent = "SpO2: " + t.spo2 + "%";
    document.getElementById("temp").textContent = t.temp_c + " C";
    document.getElementById("lux").textContent = t.lux + " lux";
    document.getElementById("wtime").textContent = t.time;
    document.getElementById("wscr").textContent = SCREENS[t.screen] || ("Ecran " + t.screen);
    s2LongSport = !!t.s2_long_sport;
    document.getElementById("s2ModeBtn").textContent = "S1 Long Accueil: " + (s2LongSport ? ("Sport #1 (" + SPORT_NAMES[sportOrder[0]] + ")") : "Chrono");

    const hwMap = [["imu","IMU"],["als","ALS"],["drv","DRV2605L"],["flash","FLASH"],["temp","TMP117"],["hr","MAX30101"]];
    document.getElementById("hw").innerHTML = hwMap.map(([k,lbl]) =>
      `<span class="pill ${t.hw[k]?'ok':''}">${lbl}: ${t.hw[k]?'OK':'ABS'}</span>`).join("");

    let mask = 0;
    CFG_LABELS.forEach(([k,_,bit]) => { if (t.cfg[k]) mask |= (1<<bit); });
    lastCfgMask = mask;
    document.getElementById("cfgs").innerHTML = CFG_LABELS.map(([k,lbl,bit]) =>
      `<div class="tgl ${t.cfg[k]?'on':''}" onclick="toggleCfg(${bit})"><span>${lbl}</span><span class="dot"></span></div>`).join("");
  } catch(e) {}
}
setInterval(refresh, 700);
renderSports();
refresh();
</script>
</body>
</html>"""


class Handler(BaseHTTPRequestHandler):
    def log_message(self, fmt, *args):
        pass

    def _send_json(self, code, payload):
        body = json.dumps(payload).encode("utf-8")
        self.send_response(code)
        self.send_header("Content-Type", "application/json")
        self.send_header("X-Content-Type-Options", "nosniff")
        self.end_headers()
        self.wfile.write(body)

    def do_GET(self):
        if self.path == "/api/state":
            with state_lock:
                snapshot = dict(app_state)
            self._send_json(200, snapshot)
        else:
            body = HTML_PAGE.replace("__CSRF_TOKEN__", CSRF_TOKEN).encode("utf-8")
            self.send_response(200)
            self.send_header("Content-Type", "text/html; charset=utf-8")
            self.send_header("X-Content-Type-Options", "nosniff")
            self.end_headers()
            self.wfile.write(body)

    def do_POST(self):
        origin = self.headers.get("Origin")
        if origin and origin != ALLOWED_ORIGIN:
            self._send_json(403, {"ok": False, "error": "invalid origin"})
            return
        if self.headers.get("Host") != ALLOWED_HOST:
            self._send_json(403, {"ok": False, "error": "invalid host"})
            return
        token = self.headers.get("X-SW-Token", "")
        if not secrets.compare_digest(token, CSRF_TOKEN):
            self._send_json(403, {"ok": False, "error": "invalid token"})
            return
        ctype = self.headers.get("Content-Type", "").split(";", 1)[0].strip().lower()
        if ctype != "application/json":
            self._send_json(415, {"ok": False, "error": "expected application/json"})
            return
        try:
            length = int(self.headers.get("Content-Length", "0"))
        except ValueError:
            self._send_json(400, {"ok": False, "error": "invalid content-length"})
            return
        if length < 0 or length > MAX_POST_BYTES:
            self._send_json(413, {"ok": False, "error": "payload too large"})
            return
        raw = self.rfile.read(length) if length else b"{}"
        try:
            data = json.loads(raw.decode("utf-8") or "{}")
        except Exception:
            self._send_json(400, {"ok": False, "error": "invalid json"})
            return
        if not isinstance(data, dict):
            self._send_json(400, {"ok": False, "error": "expected json object"})
            return
        if self.path == "/api/connect":
            ble_loop.call_soon_threadsafe(cmd_queue.put_nowait, {"action": "connect"})
        elif self.path == "/api/sync_time":
            ble_loop.call_soon_threadsafe(cmd_queue.put_nowait, {"action": "sync_time"})
        elif self.path == "/api/cmd":
            ble_loop.call_soon_threadsafe(cmd_queue.put_nowait, {"action": "cmd", **data})
        elif self.path == "/api/ota":
            ble_loop.call_soon_threadsafe(cmd_queue.put_nowait, {"action": "ota"})
        else:
            self._send_json(404, {"ok": False, "error": "not found"})
            return
        self._send_json(200, {"ok": True})


def start_ble_thread():
    global ble_loop
    ble_loop = asyncio.new_event_loop()
    asyncio.set_event_loop(ble_loop)
    ble_loop.run_until_complete(ble_worker())


def main():
    t = threading.Thread(target=start_ble_thread, daemon=True)
    t.start()
    srv = ThreadingHTTPServer(("127.0.0.1", 8765), Handler)
    url = "http://127.0.0.1:8765"
    print(f"SmileWatch Studio lance sur {url}")
    if "--no-browser" not in sys.argv:
        webbrowser.open(url)
    try:
        srv.serve_forever()
    except KeyboardInterrupt:
        pass


if __name__ == "__main__":
    main()
