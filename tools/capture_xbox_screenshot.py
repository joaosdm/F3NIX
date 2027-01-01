#!/usr/bin/env python3
"""
Captures a pixel-perfect 1280x720 screenshot from a live Xbox 360 via XBDM (TCP port 730).
Usage: python3 tools/capture_xbox_screenshot.py [output.png] [xbox_ip]
"""
import os
import re
import socket
import sys
import numpy as np
from PIL import Image


def capture_screenshot(out_path: str, xbox_ip: str = "192.168.1.12", port: int = 730) -> str:
    s = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
    s.settimeout(15)
    s.connect((xbox_ip, port))
    s.recv(1024)
    s.sendall(b"screenshot\r\n")

    resp = b""
    while resp.count(b"\r\n") < 2:
        chunk = s.recv(4096)
        if not chunk:
            break
        resp += chunk
    _, hdr_bytes, data = resp.split(b"\r\n", 2)
    hdr = hdr_bytes.decode(errors="replace")

    def get_hex(key: str) -> int:
        m = re.search(rf"{key}=0x([0-9a-fA-F]+)", hdr)
        return int(m.group(1), 16) if m else 0

    w = get_hex("width")
    h = get_hex("height")
    fb_size = get_hex("framebuffersize")

    while len(data) < fb_size:
        chunk = s.recv(65536)
        if not chunk:
            break
        data += chunk
    try:
        s.sendall(b"bye\r\n")
    except Exception:
        pass
    s.close()

    # Exact Xbox 360 XGAddress2DTiledOffset for 32bpp (logBpp = 2)
    aligned_w = (w + 31) & ~31
    y, x = np.mgrid[0:h, 0:w]
    macro = ((x >> 5) + (y >> 5) * (aligned_w >> 5)) << 9
    micro = (((x & 7) + ((y & 6) << 2)) << 2)
    offset = macro + ((micro & ~15) << 1) + (micro & 15) + ((y & 8) << 5)
    byte_off = (
        ((offset & ~511) << 3)
        + ((offset & 448) << 2)
        + (offset & 63)
        + ((y & 16) << 7)
        + (((((y & 8) >> 2) + (x >> 3)) & 3) << 6)
    )
    pix_idx = byte_off >> 2

    arr = np.frombuffer(data[:fb_size], dtype=np.uint8).reshape(-1, 4)
    rgb = arr[pix_idx][:, :, [2, 1, 0]]  # BGRA -> RGB

    os.makedirs(os.path.dirname(os.path.abspath(out_path)), exist_ok=True)
    Image.fromarray(rgb, "RGB").save(out_path, "PNG")
    return out_path


if __name__ == "__main__":
    out = sys.argv[1] if len(sys.argv) > 1 else "screenshots/01_homepage.png"
    ip = sys.argv[2] if len(sys.argv) > 2 else "192.168.1.12"
    saved = capture_screenshot(out, ip)
    print(f"Saved crisp 720p screenshot: {saved}")
