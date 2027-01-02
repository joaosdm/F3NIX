#!/usr/bin/env python3
"""
Automatically navigates the live Xbox 360 running F3NIX (via WebAPI /api/nav/<screen>)
and captures crisp 720p screenshots of every major screen into ./screenshots/.
"""
import os
import subprocess
import sys
import time
import urllib.request

HOST = sys.argv[1] if len(sys.argv) > 1 else "192.168.1.5"
PORT = int(sys.argv[2]) if len(sys.argv) > 2 else 8080
OUT_DIR = sys.argv[3] if len(sys.argv) > 3 else "screenshots"

SCREENS = [
    ("home",      "01_home.png",       1.8),
    ("play",      "08_fenix_play.png", 2.2),
    ("emulators", "02_emulators.png",  2.0),
    ("store",     "03_store.png",      2.5),
    ("tv",        "04_fenix_tv.png",   2.5),
    ("tvplay",    "05_tv_player.png",  9.0),
    ("cloud",     "06_cloud.png",      1.8),
    ("settings",  "07_settings.png",   1.8),
    ("home",      None,                0.5),
]

def main():
    os.makedirs(OUT_DIR, exist_ok=True)
    script_dir = os.path.dirname(os.path.abspath(__file__))
    cap_script = os.path.join(script_dir, "capture_xbox_screenshot.py")

    for nav, fname, wait_s in SCREENS:
        url = f"http://{HOST}:{PORT}/api/nav/{nav}"
        try:
            resp = urllib.request.urlopen(url, timeout=5).read().decode("utf-8", errors="ignore")
            print(f"[nav/{nav}] {resp}", flush=True)
        except Exception as e:
            print(f"[nav/{nav}] ERROR: {e}", flush=True)
        time.sleep(wait_s)
        if fname:
            out_path = os.path.join(OUT_DIR, fname)
            n_frames = "1" if nav == "tvplay" else "3"
            res = subprocess.run([sys.executable, cap_script, out_path, HOST, n_frames], capture_output=True, text=True)
            print("  " + (res.stdout.strip() or res.stderr.strip()), flush=True)

if __name__ == "__main__":
    main()
