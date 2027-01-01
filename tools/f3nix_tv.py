#!/usr/bin/env python3
"""
F3NIX TV — Free Legal Live Channels & YouTube Proxy (Zero external Python deps)

Serves curated 100% free & legal live channels (YouTube Live: CazeTV, GE TV, CNN Brasil,
Jovem Pan, SBT, Record, NASA TV + free ad-supported Pluto TV HLS channels) and remuxes
them on-demand via `yt-dlp` + `ffmpeg -c copy -f mpegts pipe:1` so Xbox 360 players
(XMPlayer / FFplay / Orbita) can play them over plain HTTP with near-zero VPS CPU usage.
"""

import shutil
import subprocess
import time
from pathlib import Path

TV_CHANNELS = [
    {
        "id": "cazetv",
        "name": "CazeTV (Ao Vivo)",
        "category": "Esportes",
        "source": "https://www.youtube.com/@CazeTV/live",
        "type": "ytdlp",
        "description": "Transmissoes esportivas ao vivo, futebol, campeonatos e resenha gratuita no YouTube.",
    },
    {
        "id": "getv",
        "name": "GE TV / Globo Esporte",
        "category": "Esportes",
        "source": "https://www.youtube.com/@ge/live",
        "type": "ytdlp",
        "description": "Cobertura esportiva, debates, coletivas e melhores momentos ao vivo no YouTube.",
    },
    {
        "id": "cnnbrasil",
        "name": "CNN Brasil",
        "category": "Noticias",
        "source": "https://www.youtube.com/@CNNbrasil/live",
        "type": "ytdlp",
        "description": "Jornalismo ao vivo 24 horas do Brasil e do mundo gratuitamente no YouTube.",
    },
    {
        "id": "jpnews",
        "name": "Jovem Pan News",
        "category": "Noticias",
        "source": "https://www.youtube.com/@jovempannews/live",
        "type": "ytdlp",
        "description": "Noticias, analises e programas ao vivo 24h gratuitamente no YouTube.",
    },
    {
        "id": "sbtnews",
        "name": "SBT News",
        "category": "Noticias",
        "source": "https://www.youtube.com/@SBTNews/live",
        "type": "ytdlp",
        "description": "Telejornais e coberturas ao vivo do SBT gratuitos no YouTube.",
    },
    {
        "id": "recordnews",
        "name": "Record News",
        "category": "Noticias",
        "source": "https://www.youtube.com/@RecordNews/live",
        "type": "ytdlp",
        "description": "Sinal ao vivo 24h da Record News gratuito no YouTube.",
    },
    {
        "id": "bandjornalismo",
        "name": "Band Jornalismo",
        "category": "Noticias",
        "source": "https://www.youtube.com/@BandJornalismo/live",
        "type": "ytdlp",
        "description": "Programacao jornalistica ao vivo da Band gratuita no YouTube.",
    },
    {
        "id": "nasatv",
        "name": "NASA Live (Espaco HD)",
        "category": "Ciencia",
        "source": "https://www.youtube.com/@NASA/live",
        "type": "ytdlp",
        "description": "Transmissao ao vivo oficial da Estacao Espacial Internacional e missoes da NASA.",
    },
    {
        "id": "pluto_acao",
        "name": "Pluto TV Cine Acao",
        "category": "Filmes",
        "source": "https://service-stitcher.clusters.pluto.tv/v1/stitch/embed/hls/channel/5f1212ad1728050007a527f5/master.m3u8?advertisingId=channel&appName=rokuchannel&appVersion=1.0&deviceDNT=0&deviceId=f3nix360&deviceMake=roku&deviceModel=roku&deviceType=roku&deviceVersion=1.0&serverSideAds=true",
        "type": "hls",
        "description": "Canal gratuito 24h de filmes de acao da Pluto TV Brasil (streaming aberto com anuncios).",
    },
    {
        "id": "pluto_sucessos",
        "name": "Pluto TV Cine Sucessos",
        "category": "Filmes",
        "source": "https://service-stitcher.clusters.pluto.tv/v1/stitch/embed/hls/channel/5f12136385bccc00070142ed/master.m3u8?advertisingId=channel&appName=rokuchannel&appVersion=1.0&deviceDNT=0&deviceId=f3nix360&deviceMake=roku&deviceModel=roku&deviceType=roku&deviceVersion=1.0&serverSideAds=true",
        "type": "hls",
        "description": "Canal gratuito 24h de grandes sucessos do cinema na Pluto TV Brasil.",
    },
    {
        "id": "pluto_anime",
        "name": "Pluto TV Anime",
        "category": "Entretenimento",
        "source": "https://service-stitcher.clusters.pluto.tv/v1/stitch/embed/hls/channel/5f12151794c1800007a8ae63/master.m3u8?advertisingId=channel&appName=rokuchannel&appVersion=1.0&deviceDNT=0&deviceId=f3nix360&deviceMake=roku&deviceModel=roku&deviceType=roku&deviceVersion=1.0&serverSideAds=true",
        "type": "hls",
        "description": "Animes classicos e series 24h gratuitamente pela Pluto TV Brasil.",
    },
]

_RESOLVED_CACHE: dict[str, tuple[float, str]] = {}


def _clean_pipe(val: str) -> str:
    return str(val).replace("|", " ").replace("\r", " ").replace("\n", " ").strip()


def list_channels_text(base_url: str) -> bytes:
    lines = []
    for ch in TV_CHANNELS:
        stream_url = f"{base_url.rstrip('/')}/api/tv/stream?id={ch['id']}"
        lines.append("|".join([
            _clean_pipe(ch["id"]),
            _clean_pipe(ch["name"]),
            _clean_pipe(ch["category"]),
            "LIVE",
            _clean_pipe(ch["description"]),
            stream_url,
        ]))
    return ("\n".join(lines) + "\n").encode("utf-8")


def build_m3u_playlist(base_url: str) -> bytes:
    lines = ["#EXTM3U"]
    for ch in TV_CHANNELS:
        lines.append(f'#EXTINF:-1 group-title="{ch["category"]}",{ch["name"]}')
        lines.append(f"{base_url.rstrip('/')}/api/tv/stream?id={ch['id']}")
    return ("\n".join(lines) + "\n").encode("utf-8")


def get_channel(channel_id: str) -> dict | None:
    cid = channel_id.strip().lower()
    for ch in TV_CHANNELS:
        if ch["id"] == cid:
            return ch
    return None


def resolve_stream_url(ch: dict) -> str:
    if ch["type"] == "hls":
        return ch["source"]

    now = time.time()
    cached = _RESOLVED_CACHE.get(ch["id"])
    if cached and (now - cached[0]) < 180.0:
        return cached[1]

    ytdlp = shutil.which("yt-dlp")
    if not ytdlp:
        raise RuntimeError("yt-dlp nao instalado no container")

    proc = subprocess.run(
        [
            ytdlp,
            "--no-warnings",
            "-f", "best[height<=720][vcodec^=avc1]/best[height<=720]/best",
            "-g",
            ch["source"],
        ],
        capture_output=True,
        text=True,
        timeout=25,
    )
    if proc.returncode != 0 or not proc.stdout.strip():
        raise RuntimeError(proc.stderr.strip() or "Canal offline no momento")
    url = proc.stdout.strip().splitlines()[0].strip()
    _RESOLVED_CACHE[ch["id"]] = (now, url)
    return url


def spawn_ffmpeg_mpegts(stream_url: str) -> subprocess.Popen:
    ffmpeg = shutil.which("ffmpeg")
    if not ffmpeg:
        raise RuntimeError("ffmpeg nao instalado no container")
    return subprocess.Popen(
        [
            ffmpeg,
            "-loglevel", "error",
            "-reconnect", "1",
            "-reconnect_streamed", "1",
            "-reconnect_delay_max", "3",
            "-i", stream_url,
            "-c", "copy",
            "-f", "mpegts",
            "pipe:1",
        ],
        stdout=subprocess.PIPE,
        stderr=subprocess.DEVNULL,
    )
