#!/usr/bin/env python3
"""
F3NIX BYOC (Bring Your Own Cloud) Multi-User Engine
Zero external Python dependencies (Python 3 stdlib + optional `7z` for .7z/.rar).

Features:
  - TV-style 6-digit pairing codes (FNX-XXXX) at /pair
  - Per-user OAuth2 for Google Drive & Microsoft OneDrive (tokens isolated per user)
  - Virtual browsing of /GDrive/... and /OneDrive/...
  - On-demand archive extraction (.zip, .7z, .rar) into ephemeral per-user staging
    with automatic Xbox 360 destination detection (Games XEX/XBE, GOD, Emulator ROMs)
    and automatic TTL cleanup.
"""

import hashlib
import json
import os
import re
import secrets
import shutil
import subprocess
import tempfile
import threading
import time
import urllib.error
import urllib.parse
import urllib.request
import zipfile
from pathlib import Path

PUBLIC_BASE_URL = os.environ.get("F3NIX_PUBLIC_URL", "https://api.f3nix.cloud").rstrip("/")
GOOGLE_CLIENT_ID = os.environ.get("GOOGLE_CLIENT_ID", "").strip()
GOOGLE_CLIENT_SECRET = os.environ.get("GOOGLE_CLIENT_SECRET", "").strip()
ONEDRIVE_CLIENT_ID = os.environ.get("ONEDRIVE_CLIENT_ID", "").strip()
ONEDRIVE_CLIENT_SECRET = os.environ.get("ONEDRIVE_CLIENT_SECRET", "").strip()

EXTRACT_ROOT = Path(os.environ.get("F3NIX_EXTRACT_DIR", "/tmp/f3nix_extract"))
EXTRACT_TTL_SECONDS = int(os.environ.get("F3NIX_EXTRACT_TTL", "1800"))

ROM_EXT_TO_EMU = {
    ".smc": "SNES360", ".sfc": "SNES360", ".fig": "SNES360", ".swc": "SNES360",
    ".gba": "AdvanXe360", ".gb": "AdvanXe360", ".gbc": "AdvanXe360",
    ".nes": "FCE360",
    ".md": "GenesisPlusGX", ".gen": "GenesisPlusGX", ".sms": "GenesisPlusGX", ".gg": "GenesisPlusGX",
    ".z64": "Mupen64-360", ".n64": "Mupen64-360", ".v64": "Mupen64-360",
    ".bin": "PCSXR-360", ".cue": "PCSXR-360", ".pbp": "PCSXR-360", ".chd": "PCSXR-360",
    ".cso": "PPSSPP",
}


class ByocManager:
    def __init__(self, data_root: Path):
        self.data_root = data_root
        self.state_dir = data_root / "Private"
        self.state_dir.mkdir(parents=True, exist_ok=True)
        self.users_file = self.state_dir / "byoc_users.json"
        self.lock = threading.Lock()
        self.pair_sessions: dict[str, dict] = {}   # code -> session
        self.poll_index: dict[str, str] = {}       # poll_token -> code
        self.oauth_states: dict[str, dict] = {}    # state -> {code, provider, created}
        self.extract_jobs: dict[str, dict] = {}    # job_id -> {user_token, dir, files, dest_dir, category, created}
        self.users: dict[str, dict] = self._load_users()

    def _load_users(self) -> dict[str, dict]:
        if self.users_file.is_file():
            try:
                data = json.loads(self.users_file.read_text(encoding="utf-8"))
                if isinstance(data, dict):
                    return data
            except Exception:
                pass
        return {}

    def _save_users(self) -> None:
        tmp = self.users_file.with_suffix(".json.tmp")
        tmp.write_text(json.dumps(self.users, indent=2, ensure_ascii=False) + "\n", encoding="utf-8")
        os.replace(tmp, self.users_file)

    def get_user_by_token(self, token: str) -> dict | None:
        if not token:
            return None
        with self.lock:
            u = self.users.get(token)
            return dict(u) if u else None

    # ---- 1. TV-style 6-digit Pairing ----

    def start_pairing(self) -> dict:
        now = time.time()
        with self.lock:
            # Prune expired sessions (>15 min)
            for c in list(self.pair_sessions.keys()):
                if now - self.pair_sessions[c]["created"] > 900:
                    pt = self.pair_sessions[c].get("poll_token")
                    if pt:
                        self.poll_index.pop(pt, None)
                    self.pair_sessions.pop(c, None)

            digits = "".join(str(secrets.randbelow(10)) for _ in range(4))
            code = f"FNX-{digits}"
            poll_token = secrets.token_urlsafe(18)
            self.pair_sessions[code] = {
                "code": code,
                "poll_token": poll_token,
                "status": "PENDING",
                "user_token": "",
                "provider": "",
                "email": "",
                "created": now,
            }
            self.poll_index[poll_token] = code
            return {
                "code": code,
                "poll_token": poll_token,
                "pair_url": f"{PUBLIC_BASE_URL}/pair",
            }

    def poll_pairing(self, poll_token: str) -> dict:
        with self.lock:
            code = self.poll_index.get(poll_token)
            if not code or code not in self.pair_sessions:
                return {"status": "EXPIRED"}
            s = self.pair_sessions[code]
            return {
                "status": s["status"],
                "user_token": s["user_token"],
                "provider": s["provider"],
                "email": s["email"],
            }

    def _complete_pairing(self, code: str, provider: str, access_token: str, refresh_token: str, expires_in: int, email: str) -> bool:
        with self.lock:
            s = self.pair_sessions.get(code.upper().strip())
            if not s:
                return False
            user_token = "fnx_" + secrets.token_urlsafe(24)
            self.users[user_token] = {
                "token": user_token,
                "provider": provider,
                "access_token": access_token,
                "refresh_token": refresh_token,
                "expires_at": time.time() + max(60, int(expires_in or 3600)) - 60,
                "email": email,
                "created_at": time.time(),
            }
            self._save_users()
            s["status"] = "PAIRED"
            s["user_token"] = user_token
            s["provider"] = provider
            s["email"] = email
            return True

    # ---- 2. OAuth2 Start & Callback (Google Drive & OneDrive) ----

    def build_oauth_redirect(self, provider: str, code: str) -> tuple[str | None, str]:
        code = code.upper().strip()
        with self.lock:
            if code not in self.pair_sessions:
                return None, "Codigo de pareamento invalido ou expirado. Gere um novo codigo no Xbox 360."
            state = secrets.token_urlsafe(16)
            self.oauth_states[state] = {"code": code, "provider": provider, "created": time.time()}

        if provider == "google":
            if not GOOGLE_CLIENT_ID or not GOOGLE_CLIENT_SECRET:
                return None, "Google Drive OAuth2 ainda nao configurado no .env da VPS (GOOGLE_CLIENT_ID / GOOGLE_CLIENT_SECRET)."
            params = urllib.parse.urlencode({
                "client_id": GOOGLE_CLIENT_ID,
                "redirect_uri": f"{PUBLIC_BASE_URL}/oauth/google/callback",
                "response_type": "code",
                "scope": "https://www.googleapis.com/auth/drive.readonly email",
                "access_type": "offline",
                "prompt": "consent",
                "state": state,
            })
            return f"https://accounts.google.com/o/oauth2/v2/auth?{params}", ""

        if provider == "onedrive":
            if not ONEDRIVE_CLIENT_ID or not ONEDRIVE_CLIENT_SECRET:
                return None, "OneDrive OAuth2 ainda nao configurado no .env da VPS (ONEDRIVE_CLIENT_ID / ONEDRIVE_CLIENT_SECRET)."
            params = urllib.parse.urlencode({
                "client_id": ONEDRIVE_CLIENT_ID,
                "redirect_uri": f"{PUBLIC_BASE_URL}/oauth/onedrive/callback",
                "response_type": "code",
                "scope": "offline_access Files.Read User.Read",
                "state": state,
            })
            return f"https://login.microsoftonline.com/common/oauth2/v2.0/authorize?{params}", ""

        return None, "Provedor desconhecido."

    def handle_oauth_callback(self, provider: str, auth_code: str, state: str) -> tuple[bool, str]:
        with self.lock:
            st = self.oauth_states.pop(state, None)
        if not st or st.get("provider") != provider:
            return False, "Sessao OAuth invalida ou expirada. Tente novamente."
        pair_code = st["code"]

        try:
            if provider == "google":
                data = urllib.parse.urlencode({
                    "code": auth_code,
                    "client_id": GOOGLE_CLIENT_ID,
                    "client_secret": GOOGLE_CLIENT_SECRET,
                    "redirect_uri": f"{PUBLIC_BASE_URL}/oauth/google/callback",
                    "grant_type": "authorization_code",
                }).encode("utf-8")
                req = urllib.request.Request("https://oauth2.googleapis.com/token", data=data, method="POST")
                with urllib.request.urlopen(req, timeout=20) as resp:
                    tok = json.loads(resp.read().decode("utf-8"))
                access_token = tok["access_token"]
                refresh_token = tok.get("refresh_token", "")
                expires_in = tok.get("expires_in", 3600)
                email = self._fetch_google_email(access_token)
                ok = self._complete_pairing(pair_code, "google", access_token, refresh_token, expires_in, email)
                return (ok, f"Google Drive conectado ({email or 'OK'})! Pode voltar para o seu Xbox 360." if ok else "Codigo expirado.")

            if provider == "onedrive":
                data = urllib.parse.urlencode({
                    "code": auth_code,
                    "client_id": ONEDRIVE_CLIENT_ID,
                    "client_secret": ONEDRIVE_CLIENT_SECRET,
                    "redirect_uri": f"{PUBLIC_BASE_URL}/oauth/onedrive/callback",
                    "grant_type": "authorization_code",
                }).encode("utf-8")
                req = urllib.request.Request("https://login.microsoftonline.com/common/oauth2/v2.0/token", data=data, method="POST")
                with urllib.request.urlopen(req, timeout=20) as resp:
                    tok = json.loads(resp.read().decode("utf-8"))
                access_token = tok["access_token"]
                refresh_token = tok.get("refresh_token", "")
                expires_in = tok.get("expires_in", 3600)
                email = self._fetch_onedrive_email(access_token)
                ok = self._complete_pairing(pair_code, "onedrive", access_token, refresh_token, expires_in, email)
                return (ok, f"OneDrive conectado ({email or 'OK'})! Pode voltar para o seu Xbox 360." if ok else "Codigo expirado.")
        except Exception as exc:
            return False, f"Erro ao autenticar com {provider}: {exc}"

        return False, "Provedor nao suportado."

    def _fetch_google_email(self, access_token: str) -> str:
        try:
            req = urllib.request.Request(
                "https://www.googleapis.com/oauth2/v2/userinfo",
                headers={"Authorization": f"Bearer {access_token}"},
            )
            with urllib.request.urlopen(req, timeout=10) as r:
                return json.loads(r.read().decode("utf-8")).get("email", "")
        except Exception:
            return ""

    def _fetch_onedrive_email(self, access_token: str) -> str:
        try:
            req = urllib.request.Request(
                "https://graph.microsoft.com/v1.0/me",
                headers={"Authorization": f"Bearer {access_token}"},
            )
            with urllib.request.urlopen(req, timeout=10) as r:
                d = json.loads(r.read().decode("utf-8"))
                return d.get("userPrincipalName") or d.get("mail") or ""
        except Exception:
            return ""

    def _ensure_valid_access_token(self, user_token: str) -> tuple[str, str]:
        with self.lock:
            u = self.users.get(user_token)
            if not u:
                raise PermissionError("Invalid user token")
            provider = u["provider"]
            if time.time() < u.get("expires_at", 0) and u.get("access_token"):
                return provider, u["access_token"]
            refresh_token = u.get("refresh_token", "")

        if not refresh_token:
            raise PermissionError("Token expired and no refresh_token available")

        if provider == "google":
            data = urllib.parse.urlencode({
                "client_id": GOOGLE_CLIENT_ID,
                "client_secret": GOOGLE_CLIENT_SECRET,
                "refresh_token": refresh_token,
                "grant_type": "refresh_token",
            }).encode("utf-8")
            req = urllib.request.Request("https://oauth2.googleapis.com/token", data=data, method="POST")
        else:
            data = urllib.parse.urlencode({
                "client_id": ONEDRIVE_CLIENT_ID,
                "client_secret": ONEDRIVE_CLIENT_SECRET,
                "refresh_token": refresh_token,
                "grant_type": "refresh_token",
            }).encode("utf-8")
            req = urllib.request.Request("https://login.microsoftonline.com/common/oauth2/v2.0/token", data=data, method="POST")

        with urllib.request.urlopen(req, timeout=20) as resp:
            tok = json.loads(resp.read().decode("utf-8"))
        new_access = tok["access_token"]
        expires_in = tok.get("expires_in", 3600)
        with self.lock:
            if user_token in self.users:
                self.users[user_token]["access_token"] = new_access
                self.users[user_token]["expires_at"] = time.time() + max(60, int(expires_in)) - 60
                if tok.get("refresh_token"):
                    self.users[user_token]["refresh_token"] = tok["refresh_token"]
                self._save_users()
        return provider, new_access

    # ---- 3. Virtual Cloud Browsing (/GDrive/... & /OneDrive/...) ----

    def _gdrive_resolve_id(self, access_token: str, rel_parts: list[str]) -> tuple[str, dict | None]:
        cur_id = "root"
        cur_meta = None
        for part in rel_parts:
            safe_name = part.replace("'", "\\'")
            q = f"'{cur_id}' in parents and name = '{safe_name}' and trashed = false"
            url = "https://www.googleapis.com/drive/v3/files?" + urllib.parse.urlencode({
                "q": q,
                "fields": "files(id,name,mimeType,size)",
                "pageSize": "5",
            })
            req = urllib.request.Request(url, headers={"Authorization": f"Bearer {access_token}"})
            with urllib.request.urlopen(req, timeout=20) as r:
                files = json.loads(r.read().decode("utf-8")).get("files", [])
            if not files:
                return "", None
            cur_meta = files[0]
            cur_id = cur_meta["id"]
        return cur_id, cur_meta

    def list_user_cloud(self, user_token: str, virtual_path: str) -> list[tuple[str, int, str]]:
        """Returns list of (kind 'D'|'F', size, name)."""
        provider, access_token = self._ensure_valid_access_token(user_token)
        clean = "/" + virtual_path.strip("/")
        parts = [p for p in clean.split("/") if p]

        if not parts:
            root_name = "GDrive" if provider == "google" else "OneDrive"
            return [("D", 0, root_name)]

        # Strip leading provider prefix if present
        if parts[0].lower() in ("gdrive", "onedrive"):
            parts = parts[1:]

        if provider == "google":
            folder_id, _ = self._gdrive_resolve_id(access_token, parts)
            if not folder_id:
                return []
            q = f"'{folder_id}' in parents and trashed = false"
            url = "https://www.googleapis.com/drive/v3/files?" + urllib.parse.urlencode({
                "q": q,
                "fields": "files(id,name,mimeType,size)",
                "orderBy": "folder,name",
                "pageSize": "200",
            })
            req = urllib.request.Request(url, headers={"Authorization": f"Bearer {access_token}"})
            with urllib.request.urlopen(req, timeout=20) as r:
                files = json.loads(r.read().decode("utf-8")).get("files", [])
            out = []
            for f in files:
                is_dir = f.get("mimeType") == "application/vnd.google-apps.folder"
                out.append(("D" if is_dir else "F", 0 if is_dir else int(f.get("size", 0) or 0), f["name"]))
            return out

        if provider == "onedrive":
            if parts:
                encoded = urllib.parse.quote("/".join(parts))
                url = f"https://graph.microsoft.com/v1.0/me/drive/root:/{encoded}:/children?$top=200"
            else:
                url = "https://graph.microsoft.com/v1.0/me/drive/root/children?$top=200"
            req = urllib.request.Request(url, headers={"Authorization": f"Bearer {access_token}"})
            with urllib.request.urlopen(req, timeout=20) as r:
                items = json.loads(r.read().decode("utf-8")).get("value", [])
            out = []
            for it in items:
                is_dir = "folder" in it
                out.append(("D" if is_dir else "F", 0 if is_dir else int(it.get("size", 0) or 0), it["name"]))
            out.sort(key=lambda x: (0 if x[0] == "D" else 1, x[2].lower()))
            return out

        return []

    def open_user_cloud_file(self, user_token: str, virtual_path: str):
        """Returns (http_response_stream, filename, size_bytes) for streaming a cloud file."""
        provider, access_token = self._ensure_valid_access_token(user_token)
        parts = [p for p in virtual_path.strip("/").split("/") if p]
        if parts and parts[0].lower() in ("gdrive", "onedrive"):
            parts = parts[1:]
        if not parts:
            raise FileNotFoundError("Empty path")

        if provider == "google":
            fid, meta = self._gdrive_resolve_id(access_token, parts)
            if not fid or not meta:
                raise FileNotFoundError(virtual_path)
            url = f"https://www.googleapis.com/drive/v3/files/{fid}?alt=media"
            req = urllib.request.Request(url, headers={"Authorization": f"Bearer {access_token}"})
            resp = urllib.request.urlopen(req, timeout=120)
            return resp, meta["name"], int(meta.get("size", 0) or 0)

        if provider == "onedrive":
            encoded = urllib.parse.quote("/".join(parts))
            url = f"https://graph.microsoft.com/v1.0/me/drive/root:/{encoded}:/content"
            req = urllib.request.Request(url, headers={"Authorization": f"Bearer {access_token}"})
            resp = urllib.request.urlopen(req, timeout=120)
            sz = int(resp.headers.get("Content-Length", "0") or 0)
            return resp, parts[-1], sz

        raise FileNotFoundError(virtual_path)

    # ---- 4. On-Demand Archive Extraction (.zip, .7z, .rar) ----

    def cleanup_expired_extractions(self) -> None:
        now = time.time()
        with self.lock:
            expired = [jid for jid, j in self.extract_jobs.items() if now - j["created"] > EXTRACT_TTL_SECONDS]
            for jid in expired:
                j = self.extract_jobs.pop(jid, None)
                if j:
                    shutil.rmtree(j["dir"], ignore_errors=True)

    def _clean_game_folder_name(self, raw: str) -> str:
        name = re.sub(r"\.(zip|7z|rar)$", "", raw, flags=re.I)
        name = re.sub(r"\([^)]*\)|\[[^\]]*\]", " ", name)
        name = re.sub(r"[^A-Za-z0-9 _-]+", " ", name)
        name = re.sub(r"\s+", " ", name).strip()
        return name[:42] or "CloudGame"

    def extract_archive_for_user(self, user_token: str, virtual_path: str) -> dict:
        self.cleanup_expired_extractions()
        resp, filename, _ = self.open_user_cloud_file(user_token, virtual_path)
        job_id = secrets.token_hex(8)
        job_root = EXTRACT_ROOT / job_id
        job_root.mkdir(parents=True, exist_ok=True)
        archive_path = job_root / filename
        out_dir = job_root / "extracted"
        out_dir.mkdir(parents=True, exist_ok=True)

        try:
            with resp, open(archive_path, "wb") as fp:
                shutil.copyfileobj(resp, fp, length=262144)

            ext = archive_path.suffix.lower()
            if ext == ".zip":
                with zipfile.ZipFile(archive_path, "r") as z:
                    z.extractall(out_dir)
            elif ext in (".7z", ".rar"):
                seven_z = shutil.which("7z") or shutil.which("7zz") or shutil.which("7za")
                if not seven_z:
                    raise RuntimeError("7z nao instalado no container para extrair .7z/.rar")
                subprocess.run([seven_z, "x", "-y", f"-o{out_dir}", str(archive_path)], check=True, stdout=subprocess.DEVNULL)
            else:
                raise RuntimeError(f"Formato nao suportado para extracao: {ext}")
        finally:
            archive_path.unlink(missing_ok=True)

        # Auto-locate game root inside extracted tree (folder containing default.xex / default.xbe)
        content_root = out_dir
        category = "Games"
        dest_dir = f"Hdd1:\\Games\\{self._clean_game_folder_name(filename)}"

        xex_hits = list(out_dir.rglob("default.xex")) + list(out_dir.rglob("default.xbe"))
        if xex_hits:
            content_root = xex_hits[0].parent
            if content_root.name and content_root != out_dir:
                dest_dir = f"Hdd1:\\Games\\{self._clean_game_folder_name(content_root.name)}"
        else:
            # Check if archive contains emulator ROMs
            all_f = [p for p in out_dir.rglob("*") if p.is_file()]
            for f in all_f:
                emu = ROM_EXT_TO_EMU.get(f.suffix.lower())
                if emu:
                    category = "Emulators"
                    dest_dir = f"Hdd1:\\Emuladores\\{emu}\\Roms"
                    content_root = f.parent
                    break

        rel_files = []
        total_bytes = 0
        for f in sorted(content_root.rglob("*")):
            if f.is_file():
                rel = f.relative_to(content_root).as_posix()
                rel_files.append(rel)
                total_bytes += f.stat().st_size

        with self.lock:
            self.extract_jobs[job_id] = {
                "user_token": user_token,
                "dir": job_root,
                "content_root": content_root,
                "files": rel_files,
                "dest_dir": dest_dir,
                "category": category,
                "total_bytes": total_bytes,
                "created": time.time(),
            }

        return {
            "job_id": job_id,
            "dest_dir": dest_dir,
            "category": category,
            "file_count": len(rel_files),
            "total_bytes": total_bytes,
        }

    def get_extract_job(self, user_token: str, job_id: str) -> dict | None:
        with self.lock:
            j = self.extract_jobs.get(job_id)
            if not j or j["user_token"] != user_token:
                return None
            return j

    def delete_extract_job(self, user_token: str, job_id: str) -> None:
        with self.lock:
            j = self.extract_jobs.get(job_id)
            if j and j["user_token"] == user_token:
                self.extract_jobs.pop(job_id, None)
                shutil.rmtree(j["dir"], ignore_errors=True)

    # ---- 5. Responsive Web Pairing UI (/pair) ----

    def render_pair_html(self, message: str = "", is_error: bool = False) -> bytes:
        g_ready = bool(GOOGLE_CLIENT_ID and GOOGLE_CLIENT_SECRET)
        o_ready = bool(ONEDRIVE_CLIENT_ID and ONEDRIVE_CLIENT_SECRET)
        banner = ""
        if message:
            bg = "#7f1d1d" if is_error else "#14532d"
            banner = f'<div style="background:{bg};padding:14px 16px;border-radius:10px;margin-bottom:18px;font-size:15px;">{message}</div>'

        html = f"""<!doctype html>
<html lang="pt-BR">
<head>
<meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>F3NIX Cloud — Conectar Minha Nuvem</title>
<style>
  body{{margin:0;background:#0a0c10;color:#f8fafc;font-family:-apple-system,BlinkMacSystemFont,Segoe UI,Roboto,sans-serif;display:flex;min-height:100vh;align-items:center;justify-content:center;padding:20px;box-sizing:border-box}}
  .card{{width:100%;max-width:440px;background:#111827;border:1px solid #1f2937;border-radius:18px;padding:28px;box-shadow:0 20px 50px rgba(0,0,0,.55)}}
  h1{{margin:0 0 8px;font-size:24px;color:#38bdf8}}
  p{{margin:0 0 20px;color:#94a3b8;font-size:14px;line-height:1.5}}
  label{{display:block;font-size:13px;color:#cbd5e1;margin-bottom:6px;font-weight:600}}
  input{{width:100%;padding:14px;border-radius:10px;border:1px solid #334155;background:#0f172a;color:#fff;font-size:20px;letter-spacing:3px;text-transform:uppercase;text-align:center;box-sizing:border-box;margin-bottom:18px}}
  .btn{{display:block;width:100%;padding:14px;border:none;border-radius:10px;font-size:15px;font-weight:700;cursor:pointer;margin-bottom:10px;color:#fff}}
  .btn-g{{background:#2563eb}} .btn-o{{background:#0284c7}}
  .btn:disabled{{opacity:.45;cursor:not-allowed}}
  .note{{font-size:12px;color:#64748b;margin-top:12px;text-align:center}}
</style>
</head>
<body>
<div class="card">
  <h1>F3NIX Cloud</h1>
  <p>Conecte a <b>sua própria nuvem</b> (Google Drive ou OneDrive) ao seu Xbox 360 com privacidade total. Seus arquivos ficam acessíveis apenas no seu console.</p>
  {banner}
  <form method="GET" action="/oauth/google/start">
    <label for="code">Código exibido no Xbox 360</label>
    <input id="code" name="code" placeholder="FNX-0000" maxlength="10" required>
    <button class="btn btn-g" type="submit" {'disabled' if not g_ready else ''}>Conectar com Google Drive {'(Configure .env)' if not g_ready else ''}</button>
    <button class="btn btn-o" type="submit" formaction="/oauth/onedrive/start" {'disabled' if not o_ready else ''}>Conectar com OneDrive {'(Configure .env)' if not o_ready else ''}</button>
  </form>
  <div class="note">Suporta pastas, XEX, XBE, ROMs e extração automática de .zip, .7z e .rar.</div>
</div>
</body></html>"""
        return html.encode("utf-8")
