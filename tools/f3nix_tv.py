#!/usr/bin/env python3
"""
F3NIX TV — Free Legal Brazilian Portuguese Live Channels & Free Movies Proxy

Curated 100% free & legal channels in Portuguese (BR):
  - Esportes (CazeTV, GE TV, TNT Sports BR, Desimpedidos)
  - Filmes Gratis (Pluto TV Cine Sucessos, Adrenalina Pura, Terror, Suspense, Comedia, Drama, Crime, Familia, Classicos, Bang Bang + NetMovies Oficial)
  - Animes (Naruto BR, One Piece BR, Pluto TV Anime, Anime Acao, South Park)
  - Series (CSI Miami, NCIS, Star Trek TNG, Kenan & Kel, MasterChef, MacGyver, Comedy Central)
  - Infantil (Avatar, Bob Esponja, Nickelodeon Classico, Nickelodeon Toons)
  - Noticias (CNN Brasil, Jovem Pan News, SBT News, Record News, Band Jornalismo, BM&C News, Canal UOL)
  - Musica & Documentarios (MTV Biggest Pop, MTV Classic, MTV Rocks, NatureTime, Pluto Animais, Pluto Aliens, NASA Live)
"""

import os
import shutil
import subprocess
import threading
import time
from pathlib import Path

TV_CHANNELS = [
    # ---- FILMES GRATIS 24H (Pluto TV Brasil — sempre ao vivo 24/7!) ----
    {
        "id": "pluto_sucessos",
        "name": "Pluto TV Cine Sucessos",
        "category": "Filmes Gratis",
        "source": "https://jmp2.uk/plu-5f120e94a5714d00074576a1.m3u8",
        "type": "hls",
        "description": "Grandes sucessos do cinema 24h dublados/legendados gratuitamente pela Pluto TV Brasil.",
    },
    {
        "id": "pluto_adrenalina",
        "name": "Adrenalina Pura TV (Acao)",
        "category": "Filmes Gratis",
        "source": "https://jmp2.uk/plu-61b790b985706b00072cb797.m3u8",
        "type": "hls",
        "description": "Filmes de acao, thriller e adrenalina 24h gratuitos em Portugues pela Pluto TV Brasil.",
    },
    {
        "id": "pluto_terror",
        "name": "Pluto TV Cine Terror",
        "category": "Filmes Gratis",
        "source": "https://jmp2.uk/plu-5f12111c9e6c2c00078ef3bb.m3u8",
        "type": "hls",
        "description": "Maratona 24h de filmes de terror e horror gratuitos pela Pluto TV Brasil.",
    },
    {
        "id": "pluto_suspense",
        "name": "Pluto TV Filmes Suspense",
        "category": "Filmes Gratis",
        "source": "https://jmp2.uk/plu-5f171d3442a0500007362f22.m3u8",
        "type": "hls",
        "description": "Filmes de suspense, misterio e investigacao 24h gratuitos em Portugues.",
    },
    {
        "id": "pluto_comedia",
        "name": "Pluto TV Cine Comedia",
        "category": "Filmes Gratis",
        "source": "https://jmp2.uk/plu-5f12101f0b12f00007844c7c.m3u8",
        "type": "hls",
        "description": "Comedias classicas e modernas 24h gratuitamente pela Pluto TV Brasil.",
    },
    {
        "id": "pluto_drama",
        "name": "Pluto TV Cine Drama",
        "category": "Filmes Gratis",
        "source": "https://jmp2.uk/plu-5f1210d14ae1f80007bafb1d.m3u8",
        "type": "hls",
        "description": "Dramas premiados e historias marcantes 24h gratuitos pela Pluto TV Brasil.",
    },
    {
        "id": "pluto_crime",
        "name": "Pluto TV Cine Crime",
        "category": "Filmes Gratis",
        "source": "https://jmp2.uk/plu-6479ff764f5ba5000878dfe2.m3u8",
        "type": "hls",
        "description": "Filmes policiais, mafias e thrillers criminais 24h gratuitos em Portugues.",
    },
    {
        "id": "pluto_familia",
        "name": "Pluto TV Cine Familia",
        "category": "Filmes Gratis",
        "source": "https://jmp2.uk/plu-5f171f032cd22e0007f17f3d.m3u8",
        "type": "hls",
        "description": "Filmes leves e aventuras para toda a familia 24h gratuitamente pela Pluto TV.",
    },

    # ---- ESPORTES (Ao vivo em horarios de transmissao no YouTube) ----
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
        "id": "tntsportsbr",
        "name": "TNT Sports Brasil",
        "category": "Esportes",
        "source": "https://www.youtube.com/@TNTSportsBR/live",
        "type": "ytdlp",
        "description": "Futebol europeu, Champions League, debates e coberturas ao vivo gratuitas no YouTube.",
    },
    {
        "id": "desimpedidos",
        "name": "Desimpedidos",
        "category": "Esportes",
        "source": "https://www.youtube.com/@desimpedidos/live",
        "type": "ytdlp",
        "description": "Futebol, entretenimento esportivo e transmissoes ao vivo em Portugues no YouTube.",
    },
    {
        "id": "pluto_classicos",
        "name": "Pluto TV Cine Classicos",
        "category": "Filmes Gratis",
        "source": "https://jmp2.uk/plu-5fa1612a669ba0000702017b.m3u8",
        "type": "hls",
        "description": "Classicos inesqueciveis do cinema mundial 24h gratuitos em Portugues.",
    },
    {
        "id": "pluto_bangbang",
        "name": "Pluto TV Bang Bang",
        "category": "Filmes Gratis",
        "source": "https://jmp2.uk/plu-663b9dc7cb3ea10008f1a0ce.m3u8",
        "type": "hls",
        "description": "Faroestes classicos (estilo Red Dead!) 24h gratuitos pela Pluto TV Brasil.",
    },
    {
        "id": "netmovies_br",
        "name": "NetMovies Oficial (YouTube)",
        "category": "Filmes Gratis",
        "source": "https://www.youtube.com/@NetMovies/live",
        "type": "ytdlp",
        "description": "Filmes completos dublados em Portugues 100% oficiais e gratuitos no YouTube.",
    },

    # ---- ANIMES ----
    {
        "id": "pluto_naruto",
        "name": "Naruto Brasil (24h)",
        "category": "Animes",
        "source": "https://jmp2.uk/plu-5f6df5a173d7340007c559f7.m3u8",
        "type": "hls",
        "description": "Canal oficial gratuito 24h de Naruto em Portugues na Pluto TV Brasil.",
    },
    {
        "id": "pluto_onepiece",
        "name": "One Piece Brasil (24h)",
        "category": "Animes",
        "source": "https://jmp2.uk/plu-624b1c8d4321e200073ee421.m3u8",
        "type": "hls",
        "description": "Maratona oficial gratuita 24h de One Piece em Portugues na Pluto TV Brasil.",
    },
    {
        "id": "pluto_anime",
        "name": "Pluto TV Anime BR",
        "category": "Animes",
        "source": "https://jmp2.uk/plu-5f12136385bccc00070142ed.m3u8",
        "type": "hls",
        "description": "Animes classicos e shonen 24h gratuitamente pela Pluto TV Brasil.",
    },
    {
        "id": "pluto_anime_acao",
        "name": "Pluto TV Anime Acao",
        "category": "Animes",
        "source": "https://jmp2.uk/plu-604b79c558393100078faeef.m3u8",
        "type": "hls",
        "description": "Batalhas epicas e animes de acao 24h gratuitos em Portugues.",
    },
    {
        "id": "pluto_southpark",
        "name": "South Park Brasil",
        "category": "Animes",
        "source": "https://jmp2.uk/plu-609ae66b359b270007869ff1.m3u8",
        "type": "hls",
        "description": "Episodios classicos de South Park dublados 24h gratuitos pela Pluto TV.",
    },

    # ---- SERIES ----
    {
        "id": "pluto_csi",
        "name": "CSI: Miami Brasil",
        "category": "Series",
        "source": "https://jmp2.uk/plu-63eb9c5351f5d000085e8d7e.m3u8",
        "type": "hls",
        "description": "Investigacoes policiais de CSI: Miami 24h gratuitas em Portugues.",
    },
    {
        "id": "pluto_ncis",
        "name": "NCIS Brasil",
        "category": "Series",
        "source": "https://jmp2.uk/plu-63eb9fdda995710008991c54.m3u8",
        "type": "hls",
        "description": "Serie policial NCIS 24h gratuita em Portugues pela Pluto TV Brasil.",
    },
    {
        "id": "pluto_startrek",
        "name": "Jornada nas Estrelas: A Nova Geracao",
        "category": "Series",
        "source": "https://jmp2.uk/plu-69162ad79505d0f3b1ebf07d.m3u8",
        "type": "hls",
        "description": "Classico da ficcao cientifica Star Trek: TNG 24h gratuito em Portugues.",
    },
    {
        "id": "pluto_kenankel",
        "name": "Kenan & Kel Brasil",
        "category": "Series",
        "source": "https://jmp2.uk/plu-5ffcc5130fd98c0007f2e216.m3u8",
        "type": "hls",
        "description": "Comedia classica dos anos 90 Kenan & Kel 24h gratuita em Portugues.",
    },
    {
        "id": "pluto_masterchef",
        "name": "MasterChef Brasil",
        "category": "Series",
        "source": "https://jmp2.uk/plu-6077045b6031bd00078de127.m3u8",
        "type": "hls",
        "description": "Temporadas completas de MasterChef Brasil 24h gratuitas na Pluto TV.",
    },
    {
        "id": "pluto_macgyver",
        "name": "MacGyver (Classico)",
        "category": "Series",
        "source": "https://jmp2.uk/plu-63eb9dc84e83e70008abea92.m3u8",
        "type": "hls",
        "description": "Aventuras classicas de MacGyver 24h gratuitas pela Pluto TV Brasil.",
    },
    {
        "id": "pluto_comedycentral",
        "name": "Comedy Central Pluto TV",
        "category": "Series",
        "source": "https://jmp2.uk/plu-5f357e91b18f0b00073583d2.m3u8",
        "type": "hls",
        "description": "Stand-up, series de humor e especiais 24h gratuitos em Portugues.",
    },

    # ---- INFANTIL ----
    {
        "id": "pluto_avatar",
        "name": "Avatar: A Lenda de Aang",
        "category": "Infantil",
        "source": "https://jmp2.uk/plu-6759eeb1bd523200083b4f29.m3u8",
        "type": "hls",
        "description": "A saga completa de Avatar: A Lenda de Aang 24h gratuita em Portugues.",
    },
    {
        "id": "pluto_bobesponja",
        "name": "Bob Esponja Calca Quadrada",
        "category": "Infantil",
        "source": "https://jmp2.uk/plu-62545c0b002f4b0007688b61.m3u8",
        "type": "hls",
        "description": "Episodios classicos de Bob Esponja 24h gratuitos na Pluto TV Brasil.",
    },
    {
        "id": "pluto_nickclassico",
        "name": "Nickelodeon Classico",
        "category": "Infantil",
        "source": "https://jmp2.uk/plu-6824ce10c5d53e1351ceb8d1.m3u8",
        "type": "hls",
        "description": "Desenhos retro inesqueciveis da Nickelodeon 24h gratuitos em Portugues.",
    },

    # ---- NOTICIAS ----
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
        "id": "pluto_bmcnews",
        "name": "BM&C News (Economia)",
        "category": "Noticias",
        "source": "https://jmp2.uk/plu-666c9c60a7efd40008f552f0.m3u8",
        "type": "hls",
        "description": "Economia, mercado financeiro e noticias ao vivo 24h em Portugues.",
    },
    {
        "id": "pluto_uol",
        "name": "Canal UOL (Ao Vivo)",
        "category": "Noticias",
        "source": "https://jmp2.uk/plu-64b9370b409629000802d32b.m3u8",
        "type": "hls",
        "description": "Programas ao vivo, noticias, esportes e debates do UOL gratuitos.",
    },

    # ---- MUSICA & DOCUMENTARIOS ----
    {
        "id": "pluto_mtvpop",
        "name": "MTV Biggest Pop Brasil",
        "category": "Musica",
        "source": "https://jmp2.uk/plu-6047fbdbbb776a0007e7f2ff.m3u8",
        "type": "hls",
        "description": "Clipes musicais dos maiores sucessos do Pop 24h gratuitos pela Pluto TV.",
    },
    {
        "id": "pluto_mtvclassic",
        "name": "MTV Classic Brasil",
        "category": "Musica",
        "source": "https://jmp2.uk/plu-66a01dcb8561260008b0a41d.m3u8",
        "type": "hls",
        "description": "Clipes classicos dos anos 80, 90 e 2000 24h gratuitos na Pluto TV.",
    },
    {
        "id": "pluto_mtvrocks",
        "name": "MTV Rocks Brasil",
        "category": "Musica",
        "source": "https://jmp2.uk/plu-66a01e07d2d50d0008100d6a.m3u8",
        "type": "hls",
        "description": "Rock classico, alternativo e indie 24h gratuitos pela Pluto TV.",
    },
    {
        "id": "pluto_nature",
        "name": "NatureTime Brasil",
        "category": "Documentarios",
        "source": "https://jmp2.uk/plu-681ba2ad93d3d19bcab47433.m3u8",
        "type": "hls",
        "description": "Documentarios de natureza e vida selvagem em HD dublados em Portugues.",
    },
    {
        "id": "pluto_aliens",
        "name": "Pluto TV Aliens & Misterios",
        "category": "Documentarios",
        "source": "https://jmp2.uk/plu-6806d65e84f24b70109485fa.m3u8",
        "type": "hls",
        "description": "Documentarios sobre misterios do universo, ovnis e historia antiga.",
    },
    {
        "id": "nasatv",
        "name": "NASA Live (Espaco HD)",
        "category": "Documentarios",
        "source": "https://www.youtube.com/@NASA/live",
        "type": "ytdlp",
        "description": "Transmissao ao vivo oficial da Estacao Espacial Internacional e missoes da NASA.",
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


# ---- Ultra-fast In-Memory Live MJPEG Engine for Native Xbox 360 In-App Player ----

_FRAME_LOCK = threading.Lock()
_FRAME_WORKERS: dict[str, dict] = {}

QUALITY_SCALE = {
    "360p": ("512:288", "18", "11"),
    "480p": ("640:360", "15", "10"),
    "720p": ("854:480", "12", "9"),
}


def _reap_idle_workers() -> None:
    now = time.time()
    for key in list(_FRAME_WORKERS.keys()):
        w = _FRAME_WORKERS[key]
        if now - w["last_access"] > 25.0:
            w["stop"] = True
            proc = w.get("proc")
            if proc:
                try:
                    proc.terminate()
                    proc.wait(timeout=2)
                except Exception:
                    try:
                        proc.kill()
                    except Exception:
                        pass
            _FRAME_WORKERS.pop(key, None)


def _mjpeg_reader_loop(w: dict) -> None:
    proc = w["proc"]
    stdout = proc.stdout
    buf = bytearray()
    try:
        while not w["stop"]:
            chunk = stdout.read(16384)
            if not chunk:
                break
            buf.extend(chunk)
            # Extract all complete JPEG frames (\xff\xd8 ... \xff\xd9)
            while True:
                soi = buf.find(b"\xff\xd8")
                if soi == -1:
                    if len(buf) > 2:
                        del buf[:-2]
                    break
                if soi > 0:
                    del buf[:soi]
                eoi = buf.find(b"\xff\xd9", 2)
                if eoi == -1:
                    if len(buf) > 524288:
                        buf.clear()
                    break
                frame = bytes(buf[:eoi + 2])
                del buf[:eoi + 2]
                if len(frame) > 512:
                    with w["cond"]:
                        w["latest"] = frame
                        w["seq"] += 1
                        w["cond"].notify_all()
    except Exception:
        pass
    finally:
        w["alive"] = False
        with w["cond"]:
            w["cond"].notify_all()


def _ensure_mjpeg_worker(channel_id: str, quality: str = "480p") -> dict | None:
    ch = get_channel(channel_id)
    if not ch:
        return None
    q = quality if quality in QUALITY_SCALE else "480p"
    scale, fps, qv = QUALITY_SCALE[q]
    key = f"{ch['id']}_{q}"

    with _FRAME_LOCK:
        _reap_idle_workers()
        w = _FRAME_WORKERS.get(key)
        if w and w.get("alive") and w["proc"].poll() is None:
            w["last_access"] = time.time()
            return w

        ffmpeg = shutil.which("ffmpeg")
        if not ffmpeg:
            return None
        stream_url = resolve_stream_url(ch)
        proc = subprocess.Popen(
            [
                ffmpeg,
                "-loglevel", "error",
                "-reconnect", "1",
                "-reconnect_streamed", "1",
                "-reconnect_delay_max", "2",
                "-probesize", "32768",
                "-analyzeduration", "500000",
                "-fflags", "nobuffer",
                "-flags", "low_delay",
                "-re",
                "-i", stream_url,
                "-an", "-sn",
                "-vf", f"fps={fps},scale={scale}",
                "-q:v", qv,
                "-f", "image2pipe",
                "-vcodec", "mjpeg",
                "pipe:1",
            ],
            stdout=subprocess.PIPE,
            stderr=subprocess.DEVNULL,
            bufsize=0,
        )
        w = {
            "proc": proc,
            "latest": None,
            "seq": 0,
            "cond": threading.Condition(),
            "last_access": time.time(),
            "stop": False,
            "alive": True,
        }
        t = threading.Thread(target=_mjpeg_reader_loop, args=(w,), daemon=True)
        t.start()
        _FRAME_WORKERS[key] = w
        return w


def get_live_jpeg_frame(channel_id: str, quality: str = "480p") -> bytes | None:
    w = _ensure_mjpeg_worker(channel_id, quality)
    if not w:
        return None
    deadline = time.time() + 9.0
    with w["cond"]:
        while w["latest"] is None and w["alive"]:
            rem = deadline - time.time()
            if rem <= 0:
                break
            w["cond"].wait(timeout=min(rem, 0.5))
        w["last_access"] = time.time()
        return w["latest"]


def iter_mjpeg_frames(channel_id: str, quality: str = "480p"):
    """Yields consecutive live JPEG frames (bytes) as soon as ffmpeg produces them."""
    w = _ensure_mjpeg_worker(channel_id, quality)
    if not w:
        return
    last_seq = 0
    while w["alive"] and not w["stop"]:
        with w["cond"]:
            if w["seq"] == last_seq:
                w["cond"].wait(timeout=3.0)
            w["last_access"] = time.time()
            if w["seq"] != last_seq and w["latest"] is not None:
                last_seq = w["seq"]
                frame = w["latest"]
            else:
                frame = None
        if frame is not None:
            yield frame
        elif not w["alive"]:
            break


def iter_pcm_audio(channel_id: str):
    """Streams live 48 kHz stereo signed 16-bit big-endian PCM (native Xbox 360 XAudio format)."""
    ch = get_channel(channel_id)
    if not ch:
        return
    ffmpeg = shutil.which("ffmpeg")
    if not ffmpeg:
        return
    stream_url = resolve_stream_url(ch)
    proc = subprocess.Popen(
        [
            ffmpeg,
            "-loglevel", "error",
            "-reconnect", "1",
            "-reconnect_streamed", "1",
            "-reconnect_delay_max", "2",
            "-probesize", "32768",
            "-analyzeduration", "500000",
            "-fflags", "nobuffer",
            "-flags", "low_delay",
            "-re",
            "-i", stream_url,
            "-vn", "-sn",
            "-ac", "2",
            "-ar", "48000",
            "-f", "s16be",
            "pipe:1",
        ],
        stdout=subprocess.PIPE,
        stderr=subprocess.DEVNULL,
        bufsize=0,
    )
    try:
        while True:
            chunk = proc.stdout.read(4096)
            if not chunk:
                break
            yield chunk
    finally:
        try:
            proc.terminate()
            proc.wait(timeout=2)
        except Exception:
            try:
                proc.kill()
            except Exception:
                pass

