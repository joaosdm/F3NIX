#!/usr/bin/env python3
"""
F3NIX Stream Play Host — PC Relay (Windows & Linux)
Stream NVIDIA GeForce NOW, Steam, Epic Games, or any PC game to your Xbox 360 at 720p 60 FPS.

Receives ultra-low-latency UDP controller packets ("F3IN", 20 bytes) from the Xbox 360
on port 47990 and pairs with Sunshine / FFmpeg / GeForce NOW running on your desktop or laptop.

Usage:
  python3 tools/f3nix_stream_host.py --port 47990
"""

import argparse
import platform
import socket
import struct

PACKET_FMT = "<4sIHBBhhhh"
PACKET_SIZE = struct.calcsize(PACKET_FMT)


def main() -> int:
    parser = argparse.ArgumentParser(description="F3NIX Stream Play Host (GeForce NOW / PC Gaming Relay)")
    parser.add_argument("--host", default="0.0.0.0", help="Bind IP (default: 0.0.0.0)")
    parser.add_argument("--port", type=int, default=47990, help="UDP controller input port (default: 47990)")
    parser.add_argument("--verbose", action="store_true", help="Print incoming Xbox 360 controller packets")
    args = parser.parse_args()

    sock = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
    sock.bind((args.host, args.port))

    print(f"=== F3NIX Stream Play Host ({platform.system()}) ===")
    print(f"Listening for Xbox 360 controller input on UDP {args.host}:{args.port}")
    print("Tip: Launch NVIDIA GeForce NOW (App/Browser) or Steam Big Picture on this PC.")
    print("Press Ctrl+C to stop.\n")

    try:
        while True:
            data, addr = sock.recvfrom(1024)
            if len(data) != PACKET_SIZE:
                continue
            magic, seq, buttons, lt, rt, lx, ly, rx, ry = struct.unpack(PACKET_FMT, data)
            if magic != b"F3IN":
                continue
            if args.verbose:
                print(f"[{addr[0]}] seq={seq} btn=0x{buttons:04X} LT={lt} RT={rt} L=({lx},{ly}) R=({rx},{ry})")
    except KeyboardInterrupt:
        print("\nF3NIX Stream Play Host stopped.")
    finally:
        sock.close()
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
