#!/usr/bin/env python3
"""
F3NIX Instant Xbox 360 Screenshot Tool (Works inside Orbita, any game, or emulator!)

Because XBDM (TCP port 730) runs inside the Xbox 360 kernel, this tool can capture
pixel-perfect 1280x720 screenshots even when F3NIX is not running (e.g. inside Orbita
or while playing any Xbox 360 game).

Usage:
  python3 tools/snap_orbita.py [xbox_ip] [prefix]
  Press ENTER at any time to capture a screenshot into screenshots/<prefix>_YYYYMMDD_HHMMSS.png.
"""

import os
import subprocess
import sys
import time


def main():
    ip = sys.argv[1] if len(sys.argv) > 1 else "192.168.1.12"
    prefix = sys.argv[2] if len(sys.argv) > 2 else "orbita"
    out_dir = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "screenshots")
    os.makedirs(out_dir, exist_ok=True)
    cap_script = os.path.join(os.path.dirname(os.path.abspath(__file__)), "capture_xbox_screenshot.py")

    print(f"=== F3NIX Captura Instantanea via XBDM ({ip}:730) ===")
    print(f"Funciona dentro do Orbita, jogos e emuladores!")
    print(f"Pressione ENTER para tirar um print (ou digite 'q' + ENTER para sair).\n")

    while True:
        try:
            cmd = input("[ENTER = Tirar Print] > ").strip().lower()
        except (EOFError, KeyboardInterrupt):
            print("\nEncerrado.")
            break
        if cmd in ("q", "quit", "exit"):
            break
        ts = time.strftime("%Y%m%d_%H%M%S")
        out_path = os.path.join(out_dir, f"{prefix}_{ts}.png")
        print(f"Capturando {ip} -> {out_path} ...")
        res = subprocess.run([sys.executable, cap_script, ip, out_path])
        if res.returncode == 0:
            print(f"OK! Salvo em: {out_path}\n")
        else:
            print("Falha ao capturar (verifique se o Xbox esta ligado na rede).\n")


if __name__ == "__main__":
    main()
