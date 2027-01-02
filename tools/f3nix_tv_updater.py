#!/usr/bin/env python3
"""
F3NIX TV Auto-Updater (Cron-friendly)

Periodically discovers new 100% free & legal Portuguese live channels and
free YouTube VOD movies (NetMovies Oficial), applying strict safety filters
to block adult/NSFW, gambling, or shady/unverified sources.

Writes atomically to /opt/projetos/f3nix/data/tv_catalog_extra.json (or
F3NIX_TV_EXTRA_JSON), which f3nix_tv.py reloads automatically with zero downtime.
"""

import concurrent.futures
import json
import os
import re
import subprocess
import sys
import time
import urllib.request
from pathlib import Path

OUT_PATH = Path(os.environ.get("F3NIX_TV_EXTRA_JSON", "/opt/projetos/f3nix/data/tv_catalog_extra.json"))
MAX_EXTRA_LIVE = 160
MAX_EXTRA_VOD = 30

# Only trusted, moderated public free-TV directories
TRUSTED_M3U_SOURCES = [
    "https://iptv-org.github.io/iptv/countries/br.m3u",
    "https://iptv-org.github.io/iptv/languages/por.m3u",
]

# Categories allowed (mapped to clean PT-BR labels)
CAT_MAP = {
    "Movies": "Filmes Grátis",
    "Series": "Séries",
    "Sports": "Esportes",
    "News": "Notícias",
    "Kids": "Infantil",
    "Animation": "Animes & Desenhos",
    "Documentary": "Documentários",
    "Music": "Música",
    "Entertainment": "Entretenimento",
    "Comedy": "Entretenimento",
    "General": "TV Aberta",
    "Culture": "Documentários",
    "Education": "Educação",
    "Lifestyle": "Entretenimento",
    "Cooking": "Entretenimento",
}

BLOCKED_CATEGORIES = {
    "XXX", "Adult", "Erotic", "18+", "NSFW",
    "Religious", "Shop", "Legislative", "Undefined",
}

# Strict keyword blocklist (NSFW / Adult / Gambling / Shady / Pay-TV piracy indicators)
BLOCKED_KEYWORDS_RE = re.compile(
    r"(porn|xxx|sexo|sexy|adult|erotic|erotico|playboy|hustler|penthouse|"
    r"venus|sextreme|redtube|xvideos|pornhub|onlyfans|camgirl|strip|nud|"
    r"18\+|nsfw|hentai|brazzers|bangbros|private\s*tv|dorcel|vivid|"
    r"casino|cassino|tigrinho|aposta|bet365|blaze|slot|poker\s*bet|"
    r"telecine|premiere\s*fc|combate\s*hd|hbo\s*max|sky\s*gato|gatonet)",
    re.IGNORECASE,
)

PT_WORDS_RE = re.compile(
    r"\b(DE|DA|DO|DOS|DAS|EM|NO|NA|UM|UMA|PARA|PRA|COM|SEM|QUE|SEU|SUA|"
    r"ELE|ELA|VIDA|AMOR|MORTE|FILME|COMPLETO|DUBLADO|GUERRA|TERROR|"
    r"AÇÃO|ACAO|SUSPENSE|DRAMA|COMÉDIA|COMEDIA|POLICIAL|SEGREDOS|"
    r"PASSADO|NOITE|DIA|MUNDO|VERDADE|DESTINO|SANGUE|FUGA|VINGANÇA)\b",
    re.IGNORECASE,
)


def is_safe_entry(name: str, url: str, raw_group: str) -> bool:
    if not name or not url or not url.startswith(("http://", "https://")):
        return False
    first_grp = raw_group.split(";")[0].strip() if raw_group else "General"
    if first_grp in BLOCKED_CATEGORIES:
        return False
    if "[Geo-blocked]" in name or "[Not 24/7]" in name:
        return False
    if BLOCKED_KEYWORDS_RE.search(name) or BLOCKED_KEYWORDS_RE.search(url) or BLOCKED_KEYWORDS_RE.search(raw_group):
        return False
    return True


def fetch_m3u_candidates() -> list[dict]:
    candidates = []
    seen_urls = set()
    seen_names = set()

    for m3u_url in TRUSTED_M3U_SOURCES:
        try:
            req = urllib.request.Request(m3u_url, headers={"User-Agent": "F3NIX-TV-Updater/1.0"})
            text = urllib.request.urlopen(req, timeout=20).read().decode("utf-8", "ignore")
        except Exception as exc:
            print(f"[warn] Failed to fetch {m3u_url}: {exc}", file=sys.stderr)
            continue

        lines = [l.strip() for l in text.splitlines() if l.strip()]
        for i in range(len(lines)):
            if not (lines[i].startswith("#EXTINF") and i + 1 < len(lines) and lines[i + 1].startswith("http")):
                continue
            info = lines[i]
            url = lines[i + 1]
            if url in seen_urls:
                continue

            name = info.split(",")[-1].strip()
            m_grp = re.search(r'group-title="([^"]+)"', info)
            raw_grp = m_grp.group(1) if m_grp else "General"

            if not is_safe_entry(name, url, raw_grp):
                continue

            clean_name = re.sub(r"\s*\(\d+p\)", "", name).strip()
            if not clean_name or clean_name.lower() in seen_names:
                continue

            first_grp = raw_grp.split(";")[0].strip()
            cat = CAT_MAP.get(first_grp, "TV Aberta")
            slug = re.sub(r"[^a-z0-9]+", "_", clean_name.lower()).strip("_")[:32]
            if not slug:
                continue

            seen_urls.add(url)
            seen_names.add(clean_name.lower())
            candidates.append({
                "id": f"auto_{slug}",
                "name": clean_name,
                "category": cat,
                "source": url,
                "type": "hls",
                "description": f"Canal gratuito ao vivo em Português ({cat}). Verificado automaticamente.",
            })

    return candidates


def verify_hls(ch: dict) -> dict | None:
    try:
        req = urllib.request.Request(ch["source"], headers={"User-Agent": "Mozilla/5.0"})
        with urllib.request.urlopen(req, timeout=4) as resp:
            if resp.status in (200, 206, 301, 302):
                return ch
    except Exception:
        return None
    return None


def fetch_netmovies_vod() -> list[dict]:
    """Optional: discovers new full PT-BR free movies from @NetMovies via yt-dlp."""
    ytdlp = "yt-dlp"
    try:
        proc = subprocess.run(
            [
                ytdlp,
                "--flat-playlist",
                "--playlist-end", "40",
                "--dump-json",
                "https://www.youtube.com/@NetMovies/videos",
            ],
            capture_output=True,
            text=True,
            timeout=45,
        )
    except Exception:
        return []

    if proc.returncode != 0 or not proc.stdout:
        return []

    vods = []
    seen_vids = set()
    for line in proc.stdout.splitlines():
        line = line.strip()
        if not line:
            continue
        try:
            d = json.loads(line)
        except Exception:
            continue
        vid = d.get("id")
        dur = d.get("duration") or 0
        title = (d.get("title") or "").strip()
        if not vid or vid in seen_vids or dur < 3600:
            continue
        if BLOCKED_KEYWORDS_RE.search(title) or not PT_WORDS_RE.search(title):
            continue
        clean = re.sub(r"[^\w\sÀ-ÿ\-\:\.\,\!\?\/\(\)\&\']", " ", title)
        clean = re.sub(r"\s+", " ", clean).strip()
        if len(clean) > 60:
            clean = clean[:57].rsplit(" ", 1)[0] + "..."
        dur_min = int(dur // 60)
        seen_vids.add(vid)
        vods.append({
            "id": f"vod_auto_{vid}",
            "name": f"{clean} (NetMovies)",
            "category": "Filmes On Demand",
            "genre": "Filme Completo",
            "duration_min": dur_min,
            "poster_url": f"https://i.ytimg.com/vi/{vid}/hqdefault.jpg",
            "source": f"https://www.youtube.com/watch?v={vid}",
            "type": "ytdlp",
            "description": f"[Filme Completo • {dur_min}m • Gratuito Oficial] {clean} — NetMovies Oficial (YouTube).",
        })
        if len(vods) >= MAX_EXTRA_VOD:
            break
    return vods


def main() -> None:
    print(f"[{time.strftime('%Y-%m-%d %H:%M:%S')}] Starting F3NIX TV safe catalog update...")
    candidates = fetch_m3u_candidates()
    print(f"Filtered safe live candidates: {len(candidates)}")

    verified_live = []
    with concurrent.futures.ThreadPoolExecutor(max_workers=20) as ex:
        for res in ex.map(verify_hls, candidates):
            if res:
                verified_live.append(res)
                if len(verified_live) >= MAX_EXTRA_LIVE:
                    break

    vods = fetch_netmovies_vod()
    print(f"Verified live: {len(verified_live)} | Discovered VOD: {len(vods)}")

    payload = {
        "updated_at": time.strftime("%Y-%m-%dT%H:%M:%SZ", time.gmtime()),
        "channels": verified_live + vods,
    }

    OUT_PATH.parent.mkdir(parents=True, exist_ok=True)
    tmp_path = OUT_PATH.with_suffix(".json.tmp")
    tmp_path.write_text(json.dumps(payload, ensure_ascii=False, indent=2), encoding="utf-8")
    tmp_path.replace(OUT_PATH)
    print(f"Wrote {len(payload['channels'])} verified entries to {OUT_PATH}")


if __name__ == "__main__":
    main()
