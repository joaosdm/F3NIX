#!/usr/bin/env python3
"""
1. Fetches official HD covers & 16:9 wallpapers (Steam CDN + XboxUnity) for all missing
   Xbox 360 GOD/XBLA TitleIDs and Hdd1:\Games folder titles.
2. Downloads & normalizes any progressive / CMYK / grayscale JPEGs from VPS to
   100% Xbox-360-safe baseline RGB JPEGs (progressive=False, max 1280x720).
3. Uploads all fixed & missing artwork to BOTH VPS (/opt/projetos/f3nix/data/)
   AND the live Xbox 360 (Usb0:\F3NIX\Assets\Covers & Backdrops).
"""
import io
import os
import pathlib
import socket
import subprocess
import urllib.request
from PIL import Image, ImageDraw, ImageFont

ROOT = pathlib.Path(__file__).resolve().parent.parent
WORK_COV = ROOT / ".game_art_fix" / "Covers"
WORK_BG  = ROOT / ".game_art_fix" / "Backdrops"
WORK_COV.mkdir(parents=True, exist_ok=True)
WORK_BG.mkdir(parents=True, exist_ok=True)

def fnv1a_hash(title: str) -> str:
    h = 2166136261
    for b in title.encode("utf-8", errors="ignore"):
        h ^= b
        h = (h * 16777619) & 0xFFFFFFFF
    return f"{h:08X}"

def fetch_url(url: str) -> bytes | None:
    try:
        req = urllib.request.Request(url, headers={"User-Agent": "F3NIX-ArtSync/1.0"})
        with urllib.request.urlopen(req, timeout=15) as r:
            data = r.read()
        if len(data) > 2048:
            return data
    except Exception:
        return None
    return None

def save_baseline_jpg(raw: bytes, dest: pathlib.Path, max_w: int, max_h: int) -> bool:
    try:
        im = Image.open(io.BytesIO(raw)).convert("RGB")
        im.thumbnail((max_w, max_h), Image.Resampling.LANCZOS)
        im.save(dest, "JPEG", quality=90, progressive=False)
        return True
    except Exception:
        return False

def fetch_steam_art(appid: int, ids: list[str], need_cov: bool = True, need_bg: bool = True):
    cov_urls = [
        f"https://shared.fastly.steamstatic.com/store_item_assets/steam/apps/{appid}/library_600x900_2x.jpg",
        f"https://cdn.cloudflare.steamstatic.com/steam/apps/{appid}/library_600x900.jpg",
        f"https://shared.fastly.steamstatic.com/store_item_assets/steam/apps/{appid}/header.jpg",
    ]
    bg_urls = [
        f"https://shared.fastly.steamstatic.com/store_item_assets/steam/apps/{appid}/library_hero.jpg",
        f"https://shared.fastly.steamstatic.com/store_item_assets/steam/apps/{appid}/page_bg_generated_v6b.jpg",
        f"https://shared.fastly.steamstatic.com/store_item_assets/steam/apps/{appid}/header.jpg",
    ]
    cov_raw = None
    if need_cov:
        for u in cov_urls:
            cov_raw = fetch_url(u)
            if cov_raw: break
    bg_raw = None
    if need_bg:
        for u in bg_urls:
            bg_raw = fetch_url(u)
            if bg_raw: break

    for gid in ids:
        if cov_raw:
            save_baseline_jpg(cov_raw, WORK_COV / f"{gid}.jpg", 600, 900)
        if bg_raw:
            save_baseline_jpg(bg_raw, WORK_BG / f"{gid}.jpg", 1280, 720)
    print(f"Steam {appid} -> {ids}: cov={bool(cov_raw)} bg={bool(bg_raw)}", flush=True)

def main():
    # 1. Missing GOD/XBLA games + Folder games via Steam Official HD CDN
    STEAM_MAP = [
        (72850,  ["425307E6"], True, True),                                              # Skyrim
        (45750,  ["434307ED"], True, True),                                              # Lost Planet 2
        (211420, ["4E4D083A"], True, True),                                              # Dark Souls
        (323470, ["4E4D0862"], True, True),                                              # Dragon Ball Xenoverse
        (12110,  ["54540004", fnv1a_hash("GTA Vice City"), fnv1a_hash("GTA_Vice_City")], True, True),
        (12120,  ["54540082", fnv1a_hash("GTA San Andreas"), fnv1a_hash("GTA_San_Andreas")], True, True),
        (301760, [fnv1a_hash("Cars 2 PTBR"), fnv1a_hash("Cars 2")], True, True),
        (268910, [fnv1a_hash("Cuphead PTBR"), fnv1a_hash("Cuphead")], True, True),
        (2280,   [fnv1a_hash("DOOM360"), fnv1a_hash("DOOM 360")], True, True),
        (2310,   [fnv1a_hash("Quake360"), fnv1a_hash("Quake 360")], True, True),
    ]
    for appid, ids, nc, nb in STEAM_MAP:
        fetch_steam_art(appid, ids, nc, nb)

    # Mars Rover Landing (58480836): use existing backdrop on VPS to derive a crisp square cover too!
    mrl_bg = pathlib.Path("/tmp/58480836_bg.jpg")
    subprocess.run(["scp", "-q", "hostinger-vps:/opt/projetos/f3nix/data/Backdrops/58480836.jpg", str(mrl_bg)], check=False)
    if mrl_bg.is_file() and mrl_bg.stat().st_size > 2048:
        save_baseline_jpg(mrl_bg.read_bytes(), WORK_COV / "58480836.jpg", 600, 600)
        save_baseline_jpg(mrl_bg.read_bytes(), WORK_BG / "58480836.jpg", 1280, 720)
        print("OK 58480836 (Mars Rover Landing) cover+bg", flush=True)

    # 2. Pull the 15 progressive/grayscale Covers + 1 CMYK Backdrop from VPS and normalize to baseline RGB!
    PROG_COVS = [
        "43430824.jpg", "434D083D.jpg", "4D530A26.jpg", "584109C2.jpg", "584109E4.jpg",
        "58410A3D.jpg", "58410A72.jpg", "58410B3A.jpg", "58410B95.jpg", "584111E8.jpg",
        "5841123E.jpg", "58411240.jpg", "5841124E.jpg", "5841125A.jpg", "58411289.jpg",
    ]
    PROG_BGS = ["454108F7.jpg", "415608F8.jpg"]  # CMYK + Destiny backdrop normalized to 1280x720 baseline
    tmp_dir = ROOT / ".game_art_fix" / "tmp_vps"
    tmp_dir.mkdir(parents=True, exist_ok=True)
    for fn in PROG_COVS:
        dst = tmp_dir / f"cov_{fn}"
        r = subprocess.run(["scp", "-q", f"hostinger-vps:/opt/projetos/f3nix/data/Covers/{fn}", str(dst)])
        if r.returncode == 0 and dst.is_file():
            if save_baseline_jpg(dst.read_bytes(), WORK_COV / fn, 800, 800):
                print(f"Normalized Cover {fn} -> baseline RGB", flush=True)
    for fn in PROG_BGS:
        dst = tmp_dir / f"bg_{fn}"
        r = subprocess.run(["scp", "-q", f"hostinger-vps:/opt/projetos/f3nix/data/Backdrops/{fn}", str(dst)])
        if r.returncode == 0 and dst.is_file():
            if save_baseline_jpg(dst.read_bytes(), WORK_BG / fn, 1280, 720):
                print(f"Normalized Backdrop {fn} -> baseline RGB", flush=True)

    # 3. Upload all fixed & new Covers/Backdrops to VPS
    cov_files = sorted(WORK_COV.glob("*.jpg"))
    bg_files  = sorted(WORK_BG.glob("*.jpg"))
    if cov_files:
        subprocess.run(["scp", "-q", *[str(p) for p in cov_files], "hostinger-vps:/opt/projetos/f3nix/data/Covers/"], check=True)
    if bg_files:
        subprocess.run(["scp", "-q", *[str(p) for p in bg_files], "hostinger-vps:/opt/projetos/f3nix/data/Backdrops/"], check=True)
    print(f"Uploaded {len(cov_files)} covers & {len(bg_files)} backdrops to VPS!", flush=True)

    # 4. Upload all fixed & new Covers/Backdrops directly to live Xbox 360 (192.168.1.5)
    HOST = "192.168.1.5"
    s = socket.create_connection((HOST, 730), timeout=30)
    f = s.makefile("rwb", buffering=0)
    f.readline()
    def cmd(line):
        f.write((line + "\r\n").encode("latin1"))
        return f.readline().decode("latin1", errors="ignore").strip()
    def send_file(remote, local):
        blob = local.read_bytes()
        if not blob: return
        st = cmd(f'sendfile name="{remote}" length=0x{len(blob):x}')
        assert st.startswith("204"), f"sendfile {remote} failed: {st}"
        view = memoryview(blob)
        sent = 0
        while sent < len(blob):
            n = s.send(view[sent:sent+131072])
            if n <= 0: raise RuntimeError("closed")
            sent += n
        fin = f.readline().decode("latin1", errors="ignore").strip()
        assert fin.startswith("200"), f"finish {remote} failed: {fin}"

    for p in cov_files:
        send_file(f"Usb0:\\F3NIX\\Assets\\Covers\\{p.name}", p)
    for p in bg_files:
        send_file(f"Usb0:\\F3NIX\\Assets\\Backdrops\\{p.name}", p)
    print(f"Uploaded {len(cov_files)} covers & {len(bg_files)} backdrops to Xbox 360!", flush=True)
    print("magicboot:", cmd(r'magicboot title="Usb0:\F3NIX\F3NIX.xex" directory="Usb0:\F3NIX"'), flush=True)
    f.write(b"bye\r\n")
    s.close()

if __name__ == "__main__":
    main()
