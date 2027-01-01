#!/usr/bin/env python3
"""
F3NIX AI Artwork Curator (Zero external dependencies — Python 3 stdlib only)

Runs periodically via cron inside the `f3nix` VPS container to:
  1. Audit every game in /data/Metadata/*.txt for missing or low-res Covers & Backdrops.
  2. Fetch clean 16:9 HD wallpapers (Steam library_hero / 1080p screenshots / Wikipedia HD).
  3. Optionally verify each backdrop with Gemini Vision (when GEMINI_API_KEY is set) to
     confirm visual quality and accurate game match, replacing mismatches automatically.
  4. Persist SHA256-keyed verdicts in /data/.curator_state.json to avoid redundant API calls.
"""

import base64
import hashlib
import json
import os
import re
import struct
import sys
import time
import urllib.parse
import urllib.request
from pathlib import Path

GEMINI_API_KEY = os.environ.get("GEMINI_API_KEY", "").strip()
GEMINI_MODEL = os.environ.get("F3NIX_CURATOR_MODEL", "gemini-2.5-flash").strip()
IMAGEN_MODEL = os.environ.get("F3NIX_IMAGEN_MODEL", "gemini-2.5-flash-image").strip()
MAX_AI_REVIEWS_PER_RUN = int(os.environ.get("F3NIX_CURATOR_MAX_AI", "12"))
MAX_AI_GENS_PER_RUN = int(os.environ.get("F3NIX_CURATOR_MAX_GEN", "5"))
AI_COOLDOWN_SECONDS = float(os.environ.get("F3NIX_CURATOR_SLEEP", "6.0"))
_HIT_RATE_LIMIT = False


def jpeg_dimensions(path: Path) -> tuple[int, int]:
    """Reads (width, height) from a JPEG file header in pure Python."""
    try:
        data = path.read_bytes()
        if len(data) < 4 or data[:2] != b"\xff\xd8":
            return (0, 0)
        i = 2
        while i + 9 < len(data):
            if data[i] != 0xFF:
                i += 1
                continue
            marker = data[i + 1]
            if marker in (0xC0, 0xC1, 0xC2):
                h, w = struct.unpack(">HH", data[i + 5 : i + 9])
                return (w, h)
            if marker in (0xD8, 0xD9, 0x01) or (0xD0 <= marker <= 0xD7):
                i += 2
            else:
                if i + 4 > len(data):
                    break
                seg_len = struct.unpack(">H", data[i + 2 : i + 4])[0]
                i += 2 + max(seg_len, 2)
    except Exception:
        pass
    return (0, 0)


def sha256_file(path: Path) -> str:
    return hashlib.sha256(path.read_bytes()).hexdigest()


def save_jpeg(dest: Path, img_bytes: bytes, min_w: int = 0, min_h: int = 0, require_landscape: bool = False) -> bool:
    if len(img_bytes) < 6144 or not img_bytes.startswith(b"\xff\xd8"):
        return False
    dest.parent.mkdir(parents=True, exist_ok=True)
    tmp = dest.with_suffix(".jpg.tmp")
    tmp.write_bytes(img_bytes)
    w, h = jpeg_dimensions(tmp)
    if w < min_w or h < min_h or (require_landscape and w <= h):
        tmp.unlink(missing_ok=True)
        return False
    os.replace(tmp, dest)
    return True


def _norm_tokens(text: str) -> list[str]:
    s = re.sub(r"[™®©'’:,.\-_/()]", " ", text.lower())
    s = re.sub(r"\bfortnite\s*s\d+\b", "fortnite", s)
    s = re.sub(r"\bgta\b", "grand theft auto", s)
    roman = {"ii": "2", "iii": "3", "iv": "4", "vi": "6", "vii": "7"}
    stop = {"the", "edition", "xbox", "360", "hd", "ptbr", "pt", "br", "dublado", "legendado", "scholarship"}
    return [roman.get(t, t) for t in s.split() if t and t not in stop]


def steam_find_appid(query: str) -> str:
    clean = re.sub(r"[™®©]", "", query)
    clean = re.sub(r"\s*\([^)]*\)", "", clean)
    clean = re.sub(r"[_\-]+", " ", clean)
    clean = re.sub(r"\b(PTBR|PT-BR|DUBLADO|LEGENDADO)\b", "", clean, flags=re.IGNORECASE)
    clean = re.sub(r"\bFortniteS\d+\b", "Fortnite", clean, flags=re.IGNORECASE)
    clean = re.sub(r"\bGTA\b", "Grand Theft Auto", clean, flags=re.IGNORECASE)
    if "bomba patch" in clean.lower():
        clean = "Pro Evolution Soccer 2013"
    clean = " ".join(clean.split()).strip()
    q_toks = _norm_tokens(clean)
    q_set = set(q_toks)
    q_nums = {t for t in q_toks if t.isdigit()}
    if not q_set:
        return ""
    url = f"https://store.steampowered.com/api/storesearch/?term={urllib.parse.quote(clean)}&l=english&cc=US"
    try:
        req = urllib.request.Request(url, headers={"User-Agent": "F3NIX-Curator/1.0"})
        with urllib.request.urlopen(req, timeout=8) as resp:
            items = (json.loads(resp.read().decode("utf-8", errors="ignore")).get("items") or [])
    except Exception:
        return ""
    best_id, best_score = "", 0.0
    for item in items[:12]:
        name = str(item.get("name", ""))
        cand_id = str(item.get("id", "")).strip()
        if not cand_id.isdigit() or not name:
            continue
        c_toks = _norm_tokens(name)
        c_set = set(c_toks)
        c_nums = {t for t in c_toks if t.isdigit()}
        if q_nums != c_nums:
            continue
        extra = c_set - q_set
        missing = q_set - c_set
        overlap = len(q_set & c_set)
        if overlap == 0:
            continue
        score = (2.0 * overlap) / (len(q_set) + len(c_set))
        if extra and not missing and len(q_set) <= 3:
            score -= 0.25 * len(extra)
        if score > best_score:
            best_score = score
            best_id = cand_id
    return best_id if best_score >= 0.58 else ""


def fetch_hd_backdrop(title: str, dest: Path, skip_urls: set[str] | None = None) -> bool:
    skip_urls = skip_urls or set()
    appid = steam_find_appid(title)
    candidates: list[str] = []
    if appid:
        candidates.extend([
            f"https://shared.fastly.steamstatic.com/store_item_assets/steam/apps/{appid}/library_hero.jpg",
            f"https://shared.fastly.steamstatic.com/store_item_assets/steam/apps/{appid}/page_bg_generated_v6b.jpg",
        ])
        try:
            det_url = f"https://store.steampowered.com/api/appdetails?appids={appid}&l=english"
            req = urllib.request.Request(det_url, headers={"User-Agent": "F3NIX-Curator/1.0"})
            with urllib.request.urlopen(req, timeout=8) as resp:
                app_obj = (json.loads(resp.read().decode("utf-8", errors="ignore")).get(appid) or {}).get("data") or {}
            if app_obj.get("background_raw"):
                candidates.insert(1, str(app_obj["background_raw"]))
        except Exception:
            pass

    for url in candidates:
        if url in skip_urls:
            continue
        try:
            req = urllib.request.Request(url, headers={"User-Agent": "F3NIX-Curator/1.0"})
            with urllib.request.urlopen(req, timeout=12) as resp:
                if save_jpeg(dest, resp.read(), min_w=900, min_h=400, require_landscape=True):
                    return True
        except Exception:
            continue
    return False


def fetch_hd_cover(title: str, dest: Path) -> bool:
    appid = steam_find_appid(title)
    if not appid:
        return False
    for url in [
        f"https://shared.fastly.steamstatic.com/store_item_assets/steam/apps/{appid}/library_600x900_2x.jpg",
        f"https://shared.fastly.steamstatic.com/store_item_assets/steam/apps/{appid}/library_600x900.jpg",
        f"https://shared.fastly.steamstatic.com/store_item_assets/steam/apps/{appid}/header.jpg",
    ]:
        try:
            req = urllib.request.Request(url, headers={"User-Agent": "F3NIX-Curator/1.0"})
            with urllib.request.urlopen(req, timeout=12) as resp:
                if save_jpeg(dest, resp.read(), min_w=300, min_h=200):
                    return True
        except Exception:
            continue
    return False


def generate_ai_artwork(title: str, dest: Path, is_backdrop: bool) -> bool:
    """Fallback: generates faithful high-resolution key art via Gemini Flash Image when no official HD art is available."""
    global _HIT_RATE_LIMIT
    if not GEMINI_API_KEY or _HIT_RATE_LIMIT:
        return False
    time.sleep(AI_COOLDOWN_SECONDS)
    if is_backdrop:
        prompt = (
            f'Generate a 16:9 widescreen cinematic high-resolution key art wallpaper faithfully inspired by the video game "{title}". '
            f'Iconic characters and world atmosphere of "{title}", dramatic next-gen lighting, rich vibrant colors, '
            f'clean composition for a PS5 console home screen background. Strictly NO text, NO logos, NO HUD, NO watermarks.'
        )
    else:
        prompt = (
            f'Generate a square/vertical clean high-resolution modern video game cover key art faithfully inspired by "{title}". '
            f'Iconic centered hero composition, rich cinematic lighting, vibrant colors. '
            f'No Xbox 360 green banner, no barcodes, no ESRB ratings, no watermarks.'
        )
    url = f"https://generativelanguage.googleapis.com/v1beta/models/{IMAGEN_MODEL}:generateContent?key={GEMINI_API_KEY}"
    payload = {
        "contents": [{"parts": [{"text": prompt}]}],
        "generationConfig": {"responseModalities": ["IMAGE"]},
    }
    req = urllib.request.Request(
        url,
        data=json.dumps(payload).encode("utf-8"),
        headers={"Content-Type": "application/json"},
        method="POST",
    )
    try:
        with urllib.request.urlopen(req, timeout=45) as resp:
            data = json.loads(resp.read().decode("utf-8", errors="ignore"))
        parts = (((data.get("candidates") or [{}])[0]).get("content") or {}).get("parts") or []
        for part in parts:
            inline = part.get("inlineData") or part.get("inline_data") or {}
            b64 = inline.get("data", "")
            if b64:
                img_bytes = base64.b64decode(b64)
                # Accept JPEG or PNG (Xbox 360 D3DX loads both seamlessly even with .jpg filename)
                if len(img_bytes) >= 4096:
                    dest.parent.mkdir(parents=True, exist_ok=True)
                    tmp = dest.with_suffix(".img.tmp")
                    tmp.write_bytes(img_bytes)
                    os.replace(tmp, dest)
                    return True
        return False
    except Exception as exc:
        if "429" in str(exc):
            _HIT_RATE_LIMIT = True
            print(f"  [AI-GEN-LIMIT] Hit Gemini 429 rate limit — pausing image generation until next cron run.")
        else:
            print(f"  [AI-GEN-WARN] AI art generation failed for {title}: {exc}")
        return False


def review_with_gemini(title: str, img_path: Path) -> dict | None:
    """Uses Gemini Vision REST API to verify wallpaper quality and game match."""
    global _HIT_RATE_LIMIT
    if not GEMINI_API_KEY or _HIT_RATE_LIMIT:
        return None
    time.sleep(AI_COOLDOWN_SECONDS)
    b64 = base64.b64encode(img_path.read_bytes()).decode("ascii")
    prompt = (
        f'You are a strict QA curator for a PS5-style Xbox 360 dashboard. '
        f'Evaluate this wallpaper image for the EXACT game "{title}" (Xbox 360 era). '
        f'Return ONLY valid JSON with keys: '
        f'"ok" (boolean: true ONLY if this is clean, high-resolution, text-free key artwork belonging specifically to "{title}" — '
        f'MUST return false if it is a DIFFERENT sequel/game in the same franchise like Watch Dogs Legion instead of Watch Dogs 1 or wrong Call of Duty, '
        f'OR if it is a gameplay screenshot with HUD/menus, OR a zoomed-in DVD box cover with giant title text, OR blurry/low-res), '
        f'"reason" (short string), '
        f'"better_query" (exact English title to search if ok is false, else "").'
    )
    payload = {
        "contents": [{
            "parts": [
                {"text": prompt},
                {"inline_data": {"mime_type": "image/jpeg", "data": b64}},
            ]
        }],
        "generationConfig": {"responseMimeType": "application/json", "temperature": 0.1},
    }
    url = f"https://generativelanguage.googleapis.com/v1beta/models/{GEMINI_MODEL}:generateContent?key={GEMINI_API_KEY}"
    req = urllib.request.Request(
        url,
        data=json.dumps(payload).encode("utf-8"),
        headers={"Content-Type": "application/json"},
        method="POST",
    )
    try:
        with urllib.request.urlopen(req, timeout=25) as resp:
            data = json.loads(resp.read().decode("utf-8", errors="ignore"))
        text = data["candidates"][0]["content"]["parts"][0]["text"]
        return json.loads(text)
    except Exception as exc:
        if "429" in str(exc):
            _HIT_RATE_LIMIT = True
            print(f"  [AI-LIMIT] Hit Gemini 429 rate limit — stopping AI reviews for this run.")
        else:
            print(f"  [AI-WARN] Gemini review failed for {title}: {exc}")
        return None


def main() -> int:
    root = Path(sys.argv[1] if len(sys.argv) > 1 else "/data").resolve()
    meta_dir = root / "Metadata"
    covers_dir = root / "Covers"
    bg_dir = root / "Backdrops"
    state_file = root / ".curator_state.json"

    state: dict = {}
    if state_file.is_file():
        try:
            state = json.loads(state_file.read_text(encoding="utf-8"))
        except Exception:
            state = {}

    if not meta_dir.is_dir():
        print(f"[CURATOR] No Metadata directory at {meta_dir}")
        return 0

    ai_used = 0
    ai_gens = 0
    fixed_covers = 0
    fixed_bgs = 0
    checked = 0

    print(f"[CURATOR] Starting audit in {root} (AI={'ON:' + GEMINI_MODEL if GEMINI_API_KEY else 'OFF'})")

    for meta_file in sorted(meta_dir.glob("*.txt")):
        tid = meta_file.stem.upper()
        title = ""
        for line in meta_file.read_text(encoding="utf-8", errors="ignore").splitlines():
            if line.startswith("title="):
                title = line[6:].strip()
                break
        if not title:
            continue
        checked += 1

        cover_path = covers_dir / f"{tid}.jpg"
        cw, ch = jpeg_dimensions(cover_path) if cover_path.is_file() else (0, 0)
        if cw < 250 or ch < 200:
            if fetch_hd_cover(title, cover_path):
                fixed_covers += 1
                print(f"  [COVER+] {tid} ({title}) -> {jpeg_dimensions(cover_path)}")
            elif GEMINI_API_KEY and ai_gens < MAX_AI_GENS_PER_RUN:
                if generate_ai_artwork(title, cover_path, is_backdrop=False):
                    fixed_covers += 1
                    ai_gens += 1
                    print(f"  [AI-COV] {tid} ({title}) -> {jpeg_dimensions(cover_path)}")

        bg_path = bg_dir / f"{tid}.jpg"
        bw, bh = jpeg_dimensions(bg_path) if bg_path.is_file() else (0, 0)
        if bw < 900 or bh < 400 or bw <= bh:
            if fetch_hd_backdrop(title, bg_path):
                fixed_bgs += 1
                bw, bh = jpeg_dimensions(bg_path)
                print(f"  [BG+   ] {tid} ({title}) -> {bw}x{bh}")
            elif GEMINI_API_KEY and ai_gens < MAX_AI_GENS_PER_RUN:
                if generate_ai_artwork(title, bg_path, is_backdrop=True):
                    fixed_bgs += 1
                    ai_gens += 1
                    bw, bh = jpeg_dimensions(bg_path)
                    print(f"  [AI-BG ] {tid} ({title}) -> {bw}x{bh}")

        if bg_path.is_file() and GEMINI_API_KEY and ai_used < MAX_AI_REVIEWS_PER_RUN:
            digest = sha256_file(bg_path)
            if state.get(tid, {}).get("bg_sha256") != digest:
                verdict = review_with_gemini(title, bg_path)
                ai_used += 1
                if verdict is not None:
                    ok = bool(verdict.get("ok", True))
                    reason = str(verdict.get("reason", ""))
                    print(f"  [AI-QA ] {tid} ({title}) -> ok={ok} ({reason})")
                    if not ok:
                        alt_q = str(verdict.get("better_query") or title).strip()
                        if fetch_hd_backdrop(alt_q, bg_path):
                            fixed_bgs += 1
                            digest = sha256_file(bg_path)
                            print(f"  [AI-FIX] Replaced backdrop for {tid} using query '{alt_q}'")
                        else:
                            # Remove mismatched/ugly backdrop rather than showing wrong game art!
                            bg_path.unlink(missing_ok=True)
                            digest = ""
                            print(f"  [AI-DEL] Removed mismatched/low-quality backdrop for {tid} ({title})")
                    state[tid] = {"title": title, "bg_sha256": digest, "ok": ok, "reason": reason, "ts": int(time.time())}
                    state_file.write_text(json.dumps(state, indent=2, ensure_ascii=False), encoding="utf-8")

    state_file.write_text(json.dumps(state, indent=2, ensure_ascii=False), encoding="utf-8")
    print(f"[CURATOR] Done: checked={checked}, fixed_covers={fixed_covers}, fixed_bgs={fixed_bgs}, ai_reviews={ai_used}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
