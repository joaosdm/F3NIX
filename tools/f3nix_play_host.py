#!/usr/bin/env python3
"""
F3NIX Play PC LAN Relay Host — Ultra-Low-Latency Xbox Cloud Gaming / GeForce NOW Bridge

Receives 60 Hz XInput controller packets from the Xbox 360 (UDP port 47992)
and feeds them to a virtual Xbox 360 controller on your PC (via vgamepad/ViGEmBus on Windows
or uinput on Linux), letting you play xbox.com/play (xCloud), GeForce NOW, or Steam
with < 5ms input latency!

Usage:
    python3 tools/f3nix_play_host.py
"""
import socket
import struct
import sys
import time

UDP_PORT = 47992

def main():
    sock = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
    sock.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
    sock.bind(("0.0.0.0", UDP_PORT))
    print(f"[F3NIX Play Host] Listening for Xbox 360 60Hz XInput on UDP :{UDP_PORT} ...", flush=True)

    vg = None
    try:
        import vgamepad  # Windows ViGEmBus / Linux uinput virtual Xbox 360 gamepad
        vg = vgamepad.VX360Gamepad()
        print("[F3NIX Play Host] Virtual Xbox 360 controller initialized!", flush=True)
    except Exception:
        print("[F3NIX Play Host] Running in monitor mode (install 'vgamepad' to inject virtual Xbox 360 gamepad).", flush=True)

    pkt_count = 0
    last_log = time.time()
    while True:
        pkt, addr = sock.recvfrom(128)
        if len(pkt) < 16 or pkt[:4] != b"FPLY":
            continue
        btns, lt, rt, lx, ly, rx, ry = struct.unpack(">HBBhhhh", pkt[4:16])
        pkt_count += 1

        if vg is not None:
            vg.left_trigger(value=lt)
            vg.right_trigger(value=rt)
            vg.left_joystick(x_value=lx, y_value=ly)
            vg.right_joystick(x_value=rx, y_value=ry)
            # Map standard XInput bitmask directly to VX360Gamepad
            vg.report.wButtons = btns
            vg.update()

        now = time.time()
        if now - last_log >= 2.0:
            print(f"[F3NIX Play Host] {addr[0]} -> {pkt_count/2.0:.1f} Hz | btns=0x{btns:04X} LT={lt} RT={rt} L=({lx},{ly})", flush=True)
            pkt_count = 0
            last_log = now

if __name__ == "__main__":
    try:
        main()
    except KeyboardInterrupt:
        sys.exit(0)
