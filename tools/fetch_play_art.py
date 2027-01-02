#!/usr/bin/env python3
"""
Fetch official HD covers (512x512 baseline RGB JPEG) and 1280x720 wallpapers
for all 12 F3NIX Play (Xbox Cloud Gaming) titles into assets/play/.
"""
import io
import os
import sys
import urllib.request
from pathlib import Path
from PIL import Image, ImageDraw, ImageFont

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "tools"))
import f3nix_play

OUT_DIR = ROOT / "assets" / "play"
OUT_DIR.mkdir(parents=True, exist_ok=True)

def fetch_url(url: str) -> bytes | None:
    try:
        req = urllib.request.Request(url, headers={"User-Agent": "F3NIX-PlayArt/1.0"})
        with urllib.request.urlopen(req, timeout=15) as r:
            d = r.read()
        return d if len(d) > 2048 else None
    except Exception:
        return None

def save_jpg(raw: bytes, dest: Path, max_w: int, max_h: int) -> bool:
    try:
        im = Image.open(io.BytesIO(raw)).convert("RGB")
        im.thumbnail((max_w, max_h), Image.Resampling.LANCZOS)
        im.save(dest, "JPEG", quality=90, progressive=False)
        return True
    except Exception:
        return False

def main():
    # Official Fortnite high-res artwork URLs (Epic / Wikimedia / Xbox Store CDN)
    EXTRA_URLS = {
        "fortnite": (
            [
                "https://cdn2.unrealengine.com/social-image-chapter4-s3-3840x2160-d35912cc25ad.jpg",
                "https://store-images.s-microsoft.com/image/apps.51052.70702278257994163.e6749f0b-a7f8-4ed1-b45c-4d7a2278d946.a212e89d-b0a3-460b-810e-0e2a452b73e5",
            ],
            [
                "https://cdn2.unrealengine.com/social-image-chapter4-s3-3840x2160-d35912cc25ad.jpg",
            ],
        ),
    }

    for g in f3nix_play.XCLOUD_CATALOG:
        gid = g["id"]
        appid = g.get("steam_appid", 0)
        cov_urls = []
        bg_urls = []
        if gid in EXTRA_URLS:
            cov_urls.extend(EXTRA_URLS[gid][0])
            bg_urls.extend(EXTRA_URLS[gid][1])
        if appid:
            cov_urls.extend([
                f"https://shared.fastly.steamstatic.com/store_item_assets/steam/apps/{appid}/library_600x900_2x.jpg",
                f"https://cdn.cloudflare.steamstatic.com/steam/apps/{appid}/library_600x900.jpg",
                f"https://shared.fastly.steamstatic.com/store_item_assets/steam/apps/{appid}/header.jpg",
            ])
            bg_urls.extend([
                f"https://shared.fastly.steamstatic.com/store_item_assets/steam/apps/{appid}/library_hero.jpg",
                f"https://shared.fastly.steamstatic.com/store_item_assets/steam/apps/{appid}/page_bg_generated_v6b.jpg",
                f"https://shared.fastly.steamstatic.com/store_item_assets/steam/apps/{appid}/header.jpg",
            ])

        got_c = got_b = False
        for u in cov_urls:
            raw = fetch_url(u)
            if raw and save_jpg(raw, OUT_DIR / f"cov_{gid}.jpg", 512, 768):
                got_c = True
                break
        for u in bg_urls:
            raw = fetch_url(u)
            if raw and save_jpg(raw, OUT_DIR / f"bg_{gid}.jpg", 1280, 720):
                got_b = True
                break
        print(f"F3NIX Play [{gid:14s}] -> cov={got_c} bg={got_b}", flush=True)

if __name__ == "__main__":
    main()
