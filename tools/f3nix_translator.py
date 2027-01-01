#!/usr/bin/env python3
"""
F3NIX Automated PT-BR Subtitle & Localization Pipeline (Zero external dependencies)

Translates extracted Xbox 360 game subtitle/UI files offline on the VPS using
Google Gemini with MEDIUM reasoning budget and strict placeholder/context validation,
then packages the verified output directly into /data/Store/Translations/<TITLEID>/
and registers it in /data/Store/catalog.json.

Supported formats:
  - .json (dict {id: text} or list [{"id", "text", "context?", "max_chars?"}])
  - .ini / .int / .loc (Unreal Engine 3 Key="Value" or Key=Value)
  - .srt (SubRip subtitles — preserves indices & timecodes)
  - .csv (columns: id,text[,context,max_chars])
  - .txt (line-by-line plain text)
"""

import argparse
import csv
import hashlib
import io
import json
import os
import re
import sys
import time
import unicodedata
import urllib.request
from pathlib import Path

GEMINI_API_KEY = os.environ.get("GEMINI_API_KEY", "").strip()
GEMINI_MODEL = os.environ.get("F3NIX_TRANSLATOR_MODEL", "gemini-3.5-flash").strip()
GEMINI_FALLBACK_MODELS = [
    m.strip()
    for m in os.environ.get("F3NIX_TRANSLATOR_FALLBACKS", "gemini-3-flash-preview,gemini-3.5-flash-lite").split(",")
    if m.strip()
]
THINKING_LEVEL = os.environ.get("F3NIX_TRANSLATOR_THINKING_LEVEL", "MEDIUM").strip().upper()
BATCH_SIZE = int(os.environ.get("F3NIX_TRANSLATOR_BATCH_SIZE", "35"))
SLEEP_BETWEEN_BATCHES = float(os.environ.get("F3NIX_TRANSLATOR_SLEEP", "2.0"))

# Tokens that MUST be preserved 1-to-1 in every translated string
TOKEN_PATTERN = re.compile(
    r"(?:"
    r"%(?:\d+\$)?[-+0 #]*(?:\d+)?(?:\.\d+)?[hlL]?[diuoxXfFeEgGaAcspn%]"  # printf: %s, %d, %.1f, %1$s
    r"|\{[^{}\s]{1,32}\}"                                                # braces: {0}, {player}
    r"|~[A-Za-z0-9_]+~"                                                  # Rockstar/RAGE: ~r~, ~INPUT_JUMP~
    r"|</?[A-Za-z][A-Za-z0-9]*(?:\s+[^<>]{0,80})?/?>"                    # HTML/XML tags: <font ...>, <br/>
    r"|\[/?[A-Za-z][A-Za-z0-9_=#: -]{0,40}\]"                            # BBCode/engine tags: [color=red]
    r"|\\[nrt]"                                                          # escaped newlines/tabs
    r")"
)


def extract_tokens(text: str) -> list[str]:
    return sorted(TOKEN_PATTERN.findall(text))


def strip_accents_ascii(text: str) -> str:
    nfkd = unicodedata.normalize("NFKD", text)
    return "".join(ch for ch in nfkd if not unicodedata.combining(ch))


def sha256_text(text: str) -> str:
    return hashlib.sha256(text.encode("utf-8")).hexdigest()


def load_game_metadata(data_root: Path, title_id: str) -> dict:
    meta = {"title": f"Title {title_id}", "genre": "Action", "description": ""}
    meta_file = data_root / "Metadata" / f"{title_id.upper()}.txt"
    if meta_file.is_file():
        for line in meta_file.read_text(encoding="utf-8", errors="ignore").splitlines():
            if "=" in line:
                k, v = line.split("=", 1)
                k = k.strip().lower()
                if k in meta and v.strip():
                    meta[k] = v.strip()
    return meta


def build_system_prompt(meta: dict, glossary: dict, ascii_safe: bool) -> str:
    glossary_block = ""
    if glossary:
        pairs = "\n".join(f"  - {k} => {v}" for k, v in sorted(glossary.items()))
        glossary_block = f"\nGLOSSARIO OBRIGATORIO (siga exatamente):\n{pairs}\n"

    accent_rule = (
        "6. FONTE SEM ACENTOS (ASCII-SAFE): NAO use acentos nem cedilha (use a, e, i, o, u, c sem diacriticos)."
        if ascii_safe
        else "6. Use Portugues do Brasil natural, fluido e com acentuacao correta."
    )

    return (
        "Voce e um localizador profissional de jogos de Xbox 360 (Ingles -> Portugues do Brasil).\n"
        f"JOGO: {meta.get('title', 'Xbox 360 Game')}\n"
        f"GENERO: {meta.get('genre', 'Game')}\n"
        f"CONTEXTO: {meta.get('description', '')[:400]}\n"
        f"{glossary_block}\n"
        "REGRAS RIGIDAS (OBRIGATORIAS — QUALQUER VIOLACAO QUEBRA O JOGO):\n"
        "1. Preserve TODOS os placeholders e tags EXATAMENTE como aparecem no original, na mesma quantidade: "
        "%s, %d, %.1f, {0}, {var}, ~r~, ~INPUT_...~, <tag>, [tag], \\n, \\t.\n"
        "2. Nunca traduza nomes proprios de personagens, cidades ou marcas consagradas, salvo se indicado no glossario.\n"
        "3. Mantenha o tom, registro e concisao do original (menus e HUD devem ser curtos para nao estourar a tela).\n"
        "4. Se um item informar max_chars > 0, sua traducao NAO pode ultrapassar max_chars caracteres.\n"
        "5. Retorne EXCLUSIVAMENTE um JSON objeto valido no formato {\"translations\": {\"<id>\": \"<texto traduzido>\"}}.\n"
        f"{accent_rule}\n"
    )


def call_gemini_batch(
    batch: list[dict],
    system_prompt: str,
    api_key: str,
    model: str,
    thinking_level: str,
    extra_feedback: str = "",
) -> dict[str, str]:
    payload_items = []
    for item in batch:
        entry = {"id": item["id"], "text": item["text"]}
        if item.get("context"):
            entry["context"] = item["context"]
        if item.get("max_chars", 0) > 0:
            entry["max_chars"] = item["max_chars"]
        payload_items.append(entry)

    user_text = "Traduza o lote JSON abaixo seguindo todas as regras rigidas:\n" + json.dumps(
        payload_items, ensure_ascii=False, indent=2
    )
    if extra_feedback:
        user_text += "\n\nCORRECAO OBRIGATORIA DA TENTATIVA ANTERIOR:\n" + extra_feedback

    body = {
        "systemInstruction": {"parts": [{"text": system_prompt}]},
        "contents": [{"role": "user", "parts": [{"text": user_text}]}],
        "generationConfig": {
            "temperature": 0.2,
            "responseMimeType": "application/json",
            "thinkingConfig": {"thinkingLevel": thinking_level},
        },
    }

    models_to_try = [model] + [m for m in GEMINI_FALLBACK_MODELS if m != model]
    raw = None
    last_err = None
    for cand_model in models_to_try:
        url = f"https://generativelanguage.googleapis.com/v1beta/models/{cand_model}:generateContent?key={api_key}"
        for attempt in range(3):
            req = urllib.request.Request(
                url,
                data=json.dumps(body).encode("utf-8"),
                headers={"Content-Type": "application/json"},
                method="POST",
            )
            try:
                with urllib.request.urlopen(req, timeout=120) as resp:
                    raw = json.loads(resp.read().decode("utf-8"))
                break
            except Exception as exc:
                last_err = exc
                code = getattr(exc, "code", None)
                if code in (429, 500, 503):
                    time.sleep(2.0 * (attempt + 1))
                    continue
                break
        if raw is not None:
            break
    if raw is None:
        raise RuntimeError(f"All Gemini models failed ({models_to_try}): {last_err}")

    candidates = raw.get("candidates") or []
    if not candidates:
        raise RuntimeError(f"Gemini returned no candidates: {raw}")
    parts = candidates[0].get("content", {}).get("parts", [])
    text_out = "".join(p.get("text", "") for p in parts if not p.get("thought")).strip()
    if text_out.startswith("```"):
        text_out = re.sub(r"^```(?:json)?\s*|\s*```$", "", text_out, flags=re.S).strip()
    parsed = json.loads(text_out)
    translations = parsed.get("translations") if isinstance(parsed, dict) else None
    if not isinstance(translations, dict):
        raise RuntimeError(f"Unexpected JSON shape from Gemini: {text_out[:200]}")
    return {str(k): str(v) for k, v in translations.items()}


def validate_translation(orig: str, trans: str, max_chars: int = 0) -> list[str]:
    errors = []
    if not trans or not trans.strip():
        errors.append("empty translation")
        return errors
    orig_tokens = extract_tokens(orig)
    trans_tokens = extract_tokens(trans)
    if orig_tokens != trans_tokens:
        errors.append(f"token mismatch: expected {orig_tokens}, got {trans_tokens}")
    if max_chars > 0 and len(trans) > max_chars:
        errors.append(f"exceeds max_chars ({len(trans)} > {max_chars})")
    return errors


def translate_items(
    items: list[dict],
    meta: dict,
    glossary: dict,
    cache_path: Path,
    ascii_safe: bool,
    dry_run: bool,
) -> tuple[dict[str, str], dict]:
    cache: dict[str, str] = {}
    if cache_path.is_file():
        try:
            cache = json.loads(cache_path.read_text(encoding="utf-8"))
        except Exception:
            cache = {}

    results: dict[str, str] = {}
    pending: list[dict] = []
    stats = {
        "total": len(items),
        "from_cache": 0,
        "translated": 0,
        "retried_fixed": 0,
        "fallback_original": 0,
        "model": GEMINI_MODEL,
        "thinking_level": THINKING_LEVEL,
    }

    for it in items:
        key = sha256_text(f"{it['text']}|{ascii_safe}")
        if key in cache and not validate_translation(it["text"], cache[key], it.get("max_chars", 0)):
            results[it["id"]] = cache[key]
            stats["from_cache"] += 1
        elif dry_run:
            t = strip_accents_ascii(it["text"]) if ascii_safe else it["text"]
            results[it["id"]] = t
        else:
            pending.append(it)

    if pending and not GEMINI_API_KEY:
        raise RuntimeError("GEMINI_API_KEY nao configurada! Defina em /opt/projetos/f3nix/.env.")

    sys_prompt = build_system_prompt(meta, glossary, ascii_safe)

    for start in range(0, len(pending), BATCH_SIZE):
        batch = pending[start : start + BATCH_SIZE]
        print(f"  [Gemini {GEMINI_MODEL} | thinking={THINKING_LEVEL}] Lote {start + 1}-{start + len(batch)} de {len(pending)}...")
        translated_map = call_gemini_batch(batch, sys_prompt, GEMINI_API_KEY, GEMINI_MODEL, THINKING_LEVEL)

        failed_items = []
        feedback_lines = []
        for it in batch:
            iid = it["id"]
            cand = translated_map.get(iid, "")
            if ascii_safe and cand:
                cand = strip_accents_ascii(cand)
            errs = validate_translation(it["text"], cand, it.get("max_chars", 0))
            if not errs:
                results[iid] = cand
                cache[sha256_text(f"{it['text']}|{ascii_safe}")] = cand
                stats["translated"] += 1
            else:
                failed_items.append(it)
                feedback_lines.append(f"- ID {iid}: {'; '.join(errs)}")

        if failed_items:
            print(f"    Validacao encontrou {len(failed_items)} divergencia(s); reenviando com correcao...")
            retry_map = call_gemini_batch(
                failed_items,
                sys_prompt,
                GEMINI_API_KEY,
                GEMINI_MODEL,
                THINKING_LEVEL,
                extra_feedback="\n".join(feedback_lines),
            )
            for it in failed_items:
                iid = it["id"]
                cand = retry_map.get(iid, "")
                if ascii_safe and cand:
                    cand = strip_accents_ascii(cand)
                errs = validate_translation(it["text"], cand, it.get("max_chars", 0))
                if not errs:
                    results[iid] = cand
                    cache[sha256_text(f"{it['text']}|{ascii_safe}")] = cand
                    stats["retried_fixed"] += 1
                else:
                    print(f"    [FALLBACK] ID {iid} mantido em ingles por seguranca ({'; '.join(errs)})")
                    results[iid] = it["text"]
                    stats["fallback_original"] += 1

        cache_path.parent.mkdir(parents=True, exist_ok=True)
        cache_path.write_text(json.dumps(cache, ensure_ascii=False, indent=2), encoding="utf-8")
        if start + BATCH_SIZE < len(pending):
            time.sleep(SLEEP_BETWEEN_BATCHES)

    return results, stats


# ---- File format adapters ----

def process_file(
    src_file: Path,
    dst_file: Path,
    meta: dict,
    glossary: dict,
    cache_path: Path,
    ascii_safe: bool,
    dry_run: bool,
) -> dict:
    ext = src_file.suffix.lower()
    raw_text = src_file.read_text(encoding="utf-8", errors="ignore")
    dst_file.parent.mkdir(parents=True, exist_ok=True)

    if ext == ".json":
        data = json.loads(raw_text)
        if isinstance(data, dict):
            items = [{"id": str(k), "text": str(v)} for k, v in data.items() if isinstance(v, str) and v.strip()]
            res, stats = translate_items(items, meta, glossary, cache_path, ascii_safe, dry_run)
            out_obj = {k: res.get(str(k), v) for k, v in data.items()}
            dst_file.write_text(json.dumps(out_obj, ensure_ascii=False, indent=2) + "\n", encoding="utf-8")
            return stats
        elif isinstance(data, list):
            items = [
                {
                    "id": str(e.get("id", idx)),
                    "text": str(e.get("text", "")),
                    "context": str(e.get("context", "")),
                    "max_chars": int(e.get("max_chars", 0) or 0),
                }
                for idx, e in enumerate(data)
                if isinstance(e, dict) and str(e.get("text", "")).strip()
            ]
            res, stats = translate_items(items, meta, glossary, cache_path, ascii_safe, dry_run)
            for idx, e in enumerate(data):
                if isinstance(e, dict):
                    iid = str(e.get("id", idx))
                    if iid in res:
                        e["text"] = res[iid]
            dst_file.write_text(json.dumps(data, ensure_ascii=False, indent=2) + "\n", encoding="utf-8")
            return stats

    if ext in (".ini", ".int", ".loc"):
        lines = raw_text.splitlines()
        items = []
        line_map = {}
        for idx, line in enumerate(lines):
            m = re.match(r'^(\s*[^;\[#=][^=]*=\s*)("?)(.*?)("?)\s*$', line)
            if m and m.group(3).strip():
                iid = f"L{idx}"
                items.append({"id": iid, "text": m.group(3)})
                line_map[idx] = (m.group(1), m.group(2), m.group(4))
        res, stats = translate_items(items, meta, glossary, cache_path, ascii_safe, dry_run)
        out_lines = []
        for idx, line in enumerate(lines):
            if idx in line_map:
                prefix, q1, q2 = line_map[idx]
                out_lines.append(f"{prefix}{q1}{res.get(f'L{idx}', line)}{q2}")
            else:
                out_lines.append(line)
        dst_file.write_text("\n".join(out_lines) + "\n", encoding="utf-8")
        return stats

    if ext == ".srt":
        blocks = re.split(r"\r?\n\r?\n", raw_text.strip())
        items = []
        parsed_blocks = []
        for idx, blk in enumerate(blocks):
            blines = blk.splitlines()
            if len(blines) >= 3 and "-->" in blines[1]:
                text_body = "\n".join(blines[2:])
                iid = f"S{idx}"
                items.append({"id": iid, "text": text_body})
                parsed_blocks.append((blines[0], blines[1], iid, text_body))
            else:
                parsed_blocks.append((None, None, None, blk))
        res, stats = translate_items(items, meta, glossary, cache_path, ascii_safe, dry_run)
        out_blocks = []
        for num, tc, iid, orig_body in parsed_blocks:
            if iid is not None:
                out_blocks.append(f"{num}\n{tc}\n{res.get(iid, orig_body)}")
            else:
                out_blocks.append(orig_body)
        dst_file.write_text("\n\n".join(out_blocks) + "\n", encoding="utf-8")
        return stats

    if ext == ".csv":
        reader = list(csv.DictReader(io.StringIO(raw_text)))
        if reader and "text" in reader[0]:
            items = [
                {
                    "id": str(row.get("id", idx)),
                    "text": str(row.get("text", "")),
                    "context": str(row.get("context", "")),
                    "max_chars": int(row.get("max_chars", 0) or 0),
                }
                for idx, row in enumerate(reader)
                if str(row.get("text", "")).strip()
            ]
            res, stats = translate_items(items, meta, glossary, cache_path, ascii_safe, dry_run)
            out_buf = io.StringIO()
            writer = csv.DictWriter(out_buf, fieldnames=list(reader[0].keys()))
            writer.writeheader()
            for idx, row in enumerate(reader):
                iid = str(row.get("id", idx))
                if iid in res:
                    row["text"] = res[iid]
                writer.writerow(row)
            dst_file.write_text(out_buf.getvalue(), encoding="utf-8")
            return stats

    # Fallback: plain .txt (line-by-line)
    lines = raw_text.splitlines()
    items = [{"id": f"T{idx}", "text": ln} for idx, ln in enumerate(lines) if ln.strip()]
    res, stats = translate_items(items, meta, glossary, cache_path, ascii_safe, dry_run)
    out_lines = [res.get(f"T{idx}", ln) if ln.strip() else ln for idx, ln in enumerate(lines)]
    dst_file.write_text("\n".join(out_lines) + "\n", encoding="utf-8")
    return stats


def register_in_store_catalog(data_root: Path, title_id: str, game_name: str, description: str) -> None:
    store_dir = data_root / "Store"
    catalog_file = store_dir / "catalog.json"
    entries = []
    if catalog_file.is_file():
        try:
            entries = json.loads(catalog_file.read_text(encoding="utf-8"))
        except Exception:
            entries = []

    tid = title_id.upper()
    entry_id = f"tr_{tid.lower()}"
    new_entry = {
        "id": entry_id,
        "name": f"Traducao PT-BR: {game_name}",
        "category": "Translation",
        "remotePath": f"/Store/Translations/{tid}/",
        "installDir": ".",
        "fileName": "*",
        "targetTitleId": tid,
        "description": description or f"Legendas e menus completos em Portugues (BR) para {game_name} com backup automatico.",
    }

    updated = False
    for idx, e in enumerate(entries):
        if e.get("id") == entry_id or (e.get("category") == "Translation" and str(e.get("targetTitleId", "")).upper() == tid):
            entries[idx] = new_entry
            updated = True
            break
    if not updated:
        entries.append(new_entry)

    catalog_file.write_text(json.dumps(entries, indent=2, ensure_ascii=False) + "\n", encoding="utf-8")
    print(f"[Store] Registrado em catalog.json: {entry_id} -> /Store/Translations/{tid}/")


def main() -> int:
    ap = argparse.ArgumentParser(description="F3NIX Automated PT-BR Subtitle Translator (Gemini Medium)")
    ap.add_argument("--title-id", required=True, help="Xbox 360 8-hex TitleID (ex: 5454082B)")
    ap.add_argument("--input", required=True, help="Pasta ou arquivo extraido de legendas/textos")
    ap.add_argument("--game-name", default="", help="Nome do jogo (opcional; auto-lido de Metadata/<TitleID>.txt)")
    ap.add_argument("--data-root", default="/opt/projetos/f3nix/data", help="Raiz de dados F3NIX")
    ap.add_argument("--glossary", default="", help="Caminho opcional para glossary.json")
    ap.add_argument("--ascii-safe", action="store_true", help="Remover acentos para fontes antigas sem Latin-1")
    ap.add_argument("--dry-run", action="store_true", help="Validar pipeline sem chamar a API Gemini")
    ap.add_argument("--no-register", action="store_true", help="Nao registrar automaticamente no catalog.json")
    args = ap.parse_args()

    tid = args.title_id.strip().upper()
    if not re.match(r"^[0-9A-F]{8}$", tid):
        print(f"Erro: TitleID invalido: {tid}", file=sys.stderr)
        return 1

    data_root = Path(args.data_root)
    src_path = Path(args.input)
    if not src_path.exists():
        print(f"Erro: caminho nao encontrado: {src_path}", file=sys.stderr)
        return 1

    meta = load_game_metadata(data_root, tid)
    if args.game_name:
        meta["title"] = args.game_name

    glossary = {}
    if args.glossary and Path(args.glossary).is_file():
        glossary = json.loads(Path(args.glossary).read_text(encoding="utf-8"))

    out_dir = data_root / "Store" / "Translations" / tid
    work_dir = data_root / "TranslationWork" / tid
    cache_path = work_dir / "cache.json"

    files = [src_path] if src_path.is_file() else [f for f in sorted(src_path.rglob("*")) if f.is_file()]
    if not files:
        print("Nenhum arquivo encontrado para traduzir.")
        return 1

    print(f"=== F3NIX Translator | {meta['title']} ({tid}) | {len(files)} arquivo(s) ===")
    all_stats = []
    for f in files:
        rel = Path(f.name) if src_path.is_file() else f.relative_to(src_path)
        dst = out_dir / rel
        print(f"-> Processando {rel}...")
        st = process_file(f, dst, meta, glossary, cache_path, args.ascii_safe, args.dry_run)
        st["file"] = str(rel)
        all_stats.append(st)

    work_dir.mkdir(parents=True, exist_ok=True)
    report_path = work_dir / "qa_report.json"
    report_path.write_text(json.dumps({"titleId": tid, "game": meta["title"], "files": all_stats}, indent=2, ensure_ascii=False) + "\n", encoding="utf-8")
    print(f"[QA] Relatorio salvo em {report_path}")

    if not args.no_register:
        desc = f"Legendas e menus completos em Portugues (BR) para {meta['title']} com backup automatico."
        register_in_store_catalog(data_root, tid, meta["title"], desc)

    print("CONCLUIDO COM SUCESSO!")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
