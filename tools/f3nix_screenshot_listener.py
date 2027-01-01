#!/usr/bin/env python3
"""
F3NIX Secret Screenshot Listener (PC Daemon)
Listens for the secret Xbox 360 controller shortcut (hold LB + RB for 1.2s).
When triggered, automatically captures a pixel-perfect 1280x720 PNG via XBDM
into screenshots/f3nix_YYYYMMDD_HHMMSS.png.

Usage: python3 tools/f3nix_screenshot_listener.py
"""
import datetime
import os
import shutil
import socket
import subprocess
import sys
from pathlib import Path

SCRIPT_DIR = Path(__file__).resolve().parent
REPO_DIR = SCRIPT_DIR.parent
sys.path.insert(0, str(SCRIPT_DIR))
from capture_xbox_screenshot import capture_screenshot  # noqa: E402

PORT = 47991
OUT_DIR = REPO_DIR / "screenshots"


def main() -> int:
    OUT_DIR.mkdir(parents=True, exist_ok=True)
    sock = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
    sock.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
    sock.bind(("0.0.0.0", PORT))
    print(f"[F3NIX-SNAP] Listening on UDP :{PORT} — hold LB + RB (1.2s) on your Xbox 360 to capture 720p PNGs into {OUT_DIR}")

    while True:
        try:
            data, addr = sock.recvfrom(256)
            if not data.startswith(b"F3NIX_SNAP"):
                continue
            xbox_ip = addr[0]
            ts = datetime.datetime.now().strftime("%Y%m%d_%H%M%S")
            out_file = str(OUT_DIR / f"f3nix_{ts}.png")
            print(f"[F3NIX-SNAP] Trigger received from {xbox_ip} -> capturing {out_file} ...")
            import time
            time.sleep(0.18)
            capture_screenshot(out_file, xbox_ip)
            print(f"[F3NIX-SNAP] Saved {out_file}!")
            if shutil.which("notify-send"):
                subprocess.Popen(["notify-send", "F3NIX Screenshot", f"Salvo em {os.path.basename(out_file)}"])
        except KeyboardInterrupt:
            print("\n[F3NIX-SNAP] Stopped.")
            return 0
        except Exception as exc:
            print(f"[F3NIX-SNAP] Error: {exc}")


if __name__ == "__main__":
    raise SystemExit(main())
