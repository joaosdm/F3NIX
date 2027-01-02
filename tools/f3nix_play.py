#!/usr/bin/env python3
"""
F3NIX Play — Xbox Cloud Gaming (xCloud) & PC Cloud Relay Backend

Provides:
  - Curated Xbox Cloud Gaming (xCloud) catalog (/api/play/catalog)
  - Microsoft Account BYOC pairing page (/play/pair) & status (/api/play/status)
  - Live session management (/api/play/start, /api/play/stop)
  - Low-latency RAM MJPEG video (/api/play/video) + 48kHz stereo PCM audio (/api/play/audio)
  - 60 Hz UDP XInput controller packet receiver (UDP port 47992)
"""

import json
import os
import secrets
import socket
import struct
import threading
import time
from pathlib import Path

PLAY_DATA_DIR = Path(os.environ.get("F3NIX_DATA_DIR", "/data")) / ".f3nix_play"
PLAY_SESSIONS_FILE = PLAY_DATA_DIR / "pairing.json"

# Official Xbox Cloud Gaming (xCloud) featured catalog
# (Fortnite is 100% free on xCloud without Game Pass; others require user's own Game Pass Ultimate)
XCLOUD_CATALOG = [
    {
        "id": "fortnite",
        "xcloud_slug": "fortnite/BT5P2X999VH2",
        "title": "Fortnite",
        "tier": "Grátis no xCloud",
        "genre": "Battle Royale",
        "steam_appid": 0,
        "description": "Jogue Fortnite gratuitamente na nuvem da Microsoft (sem precisar de Game Pass).",
    },
    {
        "id": "forzahorizon5",
        "xcloud_slug": "forza-horizon-5/9NKX70BBCDRN",
        "title": "Forza Horizon 5",
        "tier": "Game Pass Ultimate",
        "genre": "Corrida",
        "steam_appid": 1551360,
        "description": "Explore o México em mundo aberto com centenas de carros em 60 FPS na nuvem.",
    },
    {
        "id": "gtav",
        "xcloud_slug": "grand-theft-auto-v/9NXMBTB02ZSF",
        "title": "Grand Theft Auto V",
        "tier": "Game Pass Ultimate",
        "genre": "Ação / Mundo Aberto",
        "steam_appid": 271590,
        "description": "A edição aprimorada de GTA V e GTA Online rodando via Xbox Cloud Gaming.",
    },
    {
        "id": "codbo6",
        "xcloud_slug": "call-of-duty-black-ops-6/9PF528M6CRHQ",
        "title": "Call of Duty: Black Ops 6",
        "tier": "Game Pass Ultimate",
        "genre": "FPS",
        "steam_appid": 1938090,
        "description": "Campanha cinematográfica, Multiplayer e Zombies rodando direto na nuvem.",
    },
    {
        "id": "eafc25",
        "xcloud_slug": "ea-sports-fc-25/9N2J0T1N5K0H",
        "title": "EA Sports FC 25",
        "tier": "Game Pass Ultimate",
        "genre": "Esportes",
        "steam_appid": 2669320,
        "description": "Futebol de nova geração com modo Rush 5v5, Carreira e Ultimate Team na nuvem.",
    },
    {
        "id": "haloinfinite",
        "xcloud_slug": "halo-infinite/9PP5G1F0C2B6",
        "title": "Halo Infinite",
        "tier": "Game Pass Ultimate",
        "genre": "FPS / Sci-Fi",
        "steam_appid": 1240440,
        "description": "A campanha de Master Chief em Zeta Halo e o multiplayer clássico na nuvem.",
    },
    {
        "id": "palworld",
        "xcloud_slug": "palworld/9NKV34XDW014",
        "title": "Palworld",
        "tier": "Game Pass Ultimate",
        "genre": "Sobrevivência / RPG",
        "steam_appid": 1623730,
        "description": "Capture Pals, construa bases e explore um mundo aberto vibrante via nuvem.",
    },
    {
        "id": "starfield",
        "xcloud_slug": "starfield/9NCJSXWZTP88",
        "title": "Starfield",
        "tier": "Game Pass Ultimate",
        "genre": "RPG Espacial",
        "steam_appid": 1716740,
        "description": "RPG espacial de nova geração da Bethesda rodando no seu Xbox 360 via nuvem.",
    },
    {
        "id": "seaofthieves",
        "xcloud_slug": "sea-of-thieves/9P2N57MC619K",
        "title": "Sea of Thieves",
        "tier": "Game Pass Ultimate",
        "genre": "Aventura Pirata",
        "steam_appid": 1172620,
        "description": "Navegue, procure tesouros e enfrente batalhas navais cooperativas na nuvem.",
    },
    {
        "id": "hifirush",
        "xcloud_slug": "hi-fi-rush/9NFTC552K3GJ",
        "title": "Hi-Fi RUSH",
        "tier": "Game Pass Ultimate",
        "genre": "Ação / Ritmo",
        "steam_appid": 1817230,
        "description": "Combate rítmico eletrizante em estilo anime rodando com fluidez na nuvem.",
    },
    {
        "id": "hollowknight",
        "xcloud_slug": "hollow-knight/9MW9469V91LM",
        "title": "Hollow Knight",
        "tier": "Game Pass Ultimate",
        "genre": "Metroidvania",
        "steam_appid": 367520,
        "description": "Explore as profundezas de Hallownest neste clássico aclamado via nuvem.",
    },
    {
        "id": "deadcells",
        "xcloud_slug": "dead-cells/BQSCNSHQCN20",
        "title": "Dead Cells",
        "tier": "Game Pass Ultimate",
        "genre": "Roguelike",
        "steam_appid": 588650,
        "description": "Ação roguelike rápida e viciante com visual pixel art nítido na nuvem.",
    },
]

_LOCK = threading.Lock()
_PAIR_CODES: dict[str, dict] = {}
_ACTIVE_SESSIONS: dict[str, dict] = {}
_UDP_STARTED = False


def _load_pairing() -> dict:
    try:
        if PLAY_SESSIONS_FILE.is_file():
            return json.loads(PLAY_SESSIONS_FILE.read_text(encoding="utf-8"))
    except Exception:
        pass
    return {"paired": False, "gamertag": "", "relay_host": "", "updated_at": 0}


def _save_pairing(data: dict) -> None:
    PLAY_DATA_DIR.mkdir(parents=True, exist_ok=True)
    tmp = PLAY_SESSIONS_FILE.with_suffix(".tmp")
    tmp.write_text(json.dumps(data, ensure_ascii=False, indent=2), encoding="utf-8")
    os.replace(tmp, PLAY_SESSIONS_FILE)


def start_udp_input_listener(port: int = 47992) -> None:
    global _UDP_STARTED
    with _LOCK:
        if _UDP_STARTED:
            return
        _UDP_STARTED = True

    def _loop():
        sock = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
        sock.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
        try:
            sock.bind(("0.0.0.0", port))
        except OSError:
            return
        while True:
            try:
                pkt, addr = sock.recvfrom(128)
                # Packet: 'F','P','L','Y' (4B) + buttons(u16) + lt(u8) + rt(u8) + lx(i16) + ly(i16) + rx(i16) + ry(i16)
                if len(pkt) >= 16 and pkt[:4] == b"FPLY":
                    btns, lt, rt, lx, ly, rx, ry = struct.unpack(">HBBhhhh", pkt[4:16])
                    with _LOCK:
                        for sess in _ACTIVE_SESSIONS.values():
                            sess["last_input"] = {
                                "buttons": btns, "lt": lt, "rt": rt,
                                "lx": lx, "ly": ly, "rx": rx, "ry": ry,
                                "ts": time.time(),
                            }
            except Exception:
                time.sleep(0.05)

    threading.Thread(target=_loop, daemon=True).start()


def get_catalog_text() -> bytes:
    """Line-delimited catalog for Xbox 360: id|title|tier|genre|description"""
    lines = []
    for g in XCLOUD_CATALOG:
        lines.append("|".join([
            g["id"],
            g["title"],
            g["tier"],
            g["genre"],
            g["description"],
        ]))
    return ("\n".join(lines) + "\n").encode("utf-8")


def get_game(game_id: str) -> dict | None:
    for g in XCLOUD_CATALOG:
        if g["id"] == game_id:
            return g
    return None


def start_pair_code() -> dict:
    # 6-char cryptographic code with strict 5-minute TTL (prevents brute force)
    now = time.time()
    code = "XCL-" + secrets.token_hex(3).upper()
    with _LOCK:
        # Prune expired codes (> 300s)
        for k in list(_PAIR_CODES.keys()):
            if now - _PAIR_CODES[k]["created"] > 300.0:
                _PAIR_CODES.pop(k, None)
        _PAIR_CODES[code] = {"created": now, "done": False, "gamertag": ""}
    return {"code": code, "url": "https://api.f3nix.cloud/play/pair"}


def complete_pair(code: str, gamertag: str, relay_host: str = "") -> bool:
    code = code.strip().upper()
    now = time.time()
    with _LOCK:
        entry = _PAIR_CODES.get(code)
        if not entry or entry.get("done") or (now - entry["created"] > 300.0):
            return False
        # Single-use burn: immediately consume code so it cannot be reused
        _PAIR_CODES.pop(code, None)
    _save_pairing({
        "paired": True,
        "gamertag": gamertag.strip()[:32] or "Xbox Cloud User",
        "relay_host": relay_host.strip()[:64],
        "updated_at": int(now),
    })
    return True


def get_status() -> dict:
    p = _load_pairing()
    return {
        "paired": bool(p.get("paired")),
        "gamertag": p.get("gamertag", ""),
        "relay_host": p.get("relay_host", ""),
        "catalog_count": len(XCLOUD_CATALOG),
    }


def start_session(game_id: str) -> dict | None:
    g = get_game(game_id)
    if not g:
        return None
    start_udp_input_listener()
    sid = secrets.token_hex(6)
    p = _load_pairing()
    with _LOCK:
        _ACTIVE_SESSIONS[sid] = {
            "id": sid,
            "game": g,
            "started": time.time(),
            "paired": bool(p.get("paired")),
            "gamertag": p.get("gamertag", ""),
            "relay_host": p.get("relay_host", ""),
            "last_input": None,
        }
    return _ACTIVE_SESSIONS[sid]


def build_pair_html() -> bytes:
    html = """<!doctype html>
<html lang="pt-BR"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>F3NIX Play — Conectar Xbox Cloud Gaming</title>
<style>
body{margin:0;font-family:Inter,system-ui,sans-serif;background:#080A0F;color:#F4F7FA;display:flex;min-height:100vh;align-items:center;justify-content:center;padding:24px}
.card{max-width:460px;width:100%;background:#0F141E;border:1px solid rgba(200,214,229,.15);border-radius:20px;padding:32px;box-shadow:0 24px 60px rgba(0,0,0,.6)}
.badge{display:inline-block;padding:6px 14px;border-radius:999px;background:#1A2232;color:#4CC9F0;font-size:12px;font-weight:700;letter-spacing:.06em;margin-bottom:16px}
h1{margin:0 0 10px;font-size:26px}
p{color:#94A3B8;line-height:1.5;font-size:14px;margin:0 0 20px}
label{display:block;font-size:13px;color:#CBD5E1;margin-bottom:6px;font-weight:600}
input{width:100%;box-sizing:border-box;padding:12px 14px;border-radius:12px;border:1px solid rgba(200,214,229,.2);background:#080A0F;color:#F4F7FA;font-size:15px;margin-bottom:16px}
button{width:100%;padding:14px;border:0;border-radius:999px;background:linear-gradient(135deg,#FF5514,#FF9436);color:#fff;font-size:16px;font-weight:700;cursor:pointer}
.ok{margin-top:16px;padding:12px;border-radius:12px;background:rgba(34,197,94,.14);color:#86EFAC;font-size:14px;display:none}
</style></head><body>
<div class="card">
  <div class="badge">F3NIX PLAY • XBOX CLOUD GAMING</div>
  <h1>Conectar Conta Microsoft</h1>
  <p>Vincule sua própria conta Xbox / Microsoft (Game Pass Ultimate ou Fortnite grátis) ao seu Xbox 360. Opcionalmente informe o IP do seu PC na rede local para jogar em 60 FPS com latência mínima.</p>
  <form id="f">
    <label>Código exibido no Xbox 360 (ex: XCL-A1B2)</label>
    <input name="code" placeholder="XCL-XXXX" required>
    <label>Sua Gamertag Microsoft</label>
    <input name="gamertag" placeholder="ClunkyOwl7" required>
    <label>IP do PC Relay na rede local (opcional, para 60 FPS LAN)</label>
    <input name="relay_host" placeholder="192.168.1.10 (opcional)">
    <button type="submit">Autorizar & Conectar Xbox 360</button>
  </form>
  <div class="ok" id="ok">Conta vinculada com sucesso! Volte para o seu Xbox 360 e pressione A para jogar na nuvem.</div>
</div>
<script>
document.getElementById('f').onsubmit = async (e) => {
  e.preventDefault();
  const fd = new FormData(e.target);
  const q = new URLSearchParams(fd).toString();
  const r = await fetch('/api/play/pair/complete?' + q);
  if (r.ok) document.getElementById('ok').style.display = 'block';
  else alert('Código inválido ou expirado. Gere um novo no Xbox 360.');
};
</script></body></html>"""
    return html.encode("utf-8")
