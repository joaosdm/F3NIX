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
import json
import os
import urllib.parse
import urllib.request
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path

ROOT_DIR = Path(".").resolve()
AUTH_TOKEN = ""
GITHUB_REPO = "joaosdm/F3NIX"


def fetch_latest_release_info() -> dict | None:
    """Returns {'version': str, 'size': int, 'notes': str, 'local_file': Path|None, 'download_url': str}."""
    local_dir = ROOT_DIR / ".f3nix_update"
    local_manifest = local_dir / "update.txt"
    local_xex = local_dir / "F3NIX.xex"
    if local_manifest.is_file() and local_xex.is_file():
        info = {"version": "", "size": local_xex.stat().st_size, "notes": "", "local_file": local_xex, "download_url": ""}
        for line in local_manifest.read_text(encoding="utf-8", errors="ignore").splitlines():
            if "=" in line:
                k, v = line.split("=", 1)
                k, v = k.strip().lower(), v.strip()
                if k == "version":
                    info["version"] = v.lstrip("vV")
                elif k == "notes":
                    info["notes"] = v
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


def resolve_safe(rel_path: str) -> Path | None:
    rel = urllib.parse.unquote(rel_path).lstrip("/\\")
    candidate = (ROOT_DIR / rel).resolve()
    try:
        candidate.relative_to(ROOT_DIR)
        return candidate
    except ValueError:
        return None


class CloudBridgeHandler(BaseHTTPRequestHandler):
    def _check_auth(self) -> bool:
        if not AUTH_TOKEN:
            return True
        header = self.headers.get("Authorization", "")
        if header == f"Bearer {AUTH_TOKEN}":
            return True
        self.send_response(401)
        self.end_headers()
        self.wfile.write(b"Unauthorized\n")
        return False

    def do_GET(self):
        if not self._check_auth():
            return

        parsed = urllib.parse.urlparse(self.path)
        params = urllib.parse.parse_qs(parsed.query)
        rel = params.get("path", [""])[0]

        if parsed.path == "/api/health":
            self.send_response(200)
            self.send_header("Content-Type", "text/plain")
            self.end_headers()
            self.wfile.write(b"F3NIX Cloud Bridge OK\n")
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
            remaining = length
            with target.open("wb") as f:
                while remaining > 0:
                    chunk = self.rfile.read(min(65536, remaining))
                    if not chunk:
                        break
                    f.write(chunk)
                    remaining -= len(chunk)

            self.send_response(200)
            self.send_header("Content-Type", "text/plain")
            self.end_headers()
            self.wfile.write(b"Upload OK\n")
            return

        self.send_response(404)
        self.end_headers()


def main() -> int:
    global ROOT_DIR, AUTH_TOKEN, GITHUB_REPO

    parser = argparse.ArgumentParser(description="F3NIX Cloud Bridge Server (rclone/gclone/Google Drive + OTA Updates)")
    parser.add_argument("--root", required=True, help="Root directory to serve (e.g. rclone mount or Google Drive folder)")
    parser.add_argument("--host", default="0.0.0.0", help="Bind address (default: 0.0.0.0)")
    parser.add_argument("--port", type=int, default=8080, help="HTTP port (default: 8080)")
    parser.add_argument("--token", default=os.environ.get("FENIX_CLOUD_TOKEN", ""), help="Bearer auth token (recommended)")
    parser.add_argument("--github-repo", default="joaosdm/F3NIX", help="GitHub repo for OTA updates (default: joaosdm/F3NIX)")
    args = parser.parse_args()
    GITHUB_REPO = args.github_repo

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
