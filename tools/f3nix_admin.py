#!/usr/bin/env python3
"""
F3NIX Admin Panel — Lightweight Local/SSH-Tunnel Web UI (Python 3 stdlib only).
Bind strictly to 127.0.0.1 and access via SSH tunnel:
  ssh -L 8081:127.0.0.1:8081 <vps-alias>
"""

import argparse
import html
import io
import json
import os
import re
import zipfile
import zlib
from email.parser import BytesParser
from email.policy import default as email_default_policy
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path

DATA_DIR = Path("/data").resolve()


def _fmt_size(n: int) -> str:
    for unit in ("B", "KB", "MB", "GB"):
        if n < 1024:
            return f"{n:.0f} {unit}" if unit == "B" else f"{n:.1f} {unit}"
        n /= 1024.0
    return f"{n:.1f} TB"


def _read_ota_status() -> dict:
    d = DATA_DIR / ".f3nix_update"
    manifest = d / "update.txt"
    xex = d / "F3NIX.xex"
    if not (manifest.is_file() and xex.is_file()):
        return {"active": False}
    info = {"active": True, "version": "?", "crc32": "", "notes": "", "size": _fmt_size(xex.stat().st_size)}
    for line in manifest.read_text(encoding="utf-8", errors="ignore").splitlines():
        if "=" in line:
            k, v = line.split("=", 1)
            k = k.strip().lower()
            if k in ("version", "crc32", "notes"):
                info[k] = v.strip()
    return info


def _list_files(subdir: str, limit: int = 50) -> list[tuple[str, int]]:
    base = DATA_DIR / subdir
    if not base.is_dir():
        return []
    out: list[tuple[str, int]] = []
    for p in sorted(base.rglob("*")):
        if p.is_file() and not any(part.startswith(".") for part in p.relative_to(base).parts):
            out.append((str(p.relative_to(base)), p.stat().st_size))
            if len(out) >= limit:
                break
    return out


def _parse_multipart(content_type: str, body: bytes) -> dict[str, tuple[str, bytes]]:
    raw = f"Content-Type: {content_type}\r\nMIME-Version: 1.0\r\n\r\n".encode("utf-8") + body
    msg = BytesParser(policy=email_default_policy).parsebytes(raw)
    fields: dict[str, tuple[str, bytes]] = {}
    if msg.is_multipart():
        for part in msg.iter_parts():
            disp = part.get("Content-Disposition", "")
            m_name = re.search(r'name="([^"]+)"', disp)
            if not m_name:
                continue
            m_file = re.search(r'filename="([^"]*)"', disp)
            filename = m_file.group(1) if m_file else ""
            payload = part.get_payload(decode=True) or b""
            fields[m_name.group(1)] = (filename, payload)
    return fields


def _render_page(flash: str = "") -> bytes:
    ota = _read_ota_status()
    covers = _list_files("Covers")
    metas = _list_files("Metadata")
    store = _list_files("Store")
    saves = _list_files("Saves")

    ota_html = (
        f"<p><strong>Versao:</strong> {html.escape(ota['version'])} &nbsp;|&nbsp; "
        f"<strong>Tamanho:</strong> {html.escape(ota['size'])} &nbsp;|&nbsp; "
        f"<strong>CRC32:</strong> <code>{html.escape(ota['crc32'] or 'auto')}</code><br>"
        f"<strong>Notas:</strong> {html.escape(ota['notes'])}</p>"
        if ota["active"]
        else "<p class='muted'>Nenhum OTA local em <code>.f3nix_update/</code> (usando fallback do GitHub Releases).</p>"
    )

    def _rows(items: list[tuple[str, int]]) -> str:
        if not items:
            return "<tr><td colspan='2' class='muted'>Vazio</td></tr>"
        return "".join(
            f"<tr><td>{html.escape(name)}</td><td class='num'>{_fmt_size(sz)}</td></tr>"
            for name, sz in items
        )

    flash_html = f"<div class='flash'>{html.escape(flash)}</div>" if flash else ""
    page = f"""<!doctype html>
<html lang="pt-BR">
<head>
<meta charset="utf-8">
<title>F3NIX Admin Panel</title>
<style>
  body {{ font-family: system-ui, sans-serif; background: #0d1117; color: #e6edf3; margin: 0; padding: 24px; }}
  h1 {{ color: #ff6b2b; margin-top: 0; }}
  h2 {{ color: #f0f6fc; border-bottom: 1px solid #30363d; padding-bottom: 6px; }}
  .grid {{ display: grid; grid-template-columns: repeat(auto-fit, minmax(320px, 1fr)); gap: 18px; }}
  .card {{ background: #161b22; border: 1px solid #30363d; border-radius: 10px; padding: 16px; }}
  .flash {{ background: #1f6feb33; border: 1px solid #388bfd; padding: 10px 14px; border-radius: 8px; margin-bottom: 16px; }}
  .muted {{ color: #8b949e; }}
  input, button {{ width: 100%; box-sizing: border-box; margin: 6px 0; padding: 8px 10px; border-radius: 6px; border: 1px solid #30363d; background: #0d1117; color: #e6edf3; }}
  button {{ background: #ff6b2b; border: none; font-weight: 600; cursor: pointer; }}
  button:hover {{ background: #ff814a; }}
  table {{ width: 100%; border-collapse: collapse; font-size: 13px; }}
  td {{ padding: 4px 6px; border-bottom: 1px solid #21262d; }}
  td.num {{ text-align: right; color: #8b949e; white-space: nowrap; }}
  code {{ background: #21262d; padding: 2px 5px; border-radius: 4px; }}
</style>
</head>
<body>
  <h1>F3NIX Cloud Admin</h1>
  {flash_html}
  <div class="grid">
    <div class="card">
      <h2>Status OTA Atual</h2>
      {ota_html}
      <form method="post" action="/upload-ota" enctype="multipart/form-data">
        <input name="version" placeholder="Versao (ex: 1.0.1)" required>
        <input name="notes" placeholder="Notas da release" required>
        <input type="file" name="xex" accept=".xex" required>
        <button type="submit">Publicar OTA (F3NIX.xex)</button>
      </form>
    </div>
    <div class="card">
      <h2>Publicar Mod / Traducao (1-Click)</h2>
      <p class="muted">Envie um arquivo unico ou <code>.zip</code> (a VPS extrai automaticamente para o Xbox 360).</p>
      <form method="post" action="/upload-mod" enctype="multipart/form-data">
        <input name="name" placeholder="Nome (ex: Skyrim Traducao PT-BR)" required>
        <select name="category" style="width:100%;margin:6px 0;padding:8px;border-radius:6px;border:1px solid #30363d;background:#0d1117;color:#e6edf3;">
          <option value="Translation">Traducao (Translation)</option>
          <option value="Mod">Mod (Mod)</option>
        </select>
        <input name="title_id" placeholder="TitleID do jogo (ex: 425307E6)" pattern="[0-9A-Fa-f]{8}" required>
        <input name="install_dir" placeholder="Subpasta no jogo (ex: . ou Data)" value=".">
        <input name="description" placeholder="Descricao curta (opcional)">
        <input type="file" name="pkg" required>
        <button type="submit">Publicar Mod / Traducao na Store</button>
      </form>
    </div>
    <div class="card">
      <h2>F3NIX Store ({len(store)} arquivos)</h2>
      <form method="post" action="/upload-store" enctype="multipart/form-data">
        <input type="file" name="pkg" accept=".xex,.json" required>
        <button type="submit">Enviar pacote para /Store/</button>
      </form>
      <table>{_rows(store)}</table>
    </div>
    <div class="card">
      <h2>Capas em Cache ({len(covers)}) &amp; Metadados ({len(metas)})</h2>
      <table>{_rows(covers)}</table>
    </div>
    <div class="card">
      <h2>Cloud Saves ({len(saves)} arquivos)</h2>
      <table>{_rows(saves)}</table>
    </div>
  </div>
</body>
</html>"""
    return page.encode("utf-8")


class AdminHandler(BaseHTTPRequestHandler):
    def _send_html(self, body: bytes, code: int = 200):
        self.send_response(code)
        self.send_header("Content-Type", "text/html; charset=utf-8")
        self.send_header("Content-Length", str(len(body)))
        self.end_headers()
        self.wfile.write(body)

    def do_GET(self):
        if self.path == "/health":
            self.send_response(200)
            self.end_headers()
            self.wfile.write(b"F3NIX Admin OK\n")
            return
        self._send_html(_render_page())

    def do_POST(self):
        length = int(self.headers.get("Content-Length", "0"))
        if length <= 0 or length > 64 * 1024 * 1024:
            self._send_html(_render_page("Erro: tamanho de upload invalido."), 400)
            return
        ctype = self.headers.get("Content-Type", "")
        fields = _parse_multipart(ctype, self.rfile.read(length))

        if self.path == "/upload-ota":
            ver = fields.get("version", ("", b""))[1].decode("utf-8", errors="ignore").strip().lstrip("vV")
            notes = fields.get("notes", ("", b""))[1].decode("utf-8", errors="ignore").strip()
            xex_bytes = fields.get("xex", ("", b""))[1]
            if not ver or len(xex_bytes) < 4 or xex_bytes[:4] != b"XEX2":
                self._send_html(_render_page("Erro: arquivo nao e um binario XEX2 valido ou versao vazia."), 400)
                return
            crc = f"{zlib.crc32(xex_bytes) & 0xFFFFFFFF:08X}"
            upd_dir = DATA_DIR / ".f3nix_update"
            upd_dir.mkdir(parents=True, exist_ok=True)
            tmp_xex = upd_dir / "F3NIX.xex.tmp"
            tmp_txt = upd_dir / "update.txt.tmp"
            tmp_xex.write_bytes(xex_bytes)
            tmp_txt.write_text(f"version={ver}\ncrc32={crc}\nnotes={notes}\n", encoding="utf-8")
            os.replace(tmp_xex, upd_dir / "F3NIX.xex")
            os.replace(tmp_txt, upd_dir / "update.txt")
            self._send_html(_render_page(f"OTA v{ver} publicado com sucesso! CRC32: {crc}"))
            return

        if self.path == "/upload-mod":
            name = fields.get("name", ("", b""))[1].decode("utf-8", errors="ignore").strip()
            cat = fields.get("category", ("", b""))[1].decode("utf-8", errors="ignore").strip()
            if cat not in ("Mod", "Translation"):
                cat = "Mod"
            tid = fields.get("title_id", ("", b""))[1].decode("utf-8", errors="ignore").strip().upper()
            install_dir = fields.get("install_dir", ("", b""))[1].decode("utf-8", errors="ignore").strip() or "."
            desc = fields.get("description", ("", b""))[1].decode("utf-8", errors="ignore").strip()
            fname, data = fields.get("pkg", ("", b""))
            safe_name = Path(fname).name
            if not name or not re.fullmatch(r"[0-9A-F]{8}", tid) or not safe_name or not data:
                self._send_html(_render_page("Erro: preencha Nome, TitleID (8 hex) e selecione um arquivo."), 400)
                return

            slug = re.sub(r"[^a-z0-9]+", "_", name.lower()).strip("_")[:40] or "pack"
            pkg_id = f"{tid.lower()}_{slug}"
            sub_folder = "Translations" if cat == "Translation" else "Mods"
            store_dir = DATA_DIR / "Store"
            base_dir = store_dir / sub_folder
            base_dir.mkdir(parents=True, exist_ok=True)

            if safe_name.lower().endswith(".zip"):
                pack_dir = (base_dir / pkg_id).resolve()
                pack_dir.mkdir(parents=True, exist_ok=True)
                extracted = 0
                try:
                    with zipfile.ZipFile(io.BytesIO(data)) as zf:
                        for info in zf.infolist():
                            if info.is_dir():
                                continue
                            rel = Path(info.filename.replace("\\", "/"))
                            if rel.is_absolute() or ".." in rel.parts:
                                continue
                            out_path = (pack_dir / rel).resolve()
                            try:
                                out_path.relative_to(pack_dir)
                            except ValueError:
                                continue
                            out_path.parent.mkdir(parents=True, exist_ok=True)
                            out_path.write_bytes(zf.read(info))
                            extracted += 1
                except zipfile.BadZipFile:
                    self._send_html(_render_page("Erro: arquivo .zip invalido ou corrompido."), 400)
                    return
                if extracted == 0:
                    self._send_html(_render_page("Erro: nenhum arquivo valido encontrado no .zip."), 400)
                    return
                remote_path = f"/Store/{sub_folder}/{pkg_id}/"
                file_name = "*"
                summary = f"{extracted} arquivos extraidos"
            else:
                clean_file = re.sub(r"[^A-Za-z0-9._-]", "_", safe_name)
                dest_file = base_dir / f"{tid}_{clean_file}"
                tmp = dest_file.with_name(dest_file.name + ".tmp")
                tmp.write_bytes(data)
                os.replace(tmp, dest_file)
                remote_path = f"/Store/{sub_folder}/{dest_file.name}"
                file_name = clean_file
                summary = f"arquivo '{clean_file}' salvo"

            catalog_file = store_dir / "catalog.json"
            catalog: list[dict] = []
            if catalog_file.is_file():
                try:
                    raw = json.loads(catalog_file.read_text(encoding="utf-8"))
                    if isinstance(raw, list):
                        catalog = raw
                except Exception:
                    catalog = []
            catalog = [e for e in catalog if e.get("id") != pkg_id]
            catalog.append({
                "id": pkg_id,
                "name": name,
                "category": cat,
                "remotePath": remote_path,
                "installDir": install_dir,
                "fileName": file_name,
                "targetTitleId": tid,
                "description": desc or f"{cat} for TitleID {tid}",
            })
            tmp_cat = catalog_file.with_suffix(".json.tmp")
            tmp_cat.write_text(json.dumps(catalog, indent=2, ensure_ascii=False) + "\n", encoding="utf-8")
            os.replace(tmp_cat, catalog_file)
            self._send_html(_render_page(f"{cat} '{name}' publicado ({summary}) para TitleID {tid}!"))
            return

        if self.path == "/upload-store":
            fname, data = fields.get("pkg", ("", b""))
            safe_name = Path(fname).name
            if not safe_name or not re.fullmatch(r"[A-Za-z0-9._-]+", safe_name):
                self._send_html(_render_page("Erro: nome de arquivo invalido."), 400)
                return
            store_dir = DATA_DIR / "Store"
            store_dir.mkdir(parents=True, exist_ok=True)
            tmp = store_dir / (safe_name + ".tmp")
            tmp.write_bytes(data)
            os.replace(tmp, store_dir / safe_name)
            self._send_html(_render_page(f"Arquivo '{safe_name}' enviado para /Store/ com sucesso!"))
            return

        self.send_response(404)
        self.end_headers()


def main() -> int:
    global DATA_DIR
    parser = argparse.ArgumentParser(description="F3NIX Admin Panel (bind to 127.0.0.1)")
    parser.add_argument("--data", default="/data", help="F3NIX data directory")
    parser.add_argument("--host", default="0.0.0.0", help="Container bind host")
    parser.add_argument("--port", type=int, default=8081, help="HTTP port")
    args = parser.parse_args()
    DATA_DIR = Path(args.data).resolve()
    print(f"F3NIX Admin Panel listening on http://{args.host}:{args.port} (data: {DATA_DIR})")
    ThreadingHTTPServer((args.host, args.port), AdminHandler).serve_forever()
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
