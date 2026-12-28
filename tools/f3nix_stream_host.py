#!/usr/bin/env python3
"""
F3NIX Stream Play Host — PC Relay (Windows & Linux)
Stream NVIDIA GeForce NOW, Steam, Epic Games, or any PC game to your Xbox 360 at 720p 60 FPS.

Receives ultra-low-latency UDP controller packets ("F3IN", 20 bytes) from the Xbox 360
on port 47990 and injects them as a real virtual Xbox 360 gamepad on the PC:
  - Windows: pip install vgamepad  (requires ViGEmBus driver)
  - Linux:   pip install evdev     (requires /dev/uinput access)
Falls back gracefully to monitor mode if no virtual gamepad backend is installed.

Usage:
  python3 tools/f3nix_stream_host.py --port 47990
"""

import argparse
import platform
import socket
import struct

PACKET_FMT = "<4sIHBBhhhh"
PACKET_SIZE = struct.calcsize(PACKET_FMT)

# Standard XInput button bitmasks
XINPUT_DPAD_UP        = 0x0001
XINPUT_DPAD_DOWN      = 0x0002
XINPUT_DPAD_LEFT      = 0x0004
XINPUT_DPAD_RIGHT     = 0x0008
XINPUT_START          = 0x0010
XINPUT_BACK           = 0x0020
XINPUT_LEFT_THUMB     = 0x0040
XINPUT_RIGHT_THUMB    = 0x0080
XINPUT_LEFT_SHOULDER  = 0x0100
XINPUT_RIGHT_SHOULDER = 0x0200
XINPUT_A              = 0x1000
XINPUT_B              = 0x2000
XINPUT_X              = 0x4000
XINPUT_Y              = 0x8000


class VirtualGamepad:
    """Cross-platform virtual Xbox 360 controller (vgamepad on Windows, evdev/uinput on Linux)."""

    def __init__(self, enabled: bool = True):
        self.backend = "none"
        self._pad = None
        if not enabled:
            return

        system = platform.system()
        if system == "Windows":
            try:
                import vgamepad as vg  # type: ignore
                self._vg = vg
                self._pad = vg.VX360Gamepad()
                self.backend = "vgamepad (ViGEmBus)"
            except Exception:
                self.backend = "none"
        elif system == "Linux":
            try:
                import evdev  # type: ignore
                from evdev import UInput, ecodes, AbsInfo  # type: ignore
                self._ecodes = ecodes
                caps = {
                    ecodes.EV_KEY: [
                        ecodes.BTN_SOUTH, ecodes.BTN_EAST, ecodes.BTN_WEST, ecodes.BTN_NORTH,
                        ecodes.BTN_TL, ecodes.BTN_TR, ecodes.BTN_SELECT, ecodes.BTN_START,
                        ecodes.BTN_THUMBL, ecodes.BTN_THUMBR,
                    ],
                    ecodes.EV_ABS: [
                        (ecodes.ABS_X, AbsInfo(0, -32768, 32767, 16, 128, 0)),
                        (ecodes.ABS_Y, AbsInfo(0, -32768, 32767, 16, 128, 0)),
                        (ecodes.ABS_RX, AbsInfo(0, -32768, 32767, 16, 128, 0)),
                        (ecodes.ABS_RY, AbsInfo(0, -32768, 32767, 16, 128, 0)),
                        (ecodes.ABS_Z, AbsInfo(0, 0, 255, 0, 0, 0)),
                        (ecodes.ABS_RZ, AbsInfo(0, 0, 255, 0, 0, 0)),
                        (ecodes.ABS_HAT0X, AbsInfo(0, -1, 1, 0, 0, 0)),
                        (ecodes.ABS_HAT0Y, AbsInfo(0, -1, 1, 0, 0, 0)),
                    ],
                }
                self._pad = UInput(caps, name="F3NIX Virtual Xbox 360 Controller", vendor=0x045E, product=0x028E)
                self.backend = "evdev (uinput)"
            except Exception:
                self.backend = "none"

    def update(self, buttons: int, lt: int, rt: int, lx: int, ly: int, rx: int, ry: int) -> None:
        if self._pad is None:
            return

        if self.backend.startswith("vgamepad"):
            vg = self._vg
            mapping = [
                (XINPUT_DPAD_UP, vg.XUSB_BUTTON.XUSB_GAMEPAD_DPAD_UP),
                (XINPUT_DPAD_DOWN, vg.XUSB_BUTTON.XUSB_GAMEPAD_DPAD_DOWN),
                (XINPUT_DPAD_LEFT, vg.XUSB_BUTTON.XUSB_GAMEPAD_DPAD_LEFT),
                (XINPUT_DPAD_RIGHT, vg.XUSB_BUTTON.XUSB_GAMEPAD_DPAD_RIGHT),
                (XINPUT_START, vg.XUSB_BUTTON.XUSB_GAMEPAD_START),
                (XINPUT_BACK, vg.XUSB_BUTTON.XUSB_GAMEPAD_BACK),
                (XINPUT_LEFT_THUMB, vg.XUSB_BUTTON.XUSB_GAMEPAD_LEFT_THUMB),
                (XINPUT_RIGHT_THUMB, vg.XUSB_BUTTON.XUSB_GAMEPAD_RIGHT_THUMB),
                (XINPUT_LEFT_SHOULDER, vg.XUSB_BUTTON.XUSB_GAMEPAD_LEFT_SHOULDER),
                (XINPUT_RIGHT_SHOULDER, vg.XUSB_BUTTON.XUSB_GAMEPAD_RIGHT_SHOULDER),
                (XINPUT_A, vg.XUSB_BUTTON.XUSB_GAMEPAD_A),
                (XINPUT_B, vg.XUSB_BUTTON.XUSB_GAMEPAD_B),
                (XINPUT_X, vg.XUSB_BUTTON.XUSB_GAMEPAD_X),
                (XINPUT_Y, vg.XUSB_BUTTON.XUSB_GAMEPAD_Y),
            ]
            for mask, btn in mapping:
                if buttons & mask:
                    self._pad.press_button(button=btn)
                else:
                    self._pad.release_button(button=btn)
            self._pad.left_trigger(value=lt)
            self._pad.right_trigger(value=rt)
            self._pad.left_joystick(x_value=lx, y_value=ly)
            self._pad.right_joystick(x_value=rx, y_value=ry)
            self._pad.update()

        elif self.backend.startswith("evdev"):
            ec = self._ecodes
            btn_map = [
                (XINPUT_A, ec.BTN_SOUTH), (XINPUT_B, ec.BTN_EAST),
                (XINPUT_X, ec.BTN_WEST), (XINPUT_Y, ec.BTN_NORTH),
                (XINPUT_LEFT_SHOULDER, ec.BTN_TL), (XINPUT_RIGHT_SHOULDER, ec.BTN_TR),
                (XINPUT_BACK, ec.BTN_SELECT), (XINPUT_START, ec.BTN_START),
                (XINPUT_LEFT_THUMB, ec.BTN_THUMBL), (XINPUT_RIGHT_THUMB, ec.BTN_THUMBR),
            ]
            for mask, code in btn_map:
                self._pad.write(ec.EV_KEY, code, 1 if (buttons & mask) else 0)
            hat_x = (-1 if (buttons & XINPUT_DPAD_LEFT) else 0) + (1 if (buttons & XINPUT_DPAD_RIGHT) else 0)
            hat_y = (-1 if (buttons & XINPUT_DPAD_UP) else 0) + (1 if (buttons & XINPUT_DPAD_DOWN) else 0)
            self._pad.write(ec.EV_ABS, ec.ABS_HAT0X, hat_x)
            self._pad.write(ec.EV_ABS, ec.ABS_HAT0Y, hat_y)
            self._pad.write(ec.EV_ABS, ec.ABS_X, lx)
            self._pad.write(ec.EV_ABS, ec.ABS_Y, -ly if ly > -32768 else 32767)
            self._pad.write(ec.EV_ABS, ec.ABS_RX, rx)
            self._pad.write(ec.EV_ABS, ec.ABS_RY, -ry if ry > -32768 else 32767)
            self._pad.write(ec.EV_ABS, ec.ABS_Z, lt)
            self._pad.write(ec.EV_ABS, ec.ABS_RZ, rt)
            self._pad.syn()

    def close(self) -> None:
        if self._pad is not None and self.backend.startswith("evdev"):
            self._pad.close()
        self._pad = None


def main() -> int:
    parser = argparse.ArgumentParser(description="F3NIX Stream Play Host (GeForce NOW / PC Gaming Relay)")
    parser.add_argument("--host", default="0.0.0.0", help="Bind IP (default: 0.0.0.0)")
    parser.add_argument("--port", type=int, default=47990, help="UDP controller input port (default: 47990)")
    parser.add_argument("--no-gamepad", action="store_true", help="Disable virtual gamepad injection (monitor only)")
    parser.add_argument("--verbose", action="store_true", help="Print incoming Xbox 360 controller packets")
    args = parser.parse_args()

    gamepad = VirtualGamepad(enabled=not args.no_gamepad)
    sock = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
    sock.bind((args.host, args.port))

    print(f"=== F3NIX Stream Play Host ({platform.system()}) ===")
    print(f"Listening for Xbox 360 controller input on UDP {args.host}:{args.port}")
    print(f"Virtual Gamepad Backend: {gamepad.backend}")
    if gamepad.backend == "none" and not args.no_gamepad:
        hint = "pip install vgamepad" if platform.system() == "Windows" else "pip install evdev"
        print(f"Note: Running in monitor mode. For real Steam/GeForce NOW input, install: {hint}")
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
            gamepad.update(buttons, lt, rt, lx, ly, rx, ry)
            if args.verbose:
                print(f"[{addr[0]}] seq={seq} btn=0x{buttons:04X} LT={lt} RT={rt} L=({lx},{ly}) R=({rx},{ry})")
    except KeyboardInterrupt:
        print("\nF3NIX Stream Play Host stopped.")
    finally:
        gamepad.close()
        sock.close()
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
