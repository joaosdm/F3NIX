#!/usr/bin/env python3
"""
F3NIX Cloud Bridge — Cross-Platform Server (Windows, Linux, VPS, rclone/gclone mount)
Zero external dependencies (Python 3 standard library only).

Allows an Xbox 360 running F3NIX to browse cloud folders (Google Drive, OneDrive,
rclone/gclone mounts, or local libraries), stream-download games/ROMs/covers directly
to Hdd1:/Usb0:, and upload save backups — without TLS 1.3 or OAuth overhead on the 360.

Usage:
  FENIX_CLOUD_TOKEN=your_secret_token python3 tools/f3nix_cloud_bridge.py --root /path/to/cloud_folder --port 8080
"""

import argparse
import datetime
import hmac
import json
import os
import re
import shutil
import threading
import time
import urllib.parse
import urllib.request
import zlib
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path

ROOT_DIR = Path(".").resolve()
AUTH_TOKEN = ""
GITHUB_REPO = "joaosdm/F3NIX"
PUBLIC_READONLY = False
PUBLIC_DOWNLOAD_DIRS = ("store", "covers", "backdrops", "titleupdates")

_AUTH_LOCK = threading.Lock()
_AUTH_FAILURES: dict[str, list[float]] = {}
_AUTH_BANS: dict[str, float] = {}
_RATE_HITS: dict[str, list[float]] = {}
_UPSTREAM_HITS: dict[str, list[float]] = {}
MAX_AUTH_FAILURES = 10
AUTH_WINDOW_SECONDS = 600
AUTH_BAN_SECONDS = 900
MAX_REQ_PER_MIN = 300
MAX_UPSTREAM_PER_MIN = 120
MAX_CACHED_COVERS = 5000


def _allow_rate(bucket: dict[str, list[float]], client_ip: str, limit: int, window: float = 60.0) -> bool:
    if client_ip in ("127.0.0.1", "::1", ""):
        return True
    now = time.monotonic()
    with _AUTH_LOCK:
        hits = [t for t in bucket.get(client_ip, []) if now - t < window]
        if len(hits) >= limit:
            bucket[client_ip] = hits
            return False
        hits.append(now)
        bucket[client_ip] = hits
        return True


def _file_crc32_hex(path: Path) -> str:
    crc = 0
    with path.open("rb") as f:
        while True:
            chunk = f.read(65536)
            if not chunk:
                break
            crc = zlib.crc32(chunk, crc)
    return f"{crc & 0xFFFFFFFF:08X}"


def fetch_latest_release_info() -> dict | None:
    """Returns {'version': str, 'size': int, 'crc32': str, 'notes': str, 'local_file': Path|None, 'download_url': str}."""
    local_dir = ROOT_DIR / ".f3nix_update"
    local_manifest = local_dir / "update.txt"
    local_xex = local_dir / "F3NIX.xex"
    if local_manifest.is_file() and local_xex.is_file():
        info = {"version": "", "size": local_xex.stat().st_size, "crc32": "", "notes": "", "local_file": local_xex, "download_url": ""}
        for line in local_manifest.read_text(encoding="utf-8", errors="ignore").splitlines():
            if "=" in line:
                k, v = line.split("=", 1)
                k, v = k.strip().lower(), v.strip()
                if k == "version":
                    info["version"] = v.lstrip("vV")
                elif k == "notes":
                    info["notes"] = v
                elif k == "crc32":
                    info["crc32"] = v.upper()
        if not info["crc32"]:
            info["crc32"] = _file_crc32_hex(local_xex)
        if info["version"]:
            return info

    if not GITHUB_REPO:
        return None
    try:
        req = urllib.request.Request(
            f"https://api.github.com/repos/{GITHUB_REPO}/releases/latest",
            headers={"User-Agent": "F3NIX-Updater/1.0", "Accept": "application/vnd.github+json"},
        )
        with urllib.request.urlopen(req, timeout=8) as resp:
            data = json.loads(resp.read().decode("utf-8"))
        version = str(data.get("tag_name", "")).lstrip("vV")
        notes = str(data.get("name") or data.get("body") or "New F3NIX release").splitlines()[0][:120]
        for asset in data.get("assets", []):
            if str(asset.get("name", "")).lower() == "f3nix.xex":
                return {
                    "version": version,
                    "size": int(asset.get("size", 0)),
                    "notes": notes,
                    "local_file": None,
                    "download_url": str(asset.get("browser_download_url", "")),
                }
    except Exception:
        return None
    return None


def fetch_cover_from_xboxunity(title_id: str, dest: Path) -> bool:
    """Downloads an Xbox 360 cover from XboxUnity and caches it at dest."""
    tid = title_id.upper()
    try:
        covers_dir = dest.parent
        if covers_dir.is_dir() and sum(1 for _ in covers_dir.glob("*.jpg")) >= MAX_CACHED_COVERS:
            return False
        info_url = f"https://xboxunity.net/Resources/Lib/CoverInfo.php?titleid={tid}"
        req = urllib.request.Request(info_url, headers={"User-Agent": "F3NIX-CoverCache/1.0"})
        with urllib.request.urlopen(req, timeout=8) as resp:
            data = json.loads(resp.read().decode("utf-8", errors="ignore"))
        covers = data.get("Covers") or []
        if not covers:
            return False
        chosen = next((c for c in covers if str(c.get("Official", "0")) == "1"), covers[0])
        cover_id = str(chosen.get("CoverID", "")).strip()
        if not cover_id:
            return False

        img_url = f"https://assets.xboxunity.net/web/Covers/{tid}/{cover_id}/Cover.jpg"
        img_req = urllib.request.Request(img_url, headers={"User-Agent": "F3NIX-CoverCache/1.0"})
        with urllib.request.urlopen(img_req, timeout=15) as img_resp:
            img_bytes = img_resp.read()
        if len(img_bytes) < 1024 or not img_bytes.startswith(b"\xff\xd8"):
            return False

        dest.parent.mkdir(parents=True, exist_ok=True)
        tmp = dest.with_suffix(".jpg.tmp")
        tmp.write_bytes(img_bytes)
        os.replace(tmp, dest)
        return True
    except Exception:
        return False


def _save_jpeg(dest: Path, img_bytes: bytes, min_bytes: int = 8192) -> bool:
    if len(img_bytes) < min_bytes or not img_bytes.startswith(b"\xff\xd8"):
        return False
    dest.parent.mkdir(parents=True, exist_ok=True)
    tmp = dest.with_suffix(".jpg.tmp")
    tmp.write_bytes(img_bytes)
    os.replace(tmp, dest)
    return True


def _resolve_title_for_id(title_id: str, title_hint: str = "") -> str:
    tid = title_id.upper()
    meta_file = (ROOT_DIR / "Metadata" / f"{tid}.txt").resolve()
    title = ""
    meta_txt = fetch_metadata_from_xboxunity(tid, meta_file)
    if meta_txt:
        for line in meta_txt.splitlines():
            if line.startswith("title="):
                title = line[6:].strip()
                break
    if not title and title_hint:
        title = title_hint.strip()
        try:
            meta_file.parent.mkdir(parents=True, exist_ok=True)
            if not meta_file.is_file():
                meta_file.write_text(f"title={title}\nsynopsis=\n", encoding="utf-8")
        except Exception:
            pass
    return title


def _norm_tokens(text: str) -> list[str]:
    s = re.sub(r"[™®©'’:,.\-_/()]", " ", text.lower())
    s = re.sub(r"\bfortnite\s*s\d+\b", "fortnite", s)
    s = re.sub(r"\bgta\b", "grand theft auto", s)
    roman = {"ii": "2", "iii": "3", "iv": "4", "vi": "6", "vii": "7"}
    stop = {"the", "edition", "xbox", "360", "hd", "ptbr", "pt", "br", "dublado", "legendado", "scholarship"}
    toks = [roman.get(t, t) for t in s.split() if t and t not in stop]
    return toks


def _steam_find_appid(title: str) -> str:
    clean = re.sub(r"[™®©]", "", title)
    clean = re.sub(r"\s*\([^)]*\)", "", clean)
    clean = re.sub(r"[_\-]+", " ", clean)
    clean = re.sub(r"\b(PTBR|PT-BR|DUBLADO|LEGENDADO)\b", "", clean, flags=re.IGNORECASE)
    clean = re.sub(r"\bFortniteS\d+\b", "Fortnite", clean, flags=re.IGNORECASE)
    clean = re.sub(r"\bGTA\b", "Grand Theft Auto", clean, flags=re.IGNORECASE)
    clean = re.sub(r"\bCOD\b", "Call of Duty", clean, flags=re.IGNORECASE)
    clean = re.sub(r"\bCrysis(\d)\b", r"Crysis \1", clean, flags=re.IGNORECASE)
    clean = re.sub(r"\bMGSVGZ\b", "Metal Gear Solid V Ground Zeroes", clean, flags=re.IGNORECASE)
    clean = re.sub(r"\bOF\s+Dragon\s+Rising\b", "Operation Flashpoint Dragon Rising", clean, flags=re.IGNORECASE)
    clean = re.sub(r"\bSR\s+Gat\s+out\s+of\s+Hell\b", "Saints Row Gat out of Hell", clean, flags=re.IGNORECASE)
    clean = re.sub(r"\bDBZ\b", "Dragon Ball Z", clean, flags=re.IGNORECASE)
    clean = re.sub(r"\bNFS\b", "Need for Speed", clean, flags=re.IGNORECASE)
    if clean.lower() == "pro skater 5":
        clean = "Tony Hawk's Pro Skater 5"
    if clean.lower() in ("modern warfare 2", "modern warfare 3"):
        clean = "Call of Duty " + clean
    if "bomba patch" in clean.lower():
        clean = "Pro Evolution Soccer 2013"
    clean = " ".join(clean.split()).strip()
    if not clean:
        return ""
    q_toks = _norm_tokens(clean)
    q_set = set(q_toks)
    q_nums = {t for t in q_toks if t.isdigit()}
    if not q_set:
        return ""

    url = f"https://store.steampowered.com/api/storesearch/?term={urllib.parse.quote(clean)}&l=english&cc=US"
    try:
        req = urllib.request.Request(url, headers={"User-Agent": "F3NIX-ArtCache/1.0"})
        with urllib.request.urlopen(req, timeout=8) as resp:
            items = (json.loads(resp.read().decode("utf-8", errors="ignore")).get("items") or [])
    except Exception:
        return ""

    best_id = ""
    best_score = 0.0
    for item in items[:12]:
        name = str(item.get("name", ""))
        cand_id = str(item.get("id", "")).strip()
        if not cand_id.isdigit() or not name:
            continue
        c_toks = _norm_tokens(name)
        c_set = set(c_toks)
        c_nums = {t for t in c_toks if t.isdigit()}
        # Strict sequel number match (prevents Watch Dogs 1 -> Watch Dogs 2/Legion, COD 4 -> BO3, etc.)
        if q_nums != c_nums:
            continue
        extra = c_set - q_set
        missing = q_set - c_set
        overlap = len(q_set & c_set)
        if overlap == 0:
            continue
        score = (2.0 * overlap) / (len(q_set) + len(c_set))
        if extra and not missing and len(q_set) <= 3:
            score -= 0.25 * len(extra)
        if score > best_score:
            best_score = score
            best_id = cand_id

    return best_id if best_score >= 0.58 else ""


def _fetch_wikipedia_cover(title: str, dest: Path) -> bool:
    """Fallback cover fetcher via Wikipedia pageimages (pilicense=any) for console-exclusive titles."""
    try:
        q = urllib.parse.quote(title)
        url = f"https://en.wikipedia.org/w/api.php?action=query&titles={q}&prop=pageimages&pilicense=any&format=json&pithumbsize=800&redirects=1"
        req = urllib.request.Request(url, headers={"User-Agent": "F3NIX-ArtCache/2.0 (https://f3nix.cloud)"})
        with urllib.request.urlopen(req, timeout=8) as resp:
            data = json.loads(resp.read().decode("utf-8", errors="ignore"))
        for _, page in ((data.get("query") or {}).get("pages") or {}).items():
            src = (page.get("thumbnail") or {}).get("source", "")
            if src:
                img_req = urllib.request.Request(src, headers={"User-Agent": "F3NIX-ArtCache/2.0 (https://f3nix.cloud)"})
                with urllib.request.urlopen(img_req, timeout=10) as img_resp:
                    if _save_jpeg(dest, img_resp.read(), min_bytes=4096):
                        return True
    except Exception:
        pass
    return False


def fetch_steam_cover(title_id: str, dest: Path, title_hint: str = "") -> bool:
    """Fetches a clean HD cover via Steam (with Wikipedia fallback for console exclusives)."""
    try:
        title = _resolve_title_for_id(title_id, title_hint)
        if not title:
            return False
        appid = _steam_find_appid(title)
        if appid:
            candidates = [
                f"https://shared.fastly.steamstatic.com/store_item_assets/steam/apps/{appid}/library_600x900_2x.jpg",
                f"https://shared.fastly.steamstatic.com/store_item_assets/steam/apps/{appid}/library_600x900.jpg",
            ]
            for img_url in candidates:
                try:
                    req = urllib.request.Request(img_url, headers={"User-Agent": "F3NIX-ArtCache/1.0"})
                    with urllib.request.urlopen(req, timeout=12) as resp:
                        if _save_jpeg(dest, resp.read(), min_bytes=4096):
                            return True
                except Exception:
                    continue
        return _fetch_wikipedia_cover(title, dest)
    except Exception:
        return False


def _fetch_wallhaven_backdrop(title: str, dest: Path) -> bool:
    """Fallback vibrant 16:9 HD wallpaper fetcher via Wallhaven public API for console-exclusive/delisted games."""
    try:
        q = urllib.parse.quote(title)
        url = f"https://wallhaven.cc/api/v1/search?q={q}&atleast=1280x720&ratios=16x9&sorting=favorites&purity=100&categories=110"
        req = urllib.request.Request(url, headers={"User-Agent": "Mozilla/5.0 F3NIX-BackdropCache/2.0"})
        with urllib.request.urlopen(req, timeout=10) as resp:
            items = (json.loads(resp.read().decode("utf-8", errors="ignore")).get("data") or [])
        for item in items[:3]:
            img_url = item.get("path", "")
            if not img_url or not img_url.lower().endswith((".jpg", ".jpeg")):
                continue
            try:
                img_req = urllib.request.Request(img_url, headers={"User-Agent": "Mozilla/5.0 F3NIX-BackdropCache/2.0"})
                with urllib.request.urlopen(img_req, timeout=12) as img_resp:
                    if _save_jpeg(dest, img_resp.read(), min_bytes=25000):
                        return True
            except Exception:
                continue
    except Exception:
        pass
    return False


def fetch_backdrop_for_title(title_id: str, dest: Path, title_hint: str = "") -> bool:
    """Fetches ONLY vibrant 16:9 HD artwork (Steam 1080p screenshots / library_hero + Wallhaven fallback; never foggy page_bg_generated_v6b)."""
    try:
        title = _resolve_title_for_id(title_id, title_hint)
        if not title:
            return False

        appid = _steam_find_appid(title)
        if appid:
            candidates = []
            try:
                det_url = f"https://store.steampowered.com/api/appdetails?appids={appid}&l=english"
                det_req = urllib.request.Request(det_url, headers={"User-Agent": "F3NIX-BackdropCache/2.0"})
                with urllib.request.urlopen(det_req, timeout=8) as det_resp:
                    det_data = json.loads(det_resp.read().decode("utf-8", errors="ignore"))
                app_obj = (det_data.get(appid) or {}).get("data") or {}
                for sc in (app_obj.get("screenshots") or [])[:3]:
                    if sc.get("path_full"):
                        candidates.append(str(sc["path_full"]))
            except Exception:
                pass
            candidates.append(f"https://shared.fastly.steamstatic.com/store_item_assets/steam/apps/{appid}/library_hero.jpg")

            for img_url in candidates:
                try:
                    img_req = urllib.request.Request(img_url, headers={"User-Agent": "F3NIX-BackdropCache/2.0"})
                    with urllib.request.urlopen(img_req, timeout=12) as img_resp:
                        if _save_jpeg(dest, img_resp.read(), min_bytes=25000):
                            return True
                except Exception:
                    continue

        return _fetch_wallhaven_backdrop(title, dest)
    except Exception:
        return False


DEFAULT_STORE_CATALOG = [
    # Free Open-Source Homebrew Games & Ports
    {"id": "doom360",   "name": "DOOM 360 (PrBoom)",     "category": "Homebrew",     "remotePath": "/Store/Homebrew/doom360.xex",   "installDir": "Hdd1:\\Games\\DOOM360",       "fileName": "default.xex", "description": "Port open-source do classico FPS em 60 FPS com suporte a WADs customizados."},
    {"id": "quake360",  "name": "Quake 360",             "category": "Homebrew",     "remotePath": "/Store/Homebrew/quake360.xex",  "installDir": "Hdd1:\\Games\\Quake360",      "fileName": "default.xex", "description": "Classico FPS 3D da id Software portado nativamente para Xbox 360."},
    {"id": "smw360",    "name": "Super Mario War",       "category": "Homebrew",     "remotePath": "/Store/Homebrew/smw360.xex",    "installDir": "Hdd1:\\Games\\SuperMarioWar", "fileName": "default.xex", "description": "Batalha multiplayer local frenetica para ate 4 jogadores na mesma TV."},
    {"id": "cavestory", "name": "Cave Story (NXEngine)", "category": "Homebrew",     "remotePath": "/Store/Homebrew/cavestory.xex", "installDir": "Hdd1:\\Games\\CaveStory",     "fileName": "default.xex", "description": "Aventura retro aclamada em pixel art, 100% gratuita e completa."},
    {"id": "openbor",   "name": "OpenBOR 360",           "category": "Homebrew",     "remotePath": "/Store/Homebrew/openbor.xex",   "installDir": "Hdd1:\\Games\\OpenBOR",       "fileName": "default.xex", "description": "Motor beat 'em up open-source compativel com dezenas de jogos da comunidade."},
    {"id": "game2048",  "name": "2048 Xbox 360",         "category": "Homebrew",     "remotePath": "/Store/Homebrew/2048.xex",      "installDir": "Hdd1:\\Games\\2048",          "fileName": "default.xex", "description": "Puzzle minimalista viciante adaptado para o controle do Xbox 360."},
    # Smart PT-BR Translations (shown ONLY when the user owns that TitleID!)
    {"id": "tr_gta4",   "name": "Traducao PT-BR: GTA IV",              "category": "Translation", "remotePath": "/Store/Translations/545407F2/", "installDir": ".", "fileName": "*", "targetTitleId": "545407F2", "description": "Legendas e menus completos em Portugues (BR) com backup automatico."},
    {"id": "tr_rdr",    "name": "Traducao PT-BR: Red Dead Redemption", "category": "Translation", "remotePath": "/Store/Translations/5454082B/", "installDir": ".", "fileName": "*", "targetTitleId": "5454082B", "description": "Traducao completa da historia e menus em Portugues do Brasil."},
    {"id": "tr_bully",  "name": "Traducao PT-BR: Bully",               "category": "Translation", "remotePath": "/Store/Translations/5454081A/", "installDir": ".", "fileName": "*", "targetTitleId": "5454081A", "description": "Legendas, missoes e menus em Portugues (BR) com restauracao segura."},
    {"id": "tr_fable2", "name": "Traducao PT-BR: Fable II",            "category": "Translation", "remotePath": "/Store/Translations/4D5307F1/", "installDir": ".", "fileName": "*", "targetTitleId": "4D5307F1", "description": "Textos e legendas da campanha traduzidos para Portugues do Brasil."},
    {"id": "tr_fable3", "name": "Traducao PT-BR: Fable III",           "category": "Translation", "remotePath": "/Store/Translations/4D5308D6/", "installDir": ".", "fileName": "*", "targetTitleId": "4D5308D6", "description": "Legendas e menus completos em Portugues (BR) para Fable III."},
    {"id": "tr_ac2",    "name": "Traducao PT-BR: Assassin's Creed II", "category": "Translation", "remotePath": "/Store/Translations/5553083B/", "installDir": ".", "fileName": "*", "targetTitleId": "5553083B", "description": "Legendas da campanha de Ezio em Portugues do Brasil."},
    {"id": "tr_re4",    "name": "Traducao PT-BR: Resident Evil 4",     "category": "Translation", "remotePath": "/Store/Translations/4343081C/", "installDir": ".", "fileName": "*", "targetTitleId": "4343081C", "description": "Menus, arquivos e legendas em Portugues do Brasil."},
    # Essential Xbox 360 Utilities
    {"id": "xexmenu",    "name": "XeXMenu 1.2",          "category": "Utility", "remotePath": "/Store/xexmenu.xex",    "installDir": "Hdd1:\\Apps\\XeXMenu",    "fileName": "default.xex", "description": "Gerenciador e lancador classico de emergencia para Xbox 360."},
    {"id": "dashlaunch", "name": "Dashlaunch Installer", "category": "Utility", "remotePath": "/Store/dashlaunch.xex", "installDir": "Hdd1:\\Apps\\Dashlaunch", "fileName": "default.xex", "description": "Configurador de launch.ini, plugins e protecoes do console."},
    {"id": "nxe2god",    "name": "NXE2GOD",              "category": "Utility", "remotePath": "/Store/nxe2god.xex",    "installDir": "Hdd1:\\Apps\\NXE2GOD",    "fileName": "default.xex", "description": "Converte jogos instalados de disco para rodar direto do HD sem DVD."},
    {"id": "xm360",      "name": "XM360",                "category": "Utility", "remotePath": "/Store/xm360.xex",      "installDir": "Hdd1:\\Apps\\XM360",      "fileName": "default.xex", "description": "Gerenciador e desbloqueador de DLCs e jogos XBLA no HD."},
    {"id": "xmplayer",   "name": "XMPlayer 360",         "category": "Utility", "remotePath": "/Store/xmplayer.xex",   "installDir": "Hdd1:\\Apps\\XMPlayer",   "fileName": "default.xex", "description": "Reprodutor de videos MKV, MP4 e AVI direto do pendrive ou HD."},
    # Pre-installed Core Apps & Emulators (Discreet 'Instalados' tab for 1-click updates only!)
    {"id": "orbita",    "name": "Orbita (v1.3.78)",       "category": "InstalledApp", "remotePath": "/Store/orbita.xex",    "installDir": "Usb0:\\Apps\\orbita",            "fileName": "default.xex", "description": "App de Cloud Gaming pre-instalado. Pressione X para atualizar ou reinstalar."},
    {"id": "snes360",   "name": "SNES360 Enhanced (v0.40)", "category": "InstalledApp", "remotePath": "/Store/snes360.xex", "installDir": "Usb0:\\Emuladores\\SNES360",     "fileName": "default.xex", "description": "Emulador de Super Nintendo pre-instalado. Atualize em 1 clique."},
    {"id": "pcsxr360",  "name": "PCSXR-360 (PS1)",        "category": "InstalledApp", "remotePath": "/Store/pcsxr360.xex",  "installDir": "Hdd1:\\Emuladores\\PCSXR-360",   "fileName": "default.xex", "description": "Emulador de PlayStation 1. Atualize para a versao mais recente."},
    {"id": "retroarch", "name": "RetroArch 360",          "category": "InstalledApp", "remotePath": "/Store/retroarch.xex", "installDir": "Hdd1:\\Emuladores\\RetroArch",   "fileName": "default.xex", "description": "Multi-emulador retro (NES, SNES, Mega Drive, GBA, Arcade)."},
]


def _clean_pipe(val: str) -> str:
    return str(val).replace("|", " ").replace("\r", " ").replace("\n", " ").strip()


def load_store_catalog() -> list[dict]:
    """Loads Store catalog from ROOT_DIR/Store/catalog.json (or defaults) + auto-discovered Store/Mods/Translations."""
    store_dir = ROOT_DIR / "Store"
    catalog_file = store_dir / "catalog.json"
    entries: list[dict] = []
    if catalog_file.is_file():
        try:
            raw = json.loads(catalog_file.read_text(encoding="utf-8"))
            if isinstance(raw, list):
                entries = [e for e in raw if isinstance(e, dict) and e.get("id") and e.get("remotePath")]
        except Exception:
            entries = []
    if not entries:
        entries = list(DEFAULT_STORE_CATALOG)

    known_remotes = {str(e.get("remotePath", "")).rstrip("/").lower() for e in entries}
    if store_dir.is_dir():
        for item in sorted(store_dir.iterdir(), key=lambda p: p.name.lower()):
            if item.is_file() and item.suffix.lower() == ".xex":
                rpath = f"/Store/{item.name}"
                if rpath.lower() not in known_remotes:
                    stem = item.stem
                    entries.append({
                        "id": stem.lower(),
                        "name": stem,
                        "category": "Homebrew",
                        "remotePath": rpath,
                        "installDir": f"Hdd1:\\Apps\\{stem}",
                        "fileName": "default.xex",
                        "targetTitleId": "",
                        "description": "Homebrew XEX package",
                    })
                    known_remotes.add(rpath.lower())

        for sub_name, cat_name in (("Mods", "Mod"), ("Translations", "Translation")):
            sub_dir = store_dir / sub_name
            if not sub_dir.is_dir():
                continue
            for item in sorted(sub_dir.iterdir(), key=lambda p: p.name.lower()):
                if item.name.startswith("."):
                    continue
                is_dir = item.is_dir()
                rpath = f"/Store/{sub_name}/{item.name}" + ("/" if is_dir else "")
                if rpath.rstrip("/").lower() in known_remotes:
                    continue
                m_tid = re.match(r"^([0-9A-Fa-f]{8})[ _-](.+)$", item.stem if not is_dir else item.name)
                tid = m_tid.group(1).upper() if m_tid else ""
                nice_name = (m_tid.group(2) if m_tid else (item.stem if not is_dir else item.name)).replace("_", " ").replace("-", " ").strip()
                entries.append({
                    "id": re.sub(r"[^a-z0-9_-]", "", (item.stem if not is_dir else item.name).lower()) or "pkg",
                    "name": nice_name or item.name,
                    "category": cat_name,
                    "remotePath": rpath,
                    "installDir": ".",
                    "fileName": "*" if is_dir else item.name,
                    "targetTitleId": tid,
                    "description": f"{cat_name} pack" + (f" for TitleID {tid}" if tid else ""),
                })
                known_remotes.add(rpath.rstrip("/").lower())
    return entries


def fetch_metadata_from_xboxunity(title_id: str, dest: Path) -> str | None:
    """Fetches Xbox 360 title metadata from XboxUnity and caches key=value text at dest."""
    tid = title_id.upper()
    if dest.is_file():
        return dest.read_text(encoding="utf-8", errors="ignore")
    try:
        url = (
            f"https://xboxunity.net/Resources/Lib/TitleList.php"
            f"?page=0&count=1&search={tid}&sort=3&direction=1&category=0&filter=0"
        )
        req = urllib.request.Request(url, headers={"User-Agent": "F3NIX-MetaCache/1.0"})
        with urllib.request.urlopen(req, timeout=8) as resp:
            data = json.loads(resp.read().decode("utf-8", errors="ignore"))
        items = data.get("Items") or []
        chosen = next((i for i in items if str(i.get("TitleID", "")).upper() == tid), items[0] if items else None)
        if not chosen:
            return None
        name = _clean_pipe(chosen.get("Name", ""))
        title_type = _clean_pipe(chosen.get("TitleType", "360"))
        link_enabled = "1" if str(chosen.get("LinkEnabled", "0")) == "1" else "0"
        updates = _clean_pipe(chosen.get("Updates", "0"))
        parts = [f"Xbox {title_type}" if title_type else "Xbox 360"]
        if link_enabled == "1":
            parts.append("System Link")
        if updates and updates != "0":
            parts.append(f"{updates} Title Updates")
        synopsis = " - ".join(parts)
        text = (
            f"title={name}\n"
            f"type={title_type}\n"
            f"link_enabled={link_enabled}\n"
            f"updates={updates}\n"
            f"synopsis={synopsis}\n"
        )
        dest.parent.mkdir(parents=True, exist_ok=True)
        tmp = dest.with_suffix(".txt.tmp")
        tmp.write_text(text, encoding="utf-8")
        os.replace(tmp, dest)
        return text
    except Exception:
        return None


def resolve_safe(rel_path: str) -> Path | None:
    rel = urllib.parse.unquote(rel_path).lstrip("/\\")
    candidate = (ROOT_DIR / rel).resolve()
    try:
        candidate.relative_to(ROOT_DIR)
        return candidate
    except ValueError:
        return None


class CloudBridgeHandler(BaseHTTPRequestHandler):
    def _client_ip(self) -> str:
        xff = self.headers.get("X-Forwarded-For", "").strip()
        if xff:
            return xff.split(",")[0].strip()
        return self.client_address[0] if self.client_address else ""

    def _check_rate_limit(self) -> bool:
        ip = self._client_ip()
        if not _allow_rate(_RATE_HITS, ip, MAX_REQ_PER_MIN, 60.0):
            self.send_response(429)
            self.send_header("Retry-After", "60")
            self.end_headers()
            self.wfile.write(b"Rate limit exceeded\n")
            return False
        return True

    def _check_auth(self) -> bool:
        if not AUTH_TOKEN:
            return True
        client_ip = self._client_ip()
        is_local = client_ip in ("127.0.0.1", "::1")
        now = time.monotonic()

        if not is_local:
            with _AUTH_LOCK:
                ban_until = _AUTH_BANS.get(client_ip, 0.0)
                if ban_until > now:
                    self.send_response(429)
                    self.send_header("Retry-After", str(int(ban_until - now)))
                    self.end_headers()
                    self.wfile.write(b"Too Many Requests\n")
                    return False

        header = self.headers.get("Authorization", "")
        expected = f"Bearer {AUTH_TOKEN}"
        if hmac.compare_digest(header, expected):
            if not is_local:
                with _AUTH_LOCK:
                    _AUTH_FAILURES.pop(client_ip, None)
            return True

        if not is_local:
            with _AUTH_LOCK:
                fails = [t for t in _AUTH_FAILURES.get(client_ip, []) if now - t < AUTH_WINDOW_SECONDS]
                fails.append(now)
                _AUTH_FAILURES[client_ip] = fails
                if len(fails) >= MAX_AUTH_FAILURES:
                    _AUTH_BANS[client_ip] = now + AUTH_BAN_SECONDS
                    _AUTH_FAILURES.pop(client_ip, None)

        self.send_response(401)
        self.end_headers()
        self.wfile.write(b"Unauthorized\n")
        return False

    def _is_public_get(self, parsed_path: str, rel: str) -> bool:
        if not PUBLIC_READONLY:
            return False
        if parsed_path in ("/api/health", "/api/update/check", "/api/update/download", "/api/store/catalog", "/api/metadata", "/api/tu/list", "/api/rooms", "/api/library"):
            return True
        if parsed_path == "/api/store/files":
            target = resolve_safe(rel)
            if not target:
                return False
            try:
                parts = target.relative_to(ROOT_DIR).parts
                return len(parts) >= 2 and parts[0].lower() == "store" and not any(p.startswith(".") for p in parts)
            except ValueError:
                return False
        if parsed_path == "/api/download":
            target = resolve_safe(rel)
            if not target:
                return False
            try:
                parts = target.relative_to(ROOT_DIR).parts
                return len(parts) >= 2 and parts[0].lower() in PUBLIC_DOWNLOAD_DIRS and not any(p.startswith(".") for p in parts)
            except ValueError:
                return False
        return False

    def do_GET(self):
        parsed = urllib.parse.urlparse(self.path)
        params = urllib.parse.parse_qs(parsed.query)
        rel = params.get("path", [""])[0]

        is_cached_cover = (parsed.path == "/api/download" and (rel.lower().startswith("/covers/") or rel.lower().startswith("/backdrops/")))
        if not is_cached_cover and not self._check_rate_limit():
            return

        if not self._is_public_get(parsed.path, rel):
            if not self._check_auth():
                return

        if parsed.path == "/api/health":
            self.send_response(200)
            self.send_header("Content-Type", "text/plain")
            self.end_headers()
            self.wfile.write(b"F3NIX Cloud Bridge OK\n")
            return

        if parsed.path == "/api/tu/list":
            tid = params.get("titleid", [""])[0].strip().upper()
            if not re.fullmatch(r"[0-9A-F]{8}", tid):
                self.send_response(400)
                self.end_headers()
                return
            tu_dir = (ROOT_DIR / "TitleUpdates" / tid).resolve()
            lines = []
            if tu_dir.is_dir():
                for p in sorted(tu_dir.iterdir(), key=lambda x: x.name.lower()):
                    if p.is_file() and not p.name.startswith("."):
                        lines.append(f"F|{p.name}|{p.stat().st_size}|/TitleUpdates/{tid}/{p.name}\n")
            body = "".join(lines).encode("utf-8")
            self.send_response(200)
            self.send_header("Content-Type", "text/plain; charset=utf-8")
            self.send_header("Content-Length", str(len(body)))
            self.end_headers()
            self.wfile.write(body)
            return

        if parsed.path == "/api/rooms":
            rooms_file = (ROOT_DIR / "SystemLink" / "rooms.txt").resolve()
            body = rooms_file.read_bytes() if rooms_file.is_file() else b""
            self.send_response(200)
            self.send_header("Content-Type", "text/plain; charset=utf-8")
            self.send_header("Content-Length", str(len(body)))
            self.end_headers()
            self.wfile.write(body)
            return

        if parsed.path == "/api/library":
            covers_dir = (ROOT_DIR / "Covers").resolve()
            meta_dir = (ROOT_DIR / "Metadata").resolve()
            items = []
            seen = set()
            if covers_dir.is_dir():
                for p in sorted(covers_dir.glob("*.jpg"), key=lambda x: x.name.upper()):
                    tid = p.stem.upper()
                    if not re.fullmatch(r"[0-9A-F]{8}", tid):
                        continue
                    seen.add(tid)
                    title = tid
                    synopsis = ""
                    mf = meta_dir / f"{tid}.txt"
                    if mf.is_file():
                        for line in mf.read_text(encoding="utf-8", errors="ignore").splitlines():
                            if line.startswith("title="):
                                title = line[6:].strip() or tid
                            elif line.startswith("synopsis="):
                                synopsis = line[9:].strip()
                    items.append({
                        "titleid": tid,
                        "title": title,
                        "synopsis": synopsis,
                        "cover": f"/api/download?path=/Covers/{tid}.jpg",
                    })
            items.sort(key=lambda x: x["title"].lower())
            body = json.dumps({"count": len(items), "items": items}, ensure_ascii=False).encode("utf-8")
            self.send_response(200)
            self.send_header("Content-Type", "application/json; charset=utf-8")
            self.send_header("Access-Control-Allow-Origin", "*")
            self.send_header("Cache-Control", "public, max-age=300")
            self.send_header("Content-Length", str(len(body)))
            self.end_headers()
            self.wfile.write(body)
            return

        if parsed.path == "/api/metadata":
            tid = params.get("titleid", [""])[0].strip()
            if not re.fullmatch(r"[0-9A-Fa-f]{8}", tid):
                self.send_response(400)
                self.end_headers()
                return
            dest = (ROOT_DIR / "Metadata" / f"{tid.upper()}.txt").resolve()
            if not dest.is_file() and not _allow_rate(_UPSTREAM_HITS, self._client_ip(), MAX_UPSTREAM_PER_MIN, 60.0):
                self.send_response(429)
                self.send_header("Retry-After", "60")
                self.end_headers()
                return
            text = fetch_metadata_from_xboxunity(tid, dest)
            if not text:
                self.send_response(404)
                self.end_headers()
                return
            body = text.encode("utf-8")
            self.send_response(200)
            self.send_header("Content-Type", "text/plain; charset=utf-8")
            self.send_header("Content-Length", str(len(body)))
            self.end_headers()
            self.wfile.write(body)
            return

        if parsed.path == "/api/store/catalog":
            entries = load_store_catalog()
            lines = []
            for e in entries:
                lines.append("|".join([
                    _clean_pipe(e.get("id", "")),
                    _clean_pipe(e.get("name", "")),
                    _clean_pipe(e.get("category", "Homebrew")),
                    _clean_pipe(e.get("remotePath", "")),
                    _clean_pipe(e.get("installDir", "")),
                    _clean_pipe(e.get("fileName", "default.xex")),
                    _clean_pipe(e.get("targetTitleId", "")).upper(),
                    _clean_pipe(e.get("description", "")),
                ]))
            body = ("\n".join(lines) + ("\n" if lines else "")).encode("utf-8")
            self.send_response(200)
            self.send_header("Content-Type", "text/plain; charset=utf-8")
            self.send_header("Content-Length", str(len(body)))
            self.end_headers()
            self.wfile.write(body)
            return

        if parsed.path == "/api/store/files":
            target = resolve_safe(rel)
            if not target or not target.is_dir():
                self.send_response(404)
                self.end_headers()
                return
            try:
                parts = target.relative_to(ROOT_DIR).parts
                if not parts or parts[0].lower() != "store":
                    self.send_response(403)
                    self.end_headers()
                    return
            except ValueError:
                self.send_response(403)
                self.end_headers()
                return
            rel_files = []
            for p in sorted(target.rglob("*")):
                if p.is_file() and not any(seg.startswith(".") for seg in p.relative_to(target).parts):
                    rel_files.append(p.relative_to(target).as_posix())
            body = ("\n".join(rel_files) + ("\n" if rel_files else "")).encode("utf-8")
            self.send_response(200)
            self.send_header("Content-Type", "text/plain; charset=utf-8")
            self.send_header("Content-Length", str(len(body)))
            self.end_headers()
            self.wfile.write(body)
            return

        if parsed.path == "/api/update/check":
            info = fetch_latest_release_info()
            if not info:
                self.send_response(404)
                self.end_headers()
                return
            body = (
                f"version={info['version']}\n"
                f"size={info['size']}\n"
                f"crc32={info.get('crc32', '')}\n"
                f"notes={info['notes']}\n"
            ).encode("utf-8")
            self.send_response(200)
            self.send_header("Content-Type", "text/plain; charset=utf-8")
            self.send_header("Content-Length", str(len(body)))
            self.end_headers()
            self.wfile.write(body)
            return

        if parsed.path == "/api/update/download":
            info = fetch_latest_release_info()
            if not info:
                self.send_response(404)
                self.end_headers()
                return
            if info["local_file"]:
                target = info["local_file"]
                self.send_response(200)
                self.send_header("Content-Type", "application/octet-stream")
                self.send_header("Content-Length", str(target.stat().st_size))
                self.end_headers()
                with target.open("rb") as f:
                    while True:
                        chunk = f.read(65536)
                        if not chunk:
                            break
                        self.wfile.write(chunk)
                return
            if info["download_url"]:
                req = urllib.request.Request(info["download_url"], headers={"User-Agent": "F3NIX-Updater/1.0"})
                with urllib.request.urlopen(req, timeout=30) as upstream:
                    length = upstream.headers.get("Content-Length")
                    self.send_response(200)
                    self.send_header("Content-Type", "application/octet-stream")
                    if length:
                        self.send_header("Content-Length", length)
                    self.end_headers()
                    while True:
                        chunk = upstream.read(65536)
                        if not chunk:
                            break
                        self.wfile.write(chunk)
                return
            self.send_response(404)
            self.end_headers()
            return

        if parsed.path == "/api/list":
            target = resolve_safe(rel)
            if not target or not target.is_dir():
                self.send_response(404)
                self.end_headers()
                return

            lines: list[str] = []
            for item in sorted(target.iterdir(), key=lambda p: (not p.is_dir(), p.name.lower())):
                if item.name.startswith("."):
                    continue
                kind = "D" if item.is_dir() else "F"
                size = 0 if item.is_dir() else item.stat().st_size
                lines.append(f"{kind}|{size}|{item.name}")

            body = ("\n".join(lines) + ("\n" if lines else "")).encode("utf-8")
            self.send_response(200)
            self.send_header("Content-Type", "text/plain; charset=utf-8")
            self.send_header("Content-Length", str(len(body)))
            self.end_headers()
            self.wfile.write(body)
            return

        if parsed.path == "/api/download":
            target = resolve_safe(rel)
            title_hint = params.get("title", [""])[0].strip()
            if target and not target.is_file():
                try:
                    rel_parts = target.relative_to(ROOT_DIR).parts
                    if len(rel_parts) == 2 and rel_parts[0].lower() == "covers":
                        m = re.fullmatch(r"([0-9A-Fa-f]{8})\.jpg", rel_parts[1])
                        if m and _allow_rate(_UPSTREAM_HITS, self._client_ip(), MAX_UPSTREAM_PER_MIN, 60.0):
                            if not fetch_cover_from_xboxunity(m.group(1), target):
                                fetch_steam_cover(m.group(1), target, title_hint)
                    elif len(rel_parts) == 2 and rel_parts[0].lower() == "backdrops":
                        m = re.fullmatch(r"([0-9A-Fa-f]{8})\.jpg", rel_parts[1])
                        if m and _allow_rate(_UPSTREAM_HITS, self._client_ip(), MAX_UPSTREAM_PER_MIN, 60.0):
                            fetch_backdrop_for_title(m.group(1), target, title_hint)
                except ValueError:
                    pass
            if not target or not target.is_file():
                self.send_response(404)
                self.end_headers()
                return

            size = target.stat().st_size
            self.send_response(200)
            self.send_header("Content-Type", "application/octet-stream")
            self.send_header("Content-Length", str(size))
            self.end_headers()
            with target.open("rb") as f:
                while True:
                    chunk = f.read(65536)
                    if not chunk:
                        break
                    self.wfile.write(chunk)
            return

        self.send_response(404)
        self.end_headers()

    def do_POST(self):
        if not self._check_rate_limit():
            return
        if not self._check_auth():
            return

        parsed = urllib.parse.urlparse(self.path)
        params = urllib.parse.parse_qs(parsed.query)
        rel = params.get("path", [""])[0]

        if parsed.path == "/api/upload":
            target = resolve_safe(rel)
            if not target:
                self.send_response(400)
                self.end_headers()
                return

            length = int(self.headers.get("Content-Length", "0"))
            target.parent.mkdir(parents=True, exist_ok=True)

            # Save versioning: keep up to 5 previous snapshots for files under /Saves/
            try:
                rel_parts = target.relative_to(ROOT_DIR).parts
                if len(rel_parts) >= 2 and rel_parts[0].lower() == "saves" and target.is_file():
                    sub_rel = Path(*rel_parts[1:])
                    hist_dir = (ROOT_DIR / "Saves" / ".history" / sub_rel.parent).resolve()
                    hist_dir.mkdir(parents=True, exist_ok=True)
                    ts = datetime.datetime.now(datetime.timezone.utc).strftime("%Y%m%d-%H%M%S")
                    hist_file = hist_dir / f"{target.name}.{ts}.bak"
                    shutil.copy2(target, hist_file)
                    old_snaps = sorted(hist_dir.glob(f"{target.name}.*.bak"))
                    for old in old_snaps[:-5]:
                        old.unlink(missing_ok=True)
            except Exception:
                pass

            tmp_target = target.with_name(target.name + ".tmp")
            remaining = length
            with tmp_target.open("wb") as f:
                while remaining > 0:
                    chunk = self.rfile.read(min(65536, remaining))
                    if not chunk:
                        break
                    f.write(chunk)
                    remaining -= len(chunk)
            os.replace(tmp_target, target)

            self.send_response(200)
            self.send_header("Content-Type", "text/plain")
            self.end_headers()
            self.wfile.write(b"Upload OK\n")
            return

        self.send_response(404)
        self.end_headers()


def main() -> int:
    global ROOT_DIR, AUTH_TOKEN, GITHUB_REPO, PUBLIC_READONLY

    parser = argparse.ArgumentParser(description="F3NIX Cloud Bridge Server (rclone/gclone/Google Drive + OTA Updates)")
    parser.add_argument("--root", required=True, help="Root directory to serve (e.g. rclone mount or Google Drive folder)")
    parser.add_argument("--host", default="0.0.0.0", help="Bind address (default: 0.0.0.0)")
    parser.add_argument("--port", type=int, default=8080, help="HTTP port (default: 8080)")
    parser.add_argument("--token", default=os.environ.get("FENIX_CLOUD_TOKEN", ""), help="Bearer auth token (recommended)")
    parser.add_argument("--github-repo", default="joaosdm/F3NIX", help="GitHub repo for OTA updates (default: joaosdm/F3NIX)")
    parser.add_argument(
        "--public-readonly",
        action="store_true",
        default=os.environ.get("FENIX_PUBLIC_READONLY", "").lower() in ("1", "true", "yes"),
        help="Allow unauthenticated read-only access to OTA, Store, Covers, and Metadata (private routes still require token)",
    )
    args = parser.parse_args()
    GITHUB_REPO = args.github_repo
    PUBLIC_READONLY = args.public_readonly

    ROOT_DIR = Path(args.root).resolve()
    if not ROOT_DIR.is_dir():
        print(f"[ERROR] Root directory does not exist: {ROOT_DIR}")
        return 1

    AUTH_TOKEN = args.token
    if not AUTH_TOKEN:
        print("[WARNING] Running without --token / FENIX_CLOUD_TOKEN. Set a token for security!")

    print(f"F3NIX Cloud Bridge listening on http://{args.host}:{args.port}")
    print(f"Serving root: {ROOT_DIR}")
    ThreadingHTTPServer((args.host, args.port), CloudBridgeHandler).serve_forever()
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
