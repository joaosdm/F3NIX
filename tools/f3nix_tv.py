#!/usr/bin/env python3
"""
F3NIX TV — Free Legal Brazilian Portuguêse Live Channels & Free Movies Proxy

Curated 100% free & legal channels in Portuguêse (BR):
  - Esportes (CazeTV, GE TV, TNT Sports BR, Desimpedidos)
  - Filmes Gratis (Pluto TV Cine Sucessos, Adrenalina Pura, Terror, Suspense, Comedia, Drama, Crime, Familia, Classicos, Bang Bang + NetMovies Oficial)
  - Animes (Naruto BR, One Piece BR, Pluto TV Anime, Anime Acao, South Park)
  - Series (CSI Miami, NCIS, Star Trek TNG, Kenan & Kel, MasterChef, MacGyver, Comedy Central)
  - Infantil (Avatar, Bob Esponja, Nickelodeon Clássico, Nickelodeon Toons)
  - Noticias (CNN Brasil, Jovem Pan News, SBT News, Record News, Band Jornalismo, BM&C News, Canal UOL)
  - Musica & Documentarios (MTV Biggest Pop, MTV Classic, MTV Rocks, NatureTime, Pluto Animais, Pluto Aliens, NASA Live)
"""

import json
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
        "category": "Filmes Grátis",
        "source": "https://jmp2.uk/plu-5f120e94a5714d00074576a1.m3u8",
        "type": "hls",
        "description": "Grandes sucessos do cinema 24h dublados/legendados gratuitamente pela Pluto TV Brasil.",
    },
    {
        "id": "pluto_adrenalina",
        "name": "Adrenalina Pura TV (Ação)",
        "category": "Filmes Grátis",
        "source": "https://jmp2.uk/plu-61b790b985706b00072cb797.m3u8",
        "type": "hls",
        "description": "Filmes de ação, thriller e adrenalina 24h gratuitos em Português pela Pluto TV Brasil.",
    },
    {
        "id": "pluto_terror",
        "name": "Pluto TV Cine Terror",
        "category": "Filmes Grátis",
        "source": "https://jmp2.uk/plu-5f12111c9e6c2c00078ef3bb.m3u8",
        "type": "hls",
        "description": "Maratona 24h de filmes de terror e horror gratuitos pela Pluto TV Brasil.",
    },
    {
        "id": "pluto_suspense",
        "name": "Pluto TV Filmes Suspense",
        "category": "Filmes Grátis",
        "source": "https://jmp2.uk/plu-5f171d3442a0500007362f22.m3u8",
        "type": "hls",
        "description": "Filmes de suspense, mistério e investigação 24h gratuitos em Português.",
    },
    {
        "id": "pluto_comedia",
        "name": "Pluto TV Cine Comédia",
        "category": "Filmes Grátis",
        "source": "https://jmp2.uk/plu-5f12101f0b12f00007844c7c.m3u8",
        "type": "hls",
        "description": "Comédias clássicas e modernas 24h gratuitamente pela Pluto TV Brasil.",
    },
    {
        "id": "pluto_drama",
        "name": "Pluto TV Cine Drama",
        "category": "Filmes Grátis",
        "source": "https://jmp2.uk/plu-5f1210d14ae1f80007bafb1d.m3u8",
        "type": "hls",
        "description": "Dramas premiados e historias marcantes 24h gratuitos pela Pluto TV Brasil.",
    },
    {
        "id": "pluto_crime",
        "name": "Pluto TV Cine Crime",
        "category": "Filmes Grátis",
        "source": "https://jmp2.uk/plu-6479ff764f5ba5000878dfe2.m3u8",
        "type": "hls",
        "description": "Filmes policiais, mafias e thrillers criminais 24h gratuitos em Português.",
    },
    {
        "id": "pluto_familia",
        "name": "Pluto TV Cine Família",
        "category": "Filmes Grátis",
        "source": "https://jmp2.uk/plu-5f171f032cd22e0007f17f3d.m3u8",
        "type": "hls",
        "description": "Filmes leves e aventuras para toda a familia 24h gratuitamente pela Pluto TV.",
    },

    # ---- ESPORTES (Ao vivo em horarios de transmissao no YouTube) ----
    {
        "id": "cazetv",
        "name": "CazéTV (Ao Vivo)",
        "category": "Esportes",
        "source": "https://www.youtube.com/@CazeTV/live",
        "type": "ytdlp",
        "description": "Transmissões esportivas ao vivo, futebol, campeonatos e resenha gratuita no YouTube.",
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
        "description": "Futebol, entretenimento esportivo e transmissões ao vivo em Português no YouTube.",
    },
    {
        "id": "pluto_classicos",
        "name": "Pluto TV Cine Clássicos",
        "category": "Filmes Grátis",
        "source": "https://jmp2.uk/plu-5fa1612a669ba0000702017b.m3u8",
        "type": "hls",
        "description": "Clássicos inesquecíveis do cinema mundial 24h gratuitos em Português.",
    },
    {
        "id": "pluto_bangbang",
        "name": "Pluto TV Bang Bang",
        "category": "Filmes Grátis",
        "source": "https://jmp2.uk/plu-663b9dc7cb3ea10008f1a0ce.m3u8",
        "type": "hls",
        "description": "Faroestes classicos (estilo Red Dead!) 24h gratuitos pela Pluto TV Brasil.",
    },
    {
        "id": "netmovies_br",
        "name": "NetMovies Oficial (YouTube)",
        "category": "Filmes Grátis",
        "source": "https://www.youtube.com/@NetMovies/live",
        "type": "ytdlp",
        "description": "Filmes completos dublados em Português 100% oficiais e gratuitos no YouTube.",
    },

    # ---- ANIMES ----
    {
        "id": "pluto_naruto",
        "name": "Naruto Brasil (24h)",
        "category": "Animes",
        "source": "https://jmp2.uk/plu-5f6df5a173d7340007c559f7.m3u8",
        "type": "hls",
        "description": "Canal oficial gratuito 24h de Naruto em Português na Pluto TV Brasil.",
    },
    {
        "id": "pluto_onepiece",
        "name": "One Piece Brasil (24h)",
        "category": "Animes",
        "source": "https://jmp2.uk/plu-624b1c8d4321e200073ee421.m3u8",
        "type": "hls",
        "description": "Maratona oficial gratuita 24h de One Piece em Português na Pluto TV Brasil.",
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
        "name": "Pluto TV Anime Ação",
        "category": "Animes",
        "source": "https://jmp2.uk/plu-604b79c558393100078faeef.m3u8",
        "type": "hls",
        "description": "Batalhas epicas e animes de acao 24h gratuitos em Português.",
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
        "category": "Séries",
        "source": "https://jmp2.uk/plu-63eb9c5351f5d000085e8d7e.m3u8",
        "type": "hls",
        "description": "Investigacoes policiais de CSI: Miami 24h gratuitas em Português.",
    },
    {
        "id": "pluto_ncis",
        "name": "NCIS Brasil",
        "category": "Séries",
        "source": "https://jmp2.uk/plu-63eb9fdda995710008991c54.m3u8",
        "type": "hls",
        "description": "Serie policial NCIS 24h gratuita em Português pela Pluto TV Brasil.",
    },
    {
        "id": "pluto_startrek",
        "name": "Jornada nas Estrelas: A Nova Geracao",
        "category": "Séries",
        "source": "https://jmp2.uk/plu-69162ad79505d0f3b1ebf07d.m3u8",
        "type": "hls",
        "description": "Classico da ficcao cientifica Star Trek: TNG 24h gratuito em Português.",
    },
    {
        "id": "pluto_kenankel",
        "name": "Kenan & Kel Brasil",
        "category": "Séries",
        "source": "https://jmp2.uk/plu-5ffcc5130fd98c0007f2e216.m3u8",
        "type": "hls",
        "description": "Comedia classica dos anos 90 Kenan & Kel 24h gratuita em Português.",
    },
    {
        "id": "pluto_masterchef",
        "name": "MasterChef Brasil",
        "category": "Séries",
        "source": "https://jmp2.uk/plu-6077045b6031bd00078de127.m3u8",
        "type": "hls",
        "description": "Temporadas completas de MasterChef Brasil 24h gratuitas na Pluto TV.",
    },
    {
        "id": "pluto_macgyver",
        "name": "MacGyver (Classico)",
        "category": "Séries",
        "source": "https://jmp2.uk/plu-63eb9dc84e83e70008abea92.m3u8",
        "type": "hls",
        "description": "Aventuras classicas de MacGyver 24h gratuitas pela Pluto TV Brasil.",
    },
    {
        "id": "pluto_comedycentral",
        "name": "Comedy Central Pluto TV",
        "category": "Séries",
        "source": "https://jmp2.uk/plu-5f357e91b18f0b00073583d2.m3u8",
        "type": "hls",
        "description": "Stand-up, series de humor e especiais 24h gratuitos em Português.",
    },

    # ---- INFANTIL ----
    {
        "id": "pluto_avatar",
        "name": "Avatar: A Lenda de Aang",
        "category": "Infantil",
        "source": "https://jmp2.uk/plu-6759eeb1bd523200083b4f29.m3u8",
        "type": "hls",
        "description": "A saga completa de Avatar: A Lenda de Aang 24h gratuita em Português.",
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
        "name": "Nickelodeon Clássico",
        "category": "Infantil",
        "source": "https://jmp2.uk/plu-6824ce10c5d53e1351ceb8d1.m3u8",
        "type": "hls",
        "description": "Desenhos retro inesqueciveis da Nickelodeon 24h gratuitos em Português.",
    },

    # ---- NOTICIAS ----
    {
        "id": "cnnbrasil",
        "name": "CNN Brasil",
        "category": "Notícias",
        "source": "https://www.youtube.com/@CNNbrasil/live",
        "type": "ytdlp",
        "description": "Jornalismo ao vivo 24 horas do Brasil e do mundo gratuitamente no YouTube.",
    },
    {
        "id": "jpnews",
        "name": "Jovem Pan News",
        "category": "Notícias",
        "source": "https://www.youtube.com/@jovempannews/live",
        "type": "ytdlp",
        "description": "Noticias, analises e programas ao vivo 24h gratuitamente no YouTube.",
    },
    {
        "id": "sbtnews",
        "name": "SBT News",
        "category": "Notícias",
        "source": "https://www.youtube.com/@SBTNews/live",
        "type": "ytdlp",
        "description": "Telejornais e coberturas ao vivo do SBT gratuitos no YouTube.",
    },
    {
        "id": "recordnews",
        "name": "Record News",
        "category": "Notícias",
        "source": "https://www.youtube.com/@RecordNews/live",
        "type": "ytdlp",
        "description": "Sinal ao vivo 24h da Record News gratuito no YouTube.",
    },
    {
        "id": "bandjornalismo",
        "name": "Band Jornalismo",
        "category": "Notícias",
        "source": "https://www.youtube.com/@BandJornalismo/live",
        "type": "ytdlp",
        "description": "Programacao jornalistica ao vivo da Band gratuita no YouTube.",
    },
    {
        "id": "pluto_bmcnews",
        "name": "BM&C News (Economia)",
        "category": "Notícias",
        "source": "https://jmp2.uk/plu-666c9c60a7efd40008f552f0.m3u8",
        "type": "hls",
        "description": "Economia, mercado financeiro e noticias ao vivo 24h em Português.",
    },
    {
        "id": "pluto_uol",
        "name": "Canal UOL (Ao Vivo)",
        "category": "Notícias",
        "source": "https://jmp2.uk/plu-64b9370b409629000802d32b.m3u8",
        "type": "hls",
        "description": "Programas ao vivo, noticias, esportes e debates do UOL gratuitos.",
    },

    # ---- MUSICA & DOCUMENTARIOS ----
    {
        "id": "pluto_mtvpop",
        "name": "MTV Biggest Pop Brasil",
        "category": "Música",
        "source": "https://jmp2.uk/plu-6047fbdbbb776a0007e7f2ff.m3u8",
        "type": "hls",
        "description": "Clipes musicais dos maiores sucessos do Pop 24h gratuitos pela Pluto TV.",
    },
    {
        "id": "pluto_mtvclassic",
        "name": "MTV Classic Brasil",
        "category": "Música",
        "source": "https://jmp2.uk/plu-66a01dcb8561260008b0a41d.m3u8",
        "type": "hls",
        "description": "Clipes classicos dos anos 80, 90 e 2000 24h gratuitos na Pluto TV.",
    },
    {
        "id": "pluto_mtvrocks",
        "name": "MTV Rocks Brasil",
        "category": "Música",
        "source": "https://jmp2.uk/plu-66a01e07d2d50d0008100d6a.m3u8",
        "type": "hls",
        "description": "Rock classico, alternativo e indie 24h gratuitos pela Pluto TV.",
    },
    {
        "id": "pluto_nature",
        "name": "NatureTime Brasil",
        "category": "Documentários",
        "source": "https://jmp2.uk/plu-681ba2ad93d3d19bcab47433.m3u8",
        "type": "hls",
        "description": "Documentarios de natureza e vida selvagem em HD dublados em Português.",
    },
    {
        "id": "pluto_aliens",
        "name": "Pluto TV Aliens & Mistérios",
        "category": "Documentários",
        "source": "https://jmp2.uk/plu-6806d65e84f24b70109485fa.m3u8",
        "type": "hls",
        "description": "Documentarios sobre mistérios do universo, ovnis e historia antiga.",
    },
    {
        "id": "nasatv",
        "name": "NASA Live (Espaço HD)",
        "category": "Documentários",
        "source": "https://www.youtube.com/@NASA/live",
        "type": "ytdlp",
        "description": "Transmissao ao vivo oficial da Estacao Espacial Internacional e missoes da NASA.",
    },

    # ---- CANAIS BRASILEIROS GRATUITOS VERIFICADOS (TV ABERTA, FILMES, SERIES, NOTICIAS) ----
    {
        "id": "br_maisum",
        "name": "+MaisUm",
        "category": "Entretenimento",
        "source": "https://stream.ichibansys.com:3230/hybrid/play.m3u8",
        "type": "hls",
        "description": "Canal gratuito ao vivo em Português (Entretenimento).",
    },
    {
        "id": "br_a_e_latin_america_brazil",
        "name": "A&E Latin America Brazil",
        "category": "Entretenimento",
        "source": "http://79.127.238.228:14551",
        "type": "hls",
        "description": "Canal gratuito ao vivo em Português (Entretenimento).",
    },
    {
        "id": "br_adesso_tv",
        "name": "Adesso TV",
        "category": "TV Aberta",
        "source": "https://cdn.jmvstream.com/w/LVW-9715/LVW9715_12B26T62tm/playlist.m3u8",
        "type": "hls",
        "description": "Canal gratuito ao vivo em Português (TV Aberta).",
    },
    {
        "id": "br_agrocanal",
        "name": "AgroCanal",
        "category": "Educação",
        "source": "http://186.219.52.187/agro_canal/index.m3u8",
        "type": "hls",
        "description": "Canal gratuito ao vivo em Português (Educação).",
    },
    {
        "id": "br_araruna_tv",
        "name": "Araruna TV",
        "category": "TV Aberta",
        "source": "https://video05.logicahost.com.br/ararunatv/ararunatv/playlist.m3u8",
        "type": "hls",
        "description": "Canal gratuito ao vivo em Português (TV Aberta).",
    },
    {
        "id": "br_aratu_on",
        "name": "Aratu On",
        "category": "Notícias",
        "source": "https://cdn.live.br1.jmvstream.com/w/LVW-9359/LVW9359_XSyReL0QVf/playlist.m3u8",
        "type": "hls",
        "description": "Canal gratuito ao vivo em Português (Notícias).",
    },
    {
        "id": "br_bet_pluto_tv_br",
        "name": "BET Pluto TV BR",
        "category": "Entretenimento",
        "source": "https://jmp2.uk/plu-5ff768b6a4c8b80008498610.m3u8",
        "type": "hls",
        "description": "Canal gratuito ao vivo em Português (Entretenimento).",
    },
    {
        "id": "br_blitstv",
        "name": "Blitstv",
        "category": "Entretenimento",
        "source": "https://stmv1.transmissaodigital.com/blitstv/blitstv/playlist.m3u8",
        "type": "hls",
        "description": "Canal gratuito ao vivo em Português (Entretenimento).",
    },
    {
        "id": "br_canal_38",
        "name": "Canal 38",
        "category": "Notícias",
        "source": "https://cdn.jmvstream.com/w/LVW-8503/LVW8503_d0V5oduFlK/playlist.m3u8",
        "type": "hls",
        "description": "Canal gratuito ao vivo em Português (Notícias).",
    },
    {
        "id": "br_canal_educacao",
        "name": "Canal Educacao",
        "category": "Educação",
        "source": "https://canaleducacao-stream.ebc.com.br/index.m3u8",
        "type": "hls",
        "description": "Canal gratuito ao vivo em Português (Educação).",
    },
    {
        "id": "br_canal_fdr",
        "name": "Canal FDR",
        "category": "Educação",
        "source": "https://v-us-01.wisestream.io/memfs/e4ade538-7924-4359-81ef-b9d4dd229e91.m3u8",
        "type": "hls",
        "description": "Canal gratuito ao vivo em Português (Educação).",
    },
    {
        "id": "br_canal_metropolitano_de_noticias",
        "name": "Canal Metropolitano de Noticias",
        "category": "Notícias",
        "source": "https://stmv5.samcast.com.br/claudio8701/claudio8701/playlist.m3u8",
        "type": "hls",
        "description": "Canal gratuito ao vivo em Português (Notícias).",
    },
    {
        "id": "br_canal_rural",
        "name": "Canal Rural",
        "category": "TV Aberta",
        "source": "http://186.219.52.187/canal_rural/index.m3u8",
        "type": "hls",
        "description": "Canal gratuito ao vivo em Português (TV Aberta).",
    },
    {
        "id": "br_canal_sete",
        "name": "Canal Sete",
        "category": "TV Aberta",
        "source": "http://play.canalsete.com.br:1935/canalsete/xpl-c7_source/playlist.m3u8",
        "type": "hls",
        "description": "Canal gratuito ao vivo em Português (TV Aberta).",
    },
    {
        "id": "br_canal_uol",
        "name": "Canal UOL",
        "category": "TV Aberta",
        "source": "https://video24.mais.uol.com.br/live/6146.m3u8",
        "type": "hls",
        "description": "Canal gratuito ao vivo em Português (TV Aberta).",
    },
    {
        "id": "br_cartoon_network_latin_america_br",
        "name": "Cartoon Network Latin America Brazil",
        "category": "Animes & Desenhos",
        "source": "https://cdn-1.netplaygo.com.br/CARTOON_NETWORK/playlist.m3u8",
        "type": "hls",
        "description": "Canal gratuito ao vivo em Português (Animes & Desenhos).",
    },
    {
        "id": "br_cartoonito_latin_america_brazil",
        "name": "Cartoonito Latin America Brazil",
        "category": "Animes & Desenhos",
        "source": "https://cdn-1.netplaygo.com.br/CARTOONITO/playlist.m3u8",
        "type": "hls",
        "description": "Canal gratuito ao vivo em Português (Animes & Desenhos).",
    },
    {
        "id": "br_catve2",
        "name": "Catve2",
        "category": "TV Aberta",
        "source": "https://5b33b873179a2.streamlock.net:1443/catve2/catve2/playlist.m3u8",
        "type": "hls",
        "description": "Canal gratuito ao vivo em Português (TV Aberta).",
    },
    {
        "id": "br_chroma_tv",
        "name": "Chroma TV",
        "category": "Entretenimento",
        "source": "https://5c483b9d1019c.streamlock.net/8054/8054/playlist.m3u8",
        "type": "hls",
        "description": "Canal gratuito ao vivo em Português (Entretenimento).",
    },
    {
        "id": "br_classique_tv",
        "name": "Classique TV",
        "category": "Filmes Grátis",
        "source": "https://stmv1.srvif.com/classique/classique/playlist.m3u8",
        "type": "hls",
        "description": "Canal gratuito ao vivo em Português (Filmes Grátis).",
    },
    {
        "id": "br_comedy_central_brasil",
        "name": "Comedy Central Brasil",
        "category": "Entretenimento",
        "source": "https://stmv2.srvif.com/gafeab/gafeab/playlist.m3u8",
        "type": "hls",
        "description": "Canal gratuito ao vivo em Português (Entretenimento).",
    },
    {
        "id": "br_conecta_mais_tv",
        "name": "Conecta Mais TV",
        "category": "Entretenimento",
        "source": "https://adylnet.streampool.net/10324/live/hls/Conecta/index.m3u8",
        "type": "hls",
        "description": "Canal gratuito ao vivo em Português (Entretenimento).",
    },
    {
        "id": "br_conectv_brasil",
        "name": "ConecTV Brasil",
        "category": "TV Aberta",
        "source": "https://stream01.msolutionbrasil.com.br/hls/conectv/live.m3u8",
        "type": "hls",
        "description": "Canal gratuito ao vivo em Português (TV Aberta).",
    },
    {
        "id": "br_conexao_tv",
        "name": "Conexao TV",
        "category": "TV Aberta",
        "source": "https://5ffab78b24f94.streamlock.net/conexaotv/conexaotv/playlist.m3u8",
        "type": "hls",
        "description": "Canal gratuito ao vivo em Português (TV Aberta).",
    },
    {
        "id": "br_cultura_fast",
        "name": "Cultura Fast",
        "category": "TV Aberta",
        "source": "https://fpa-gateway.tvcultura.com.br:8181/memfs/606caef0-a290-413d-9f1f-8fcdb3a73831.m3u8",
        "type": "hls",
        "description": "Canal gratuito ao vivo em Português (TV Aberta).",
    },
    {
        "id": "br_demais_tv",
        "name": "Demais TV",
        "category": "TV Aberta",
        "source": "https://stmv1.samcast.com.br/demaistv6503/demaistv6503/playlist.m3u8",
        "type": "hls",
        "description": "Canal gratuito ao vivo em Português (TV Aberta).",
    },
    {
        "id": "br_detetives_medicos",
        "name": "Detetives Medicos",
        "category": "Documentários",
        "source": "https://jmp2.uk/plu-638df93ae2f2a3000737c168.m3u8",
        "type": "hls",
        "description": "Canal gratuito ao vivo em Português (Documentários).",
    },
    {
        "id": "br_diff_rent_strokes_arnold",
        "name": "Diff'rent Strokes Arnold",
        "category": "Séries",
        "source": "https://jmp2.uk/plu-61f1d27a189ed10007b7393e.m3u8",
        "type": "hls",
        "description": "Canal gratuito ao vivo em Português (Séries).",
    },
    {
        "id": "br_discovery_kids_latin_america_bra",
        "name": "Discovery Kids Latin America Brazil",
        "category": "Infantil",
        "source": "https://cdn-1.netplaygo.com.br/DISCOVERY_KIDS/playlist.m3u8",
        "type": "hls",
        "description": "Canal gratuito ao vivo em Português (Infantil).",
    },
    {
        "id": "br_discovery_science_latin_america_",
        "name": "Discovery Science Latin America Brazil",
        "category": "TV Aberta",
        "source": "https://cdn-6.nxplay.com.br/DISCOVERY_SCIENCE/index.m3u8",
        "type": "hls",
        "description": "Canal gratuito ao vivo em Português (TV Aberta).",
    },
    {
        "id": "br_discovery_turbo_latin_america_br",
        "name": "Discovery Turbo Latin America Brazil",
        "category": "TV Aberta",
        "source": "https://cdn-6.nxplay.com.br/DISCOVERY_TURBO/index.m3u8",
        "type": "hls",
        "description": "Canal gratuito ao vivo em Português (TV Aberta).",
    },
    {
        "id": "br_dreamworks_channel_latin_america",
        "name": "DreamWorks Channel Latin America Brazil",
        "category": "Animes & Desenhos",
        "source": "https://cdn-6.nxplay.com.br/DREAMWORKS/index.m3u8",
        "type": "hls",
        "description": "Canal gratuito ao vivo em Português (Animes & Desenhos).",
    },
    {
        "id": "br_elemental_channel",
        "name": "Elemental Channel",
        "category": "Entretenimento",
        "source": "https://stmv1.samcast.com.br/ricardo2194/ricardo2194/playlist.m3u8",
        "type": "hls",
        "description": "Canal gratuito ao vivo em Português (Entretenimento).",
    },
    {
        "id": "br_elytv",
        "name": "ElyTV",
        "category": "Entretenimento",
        "source": "https://stmv1.srvsite.com/ely/ely/playlist.m3u8",
        "type": "hls",
        "description": "Canal gratuito ao vivo em Português (Entretenimento).",
    },
    {
        "id": "br_eutv",
        "name": "EUTV",
        "category": "TV Aberta",
        "source": "https://srt01.logicahost.com.br/kc_eutv/index.m3u8",
        "type": "hls",
        "description": "Canal gratuito ao vivo em Português (TV Aberta).",
    },
    {
        "id": "br_failarmy_brazil",
        "name": "FailArmy Brazil",
        "category": "Entretenimento",
        "source": "https://jmp2.uk/plu-5f5141c1605ddf000748eb1b.m3u8",
        "type": "hls",
        "description": "Canal gratuito ao vivo em Português (Entretenimento).",
    },
    {
        "id": "br_fala_litoral",
        "name": "Fala Litoral",
        "category": "TV Aberta",
        "source": "https://5c483b9d1019c.streamlock.net/falalitoraltv/falalitoraltv/playlist.m3u8",
        "type": "hls",
        "description": "Canal gratuito ao vivo em Português (TV Aberta).",
    },
    {
        "id": "br_fifa_portuguese",
        "name": "FIFA+ Portuguese",
        "category": "Esportes",
        "source": "https://e3be9ac5.wurl.com/master/f36d25e7e52f1ba8d7e56eb859c636563214f541/TEctYnJfRklGQVBsdXNQb3J0dWd1ZXNlX0hMUw/playlist.m3u8",
        "type": "hls",
        "description": "Canal gratuito ao vivo em Português (Esportes).",
    },
    {
        "id": "br_food_network_latin_america_brazi",
        "name": "Food Network Latin America Brazil",
        "category": "Entretenimento",
        "source": "https://cdn-6.nxplay.com.br/FOOD_NETWORK/index.m3u8",
        "type": "hls",
        "description": "Canal gratuito ao vivo em Português (Entretenimento).",
    },
    {
        "id": "br_globonews",
        "name": "GloboNews",
        "category": "Notícias",
        "source": "http://79.127.238.228:14093",
        "type": "hls",
        "description": "Canal gratuito ao vivo em Português (Notícias).",
    },
    {
        "id": "br_icarly",
        "name": "iCarly",
        "category": "Séries",
        "source": "https://jmp2.uk/plu-620ff46e0a576e0007dc2f89.m3u8",
        "type": "hls",
        "description": "Canal gratuito ao vivo em Português (Séries).",
    },
    {
        "id": "br_j3news_tv",
        "name": "J3NEWS TV",
        "category": "Notícias",
        "source": "https://video01.brascast.com/d92ebb4f/d92ebb4f/playlist.m3u8",
        "type": "hls",
        "description": "Canal gratuito ao vivo em Português (Notícias).",
    },
    {
        "id": "br_jornada_nas_estrelas_deep_space_",
        "name": "Jornada nas Estrelas: Deep Space Nine",
        "category": "Séries",
        "source": "https://jmp2.uk/plu-69162af591700f4c4c135c95.m3u8",
        "type": "hls",
        "description": "Canal gratuito ao vivo em Português (Séries).",
    },
    {
        "id": "br_jornada_nas_estrelas_voyager",
        "name": "Jornada nas Estrelas: Voyager",
        "category": "Séries",
        "source": "https://jmp2.uk/plu-69162b1ef189e235142b17ab.m3u8",
        "type": "hls",
        "description": "Canal gratuito ao vivo em Português (Séries).",
    },
    {
        "id": "br_kpoptv_play",
        "name": "KpopTV Play",
        "category": "Música",
        "source": "https://live.kpoptv.top/cdn/index.m3u8",
        "type": "hls",
        "description": "Canal gratuito ao vivo em Português (Música).",
    },
    {
        "id": "br_kuriakos_kids",
        "name": "Kuriakos Kids",
        "category": "Animes & Desenhos",
        "source": "https://w2.manasat.com/kkids/smil:kkids.smil/playlist.m3u8",
        "type": "hls",
        "description": "Canal gratuito ao vivo em Português (Animes & Desenhos).",
    },
    {
        "id": "br_lamore_rock_show_webtv",
        "name": "Lamore Rock Show WebTV",
        "category": "Música",
        "source": "https://a.cdni.live/rodrigo2364/rodrigo2364/playlist.m3u8",
        "type": "hls",
        "description": "Canal gratuito ao vivo em Português (Música).",
    },
    {
        "id": "br_loading",
        "name": "Loading",
        "category": "Entretenimento",
        "source": "https://stmv1.srvif.com/loadingtv/loadingtv/playlist.m3u8",
        "type": "hls",
        "description": "Canal gratuito ao vivo em Português (Entretenimento).",
    },
    {
        "id": "br_mytime_movie_network_brazil",
        "name": "MyTime Movie Network (Brazil)",
        "category": "Filmes Grátis",
        "source": "https://appletree-mytime-samsungbrazil.amagi.tv/playlist.m3u8",
        "type": "hls",
        "description": "Canal gratuito ao vivo em Português (Filmes Grátis).",
    },
    {
        "id": "br_nickonline_hd",
        "name": "NickOnline HD",
        "category": "Animes & Desenhos",
        "source": "https://x1co.com.br/hls/stream.m3u8",
        "type": "hls",
        "description": "Canal gratuito ao vivo em Português (Animes & Desenhos).",
    },
    {
        "id": "br_o_dia_tv",
        "name": "O Dia TV",
        "category": "TV Aberta",
        "source": "https://6836041ea1117.streamlock.net/tvodia/tvodia/playlist.m3u8",
        "type": "hls",
        "description": "Canal gratuito ao vivo em Português (TV Aberta).",
    },
    {
        "id": "br_petlovers_tv",
        "name": "Petlovers TV",
        "category": "Entretenimento",
        "source": "https://video04.logicahost.com.br/petloverstv/petloverstv/playlist.m3u8",
        "type": "hls",
        "description": "Canal gratuito ao vivo em Português (Entretenimento).",
    },
    {
        "id": "br_plena_tv",
        "name": "Plena TV",
        "category": "Notícias",
        "source": "https://cdn.jmvstream.com/w/LVW-9591/LVW9591_PmXtgATnaS/playlist.m3u8",
        "type": "hls",
        "description": "Canal gratuito ao vivo em Português (Notícias).",
    },
    {
        "id": "br_pluto_tv_misterios",
        "name": "Pluto TV Misterios",
        "category": "Educação",
        "source": "https://jmp2.uk/plu-5fac52f142044f00078e2a51.m3u8",
        "type": "hls",
        "description": "Canal gratuito ao vivo em Português (Educação).",
    },
    {
        "id": "br_primer_tv",
        "name": "Primer TV",
        "category": "TV Aberta",
        "source": "http://200.194.238.229:8383/live/primer/playlist.m3u8",
        "type": "hls",
        "description": "Canal gratuito ao vivo em Português (TV Aberta).",
    },
    {
        "id": "br_rbatv",
        "name": "RBATV",
        "category": "TV Aberta",
        "source": "https://cdn.live.br1.jmvstream.com/w/LVW-15748/LVW15748_Yed7yzLuRC/playlist.m3u8",
        "type": "hls",
        "description": "Canal gratuito ao vivo em Português (TV Aberta).",
    },
    {
        "id": "br_record",
        "name": "Record",
        "category": "TV Aberta",
        "source": "https://cdn.jmvstream.com/w/LVW-10842/LVW10842_513N26MDBL/chunklist.m3u8",
        "type": "hls",
        "description": "Canal gratuito ao vivo em Português (TV Aberta).",
    },
    {
        "id": "br_recordtv_interior_sp",
        "name": "RecordTV Interior SP",
        "category": "TV Aberta",
        "source": "http://200.77.176.130:8000/udp/224.0.0.4:49152",
        "type": "hls",
        "description": "Canal gratuito ao vivo em Português (TV Aberta).",
    },
    {
        "id": "br_recordtv_sao_paulo",
        "name": "RecordTV Sao Paulo",
        "category": "TV Aberta",
        "source": "https://cdn-6.nxplay.com.br/RECORD_SP/index.m3u8",
        "type": "hls",
        "description": "Canal gratuito ao vivo em Português (TV Aberta).",
    },
    {
        "id": "br_red_bull_tv_br",
        "name": "Red Bull TV BR",
        "category": "TV Aberta",
        "source": "https://d03ae6b5c6724c24867e97a3dc04934a.mediatailor.us-west-2.amazonaws.com/v1/master/ba62fe743df0fe93366eba3a257d792884136c7f/LINEAR-1026-WORBBRPTFAST-WHALETVPLUS/1026/hls/master/playlist.m3u8",
        "type": "hls",
        "description": "Canal gratuito ao vivo em Português (TV Aberta).",
    },
    {
        "id": "br_rede_brasil",
        "name": "Rede Brasil",
        "category": "TV Aberta",
        "source": "https://redebrasil.nuvemplay.live/hls/stream.m3u8",
        "type": "hls",
        "description": "Canal gratuito ao vivo em Português (TV Aberta).",
    },
    {
        "id": "br_rede_minas",
        "name": "Rede Minas",
        "category": "Educação",
        "source": "https://8hzcavccys.zoeweb.tv/redeminas/ngrp:redeminas_all/playlist.m3u8",
        "type": "hls",
        "description": "Canal gratuito ao vivo em Português (Educação).",
    },
    {
        "id": "br_rede_ngt",
        "name": "Rede NGT",
        "category": "Entretenimento",
        "source": "https://isaocorp.cloudecast.com/ngt/index.m3u8",
        "type": "hls",
        "description": "Canal gratuito ao vivo em Português (Entretenimento).",
    },
    {
        "id": "br_rede_sbc",
        "name": "REDE SBC",
        "category": "TV Aberta",
        "source": "https://video01.brascast.com/rede1250/rede1250/playlist.m3u8",
        "type": "hls",
        "description": "Canal gratuito ao vivo em Português (TV Aberta).",
    },
    {
        "id": "br_rede_sptv",
        "name": "Rede SPTV",
        "category": "TV Aberta",
        "source": "https://video01.logicahost.com.br/websptv/websptv/playlist.m3u8",
        "type": "hls",
        "description": "Canal gratuito ao vivo em Português (TV Aberta).",
    },
    {
        "id": "br_rede_tv_mais",
        "name": "Rede TV! Mais",
        "category": "TV Aberta",
        "source": "https://cdn.live.br1.jmvstream.com/webtv/AVJ-15235/playlist/playlist.m3u8",
        "type": "hls",
        "description": "Canal gratuito ao vivo em Português (TV Aberta).",
    },
    {
        "id": "br_redetv_parana",
        "name": "RedeTV! Parana",
        "category": "TV Aberta",
        "source": "https://tv01.zas.media:1936/redetvparana/redetvparana/playlist.m3u8",
        "type": "hls",
        "description": "Canal gratuito ao vivo em Português (TV Aberta).",
    },
    {
        "id": "br_sbt_interior",
        "name": "SBT Interior",
        "category": "TV Aberta",
        "source": "https://cdn.jmvstream.com/w/LVW-10801/LVW10801_Xvg4R0u57n/playlist.m3u8",
        "type": "hls",
        "description": "Canal gratuito ao vivo em Português (TV Aberta).",
    },
    {
        "id": "br_sou_tv",
        "name": "SOU TV",
        "category": "TV Aberta",
        "source": "https://video10.logicahost.com.br/soutv/soutv/playlist.m3u8",
        "type": "hls",
        "description": "Canal gratuito ao vivo em Português (TV Aberta).",
    },
    {
        "id": "br_stz_tv",
        "name": "STZ TV",
        "category": "Documentários",
        "source": "https://cdn.live.br1.jmvstream.com/webtv/AVJ-12952/playlist/playlist.m3u8",
        "type": "hls",
        "description": "Canal gratuito ao vivo em Português (Documentários).",
    },
    {
        "id": "br_tcm_10_hd",
        "name": "TCM 10 HD",
        "category": "Notícias",
        "source": "https://live.tcm10.com.br/tcm10hd/stream.m3u8",
        "type": "hls",
        "description": "Canal gratuito ao vivo em Português (Notícias).",
    },
    {
        "id": "br_tele_6",
        "name": "TELE 6",
        "category": "TV Aberta",
        "source": "https://183.giatvcdn.com/ssh101/ssh101/tele6/playlist.m3u8",
        "type": "hls",
        "description": "Canal gratuito ao vivo em Português (TV Aberta).",
    },
    {
        "id": "br_telecine_action",
        "name": "Telecine Action",
        "category": "Filmes Grátis",
        "source": "http://46.151.196.223:14326",
        "type": "hls",
        "description": "Canal gratuito ao vivo em Português (Filmes Grátis).",
    },
    {
        "id": "br_times_brasil",
        "name": "Times Brasil",
        "category": "Notícias",
        "source": "https://ssai2-ads.api.leiniao.com/global-adinsertion-api/hls/live/v2/21fdb6dd7491406bba86497a24390a25/playlist.m3u8",
        "type": "hls",
        "description": "Canal gratuito ao vivo em Português (Notícias).",
    },
    {
        "id": "br_tlc_latin_america_brazil",
        "name": "TLC Latin America Brazil",
        "category": "Entretenimento",
        "source": "http://79.127.238.228:14433",
        "type": "hls",
        "description": "Canal gratuito ao vivo em Português (Entretenimento).",
    },
    {
        "id": "br_tooncast_brasil",
        "name": "Tooncast Brasil",
        "category": "Infantil",
        "source": "https://srv2.zcast.com.br/guilherme3439/guilherme3439/playlist.m3u8",
        "type": "hls",
        "description": "Canal gratuito ao vivo em Português (Infantil).",
    },
    {
        "id": "br_trace_brazuca_hd",
        "name": "Trace Brazuca HD",
        "category": "Música",
        "source": "https://cdn-uw2-prod.tsv2.amagi.tv/linear/amg01131-tracetv-tracebrazuca-samsungbr/playlist.m3u8",
        "type": "hls",
        "description": "Canal gratuito ao vivo em Português (Música).",
    },
    {
        "id": "br_tv_aldeia",
        "name": "TV Aldeia",
        "category": "TV Aberta",
        "source": "https://stmv1.samcast.com.br/giovane7843/giovane7843/playlist.m3u8",
        "type": "hls",
        "description": "Canal gratuito ao vivo em Português (TV Aberta).",
    },
    {
        "id": "br_tv_alianca_catarinense",
        "name": "TV Alianca Catarinense",
        "category": "TV Aberta",
        "source": "https://video01.logicahost.com.br/tvalianca/tvalianca/playlist.m3u8",
        "type": "hls",
        "description": "Canal gratuito ao vivo em Português (TV Aberta).",
    },
    {
        "id": "br_tv_alternativa",
        "name": "TV Alternativa",
        "category": "TV Aberta",
        "source": "https://stmv5.samcast.com.br/wagner7919/wagner7919/playlist.m3u8",
        "type": "hls",
        "description": "Canal gratuito ao vivo em Português (TV Aberta).",
    },
    {
        "id": "br_tv_arapuan",
        "name": "TV Arapuan",
        "category": "TV Aberta",
        "source": "https://5b7f3c45ab7c2.streamlock.net/arapuan/ngrp:arapuan_all/playlist.m3u8",
        "type": "hls",
        "description": "Canal gratuito ao vivo em Português (TV Aberta).",
    },
    {
        "id": "br_tv_brics_portuguese",
        "name": "TV BRICS Portuguese",
        "category": "TV Aberta",
        "source": "https://porbrics.mediacdn.ru/cdn/brics/portuguese/playlist.m3u8",
        "type": "hls",
        "description": "Canal gratuito ao vivo em Português (TV Aberta).",
    },
    {
        "id": "br_tv_caravelas",
        "name": "TV Caravelas",
        "category": "TV Aberta",
        "source": "https://video09.logicahost.com.br/tvcaravelas/tvcaravelas/playlist.m3u8",
        "type": "hls",
        "description": "Canal gratuito ao vivo em Português (TV Aberta).",
    },
    {
        "id": "br_tv_comunitaria",
        "name": "TV Comunitaria",
        "category": "TV Aberta",
        "source": "https://5b7f3c45ab7c2.streamlock.net/8008/smil:8008.smil/playlist.m3u8?DVR=",
        "type": "hls",
        "description": "Canal gratuito ao vivo em Português (TV Aberta).",
    },
    {
        "id": "br_tv_curuca",
        "name": "TV Curuca",
        "category": "Entretenimento",
        "source": "https://stmv1.srvif.com/tvcurucasp/tvcurucasp/playlist.m3u8",
        "type": "hls",
        "description": "Canal gratuito ao vivo em Português (Entretenimento).",
    },
    {
        "id": "br_tv_difusao",
        "name": "TV Difusao",
        "category": "TV Aberta",
        "source": "https://tvdsoultv.acessaradios.com.br/tvdsoultv/tvdsoultv.stream/playlist.m3u8",
        "type": "hls",
        "description": "Canal gratuito ao vivo em Português (TV Aberta).",
    },
    {
        "id": "br_tv_grande_natal_hdtv_brasil",
        "name": "TV GRANDE NATAL HDTV BRASIL",
        "category": "Entretenimento",
        "source": "http://tvgrandenatalhd.duckdns.org:8080/hls/live.m3u8",
        "type": "hls",
        "description": "Canal gratuito ao vivo em Português (Entretenimento).",
    },
    {
        "id": "br_tv_life_america",
        "name": "TV Life America",
        "category": "Documentários",
        "source": "https://streaming.cloudecast.com/hls/tvlifeamerica/index.m3u8",
        "type": "hls",
        "description": "Canal gratuito ao vivo em Português (Documentários).",
    },
    {
        "id": "br_tv_mais_marica",
        "name": "TV Mais Marica",
        "category": "TV Aberta",
        "source": "https://5cf4a2c2512a2.streamlock.net/tvmaismarica/tvmaismarica/playlist.m3u8",
        "type": "hls",
        "description": "Canal gratuito ao vivo em Português (TV Aberta).",
    },
    {
        "id": "br_tv_marajoara",
        "name": "TV Marajoara",
        "category": "TV Aberta",
        "source": "https://tv02.zas.media:1936/tvmarajoara/tvmarajoara/playlist.m3u8",
        "type": "hls",
        "description": "Canal gratuito ao vivo em Português (TV Aberta).",
    },
    {
        "id": "br_tv_mega_brejo_hd_1080i",
        "name": "TV Mega Brejo HD (1080i)",
        "category": "Entretenimento",
        "source": "https://video11.logicahost.com.br/megabrejo/megabrejo/playlist.m3u8",
        "type": "hls",
        "description": "Canal gratuito ao vivo em Português (Entretenimento).",
    },
    {
        "id": "br_tv_passo_fundo",
        "name": "TV Passo Fundo",
        "category": "TV Aberta",
        "source": "https://5a57bda70564a.streamlock.net/tvpasso/tvpasso.sdp/playlist.m3u8",
        "type": "hls",
        "description": "Canal gratuito ao vivo em Português (TV Aberta).",
    },
    {
        "id": "br_tv_petropolis",
        "name": "TV Petropolis",
        "category": "TV Aberta",
        "source": "https://video02.logicahost.com.br/tvpetropolis/tvpetropolis/playlist.m3u8",
        "type": "hls",
        "description": "Canal gratuito ao vivo em Português (TV Aberta).",
    },
    {
        "id": "br_tv_sao_raimundo",
        "name": "TV Sao Raimundo",
        "category": "TV Aberta",
        "source": "https://stmv1.voxtvhd.com.br/9030/9030/playlist.m3u8",
        "type": "hls",
        "description": "Canal gratuito ao vivo em Português (TV Aberta).",
    },
    {
        "id": "br_tv_series",
        "name": "TV Series",
        "category": "Séries",
        "source": "https://stmv1.srvif.com/tvserie/tvserie/playlist.m3u8",
        "type": "hls",
        "description": "Canal gratuito ao vivo em Português (Séries).",
    },
    {
        "id": "br_tv_vicosa",
        "name": "TV Vicosa",
        "category": "Entretenimento",
        "source": "http://wz4.dnip.com.br/fratevitv/fratevitv.sdp/playlist.m3u8",
        "type": "hls",
        "description": "Canal gratuito ao vivo em Português (Entretenimento).",
    },
    {
        "id": "br_tv_zoom",
        "name": "TV Zoom",
        "category": "Entretenimento",
        "source": "https://cdn.jmvstream.com/w/LVW-9730/LVW9730_LmUwslM8jt/playlist.m3u8",
        "type": "hls",
        "description": "Canal gratuito ao vivo em Português (Entretenimento).",
    },
    {
        "id": "br_tv_pet",
        "name": "TV+Pet",
        "category": "Entretenimento",
        "source": "https://stmv5.samcast.com.br/tvmaispet6354/tvmaispet6354/playlist.m3u8",
        "type": "hls",
        "description": "Canal gratuito ao vivo em Português (Entretenimento).",
    },
    {
        "id": "br_tvcom_maceio",
        "name": "TVCOM Maceio",
        "category": "TV Aberta",
        "source": "https://srv5.zcast.com.br/tvcommaceio/tvcommaceio/playlist.m3u8",
        "type": "hls",
        "description": "Canal gratuito ao vivo em Português (TV Aberta).",
    },
    {
        "id": "br_tve_rs",
        "name": "TVE RS",
        "category": "Documentários",
        "source": "https://streaming.procergs.com.br:8443/tve/stve/playlist.m3u8",
        "type": "hls",
        "description": "Canal gratuito ao vivo em Português (Documentários).",
    },
    {
        "id": "br_tvitape",
        "name": "TVitape",
        "category": "TV Aberta",
        "source": "https://stream01.msolutionbrasil.com.br/hls/tvitape/live.m3u8",
        "type": "hls",
        "description": "Canal gratuito ao vivo em Português (TV Aberta).",
    },
    {
        "id": "br_tvlatinasat",
        "name": "TVLatinaSat",
        "category": "TV Aberta",
        "source": "https://www.latinasat.com.br/hls/live/stream/index.m3u8",
        "type": "hls",
        "description": "Canal gratuito ao vivo em Português (TV Aberta).",
    },
    {
        "id": "br_tvnbn",
        "name": "TVNBN",
        "category": "TV Aberta",
        "source": "https://cdn.jmvstream.com/w/LVW-8410/LVW8410_uiZOVm6vz1/playlist.m3u8",
        "type": "hls",
        "description": "Canal gratuito ao vivo em Português (TV Aberta).",
    },
    {
        "id": "br_uma_tv",
        "name": "UMA TV",
        "category": "Entretenimento",
        "source": "https://umatv.nuvemplay.live/hls/stream.m3u8",
        "type": "hls",
        "description": "Canal gratuito ao vivo em Português (Entretenimento).",
    },
    {
        "id": "br_unisul_tv",
        "name": "Unisul TV",
        "category": "Documentários",
        "source": "https://sitetv.brasilstream.com.br/hls/sitetv/index.m3u8?token=",
        "type": "hls",
        "description": "Canal gratuito ao vivo em Português (Documentários).",
    },
    {
        "id": "br_veja_tv",
        "name": "VEJA+ TV",
        "category": "Notícias",
        "source": "https://gpa-vja.otteravision.com/gpa/vja/vja.m3u8",
        "type": "hls",
        "description": "Canal gratuito ao vivo em Português (Notícias).",
    },
    {
        "id": "br_xsports_576i",
        "name": "Xsports (576i)",
        "category": "Esportes",
        "source": "http://186.219.52.187/zoomoo/index.m3u8",
        "type": "hls",
        "description": "Canal gratuito ao vivo em Português (Esportes).",
    },
]

_RESOLVED_CACHE: dict[str, tuple[float, str]] = {}
_EXTRA_CATALOG_PATH = Path(os.environ.get("F3NIX_TV_EXTRA_JSON", "/data/tv_catalog_extra.json"))
_EXTRA_CATALOG_CACHE: tuple[float, list[dict]] = (0.0, [])


def get_all_channels() -> list[dict]:
    """Returns curated TV_CHANNELS + any cron-discovered entries from /data/tv_catalog_extra.json (deduplicated)."""
    global _EXTRA_CATALOG_CACHE
    extra: list[dict] = []
    try:
        if _EXTRA_CATALOG_PATH.exists():
            mtime = _EXTRA_CATALOG_PATH.stat().st_mtime
            if mtime != _EXTRA_CATALOG_CACHE[0]:
                data = json.loads(_EXTRA_CATALOG_PATH.read_text(encoding="utf-8"))
                loaded = data.get("channels", []) if isinstance(data, dict) else []
                _EXTRA_CATALOG_CACHE = (mtime, loaded)
            extra = _EXTRA_CATALOG_CACHE[1]
    except Exception:
        extra = []

    if not extra:
        return list(VOD_MOVIES) + [c for c in TV_CHANNELS if c.get("category") != "Filmes On Demand"]

    merged = list(VOD_MOVIES) + [c for c in TV_CHANNELS if c.get("category") != "Filmes On Demand"]
    seen_ids = {c["id"] for c in merged}
    seen_sources = {c["source"].strip() for c in merged}
    for ch in extra:
        cid = ch.get("id")
        src = (ch.get("source") or "").strip()
        if cid and src and cid not in seen_ids and src not in seen_sources:
            seen_ids.add(cid)
            seen_sources.add(src)
            merged.append(ch)
    return merged


def _clean_pipe(val: str) -> str:
    return str(val).replace("|", " ").replace("\r", " ").replace("\n", " ").strip()


def list_channels_text(base_url: str) -> bytes:
    lines = []
    for ch in get_all_channels():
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
    for ch in get_all_channels():
        lines.append(f'#EXTINF:-1 group-title="{ch["category"]}",{ch["name"]}')
        lines.append(f"{base_url.rstrip('/')}/api/tv/stream?id={ch['id']}")
    return ("\n".join(lines) + "\n").encode("utf-8")


def list_channels_json(base_url: str) -> bytes:
    """JSON channel catalog for Smart TV (LG webOS) and Fire TV Stick apps."""
    base = base_url.rstrip("/")
    items = []
    for idx, ch in enumerate(get_all_channels(), start=1):
        is_hls = ch["type"] == "hls"
        item = {
            "number": idx,
            "id": ch["id"],
            "name": ch["name"],
            "category": ch["category"],
            "description": ch["description"],
            "type": ch["type"],
            # Direct HLS saves VPS bandwidth; ytdlp channels go through VPS proxy
            "stream_url": ch["source"] if is_hls else f"{base}/api/tv/stream?id={ch['id']}",
            "proxy_url": f"{base}/api/tv/stream?id={ch['id']}",
            "logo_url": ch.get("poster_url") or f"{base}/assets/tv/{ch['id']}.jpg",
        }
        for meta_key in ("year", "genre", "imdb", "duration_min", "poster_url"):
            if meta_key in ch:
                item[meta_key] = ch[meta_key]
        items.append(item)
    return json.dumps({"channels": items}, ensure_ascii=False).encode("utf-8")


# ---- FILMES ON DEMAND (100% Gratuitos & Oficiais via Streaming Direto — 0 MB na VPS) ----
VOD_MOVIES = [
    {
        "id": "vod_nm_acorda_sem_vida",
        "name": "Além da Vida (NetMovies Oficial)",
        "category": "Filmes On Demand",
        "genre": "Suspense / Terror",
        "year": 2021,
        "imdb": "5.9",
        "duration_min": 92,
        "poster_url": "https://i.ytimg.com/vi/fuAcQG6S1x4/hqdefault.jpg",
        "source": "https://www.youtube.com/watch?v=fuAcQG6S1x4",
        "type": "ytdlp",
        "description": "[2021 • Suspense/Terror • 92m • IMDb 5.9] Um homem desperta preso entre a vida e a morte e precisa encarar segredos sombrios do passado. Filme completo dublado gratuito (NetMovies).",
    },
    {
        "id": "vod_nm_ritmo_amor",
        "name": "No Ritmo do Amor (NetMovies Oficial)",
        "category": "Filmes On Demand",
        "genre": "Romance / Drama",
        "year": 2020,
        "imdb": "6.1",
        "duration_min": 86,
        "poster_url": "https://i.ytimg.com/vi/-PBPbgpPcls/hqdefault.jpg",
        "source": "https://www.youtube.com/watch?v=-PBPbgpPcls",
        "type": "ytdlp",
        "description": "[2020 • Romance/Drama • 86m • IMDb 6.1] Entre passos de dança, paixão e segredos de família, dois jovens descobrem uma nova chance no amor. Filme completo dublado gratuito (NetMovies).",
    },
    {
        "id": "vod_nm_vida_multiplica",
        "name": "Vidas Multiplicadas (NetMovies Oficial)",
        "category": "Filmes On Demand",
        "genre": "Ficção Científica / Suspense",
        "year": 2019,
        "imdb": "6.3",
        "duration_min": 101,
        "poster_url": "https://i.ytimg.com/vi/F7Hy-4R6COc/hqdefault.jpg",
        "source": "https://www.youtube.com/watch?v=F7Hy-4R6COc",
        "type": "ytdlp",
        "description": "[2019 • Ficção/Suspense • 101m • IMDb 6.3] Ao se deparar com uma cópia idêntica de si mesmo, um homem vê sua realidade sair completamente do controle. Filme completo dublado gratuito (NetMovies).",
    },
    {
        "id": "vod_nm_morte_contato",
        "name": "Contato Mortal (NetMovies Oficial)",
        "category": "Filmes On Demand",
        "genre": "Terror / Mistério",
        "year": 2018,
        "imdb": "5.7",
        "duration_min": 82,
        "poster_url": "https://i.ytimg.com/vi/kUtsiJmcObo/hqdefault.jpg",
        "source": "https://www.youtube.com/watch?v=kUtsiJmcObo",
        "type": "ytdlp",
        "description": "[2018 • Terror/Mistério • 82m • IMDb 5.7] Segredos mortais vêm à tona quando um grupo tenta desvendar mensagens inexplicáveis ligadas a um crime antigo. Filme completo dublado gratuito (NetMovies).",
    },
    {
        "id": "vod_nm_maggie_la",
        "name": "Segredos em Los Angeles (NetMovies Oficial)",
        "category": "Filmes On Demand",
        "genre": "Ação / Drama",
        "year": 2019,
        "imdb": "6.0",
        "duration_min": 78,
        "poster_url": "https://i.ytimg.com/vi/pKs0BtPgDsU/hqdefault.jpg",
        "source": "https://www.youtube.com/watch?v=pKs0BtPgDsU",
        "type": "ytdlp",
        "description": "[2019 • Ação/Drama • 78m • IMDb 6.0] Fugindo do passado, Maggie chega a Los Angeles em busca de recomeço, mas acaba envolvida em uma trama perigosa. Filme completo dublado gratuito (NetMovies).",
    },
]

# ---- CANAIS INTERNACIONAIS & EXTRAS EM PORTUGUES (VERIFICADOS) ----
TV_CHANNELS.extend([
    {
        "id": "pt_babyfirst",
        "name": "BabyFirst",
        "category": "Infantil",
        "source": "https://cdn.fast.jwp.services/v1/channel/1_jB6940Ei_TvhvIHDL/manifest.m3u8",
        "type": "hls",
        "description": "Canal gratuito ao vivo em Português (Infantil).",
    },
    {
        "id": "pt_cindie_tv",
        "name": "CINDIE TV",
        "category": "Filmes Grátis",
        "source": "https://cc-hqw8u5r1nshjc.akamaized.net/scheduler/scheduleMaster/352.m3u8",
        "type": "hls",
        "description": "Canal gratuito ao vivo em Português (Filmes Grátis).",
    },
    {
        "id": "pt_cnn_portugal",
        "name": "CNN Portugal",
        "category": "Notícias",
        "source": "https://github.com/thomraider12/canaistvpt/raw/main/m3u8s/cnnpt.m3u8",
        "type": "hls",
        "description": "Canal gratuito ao vivo em Português (Notícias).",
    },
    {
        "id": "pt_disney_channel_latin_america",
        "name": "Disney Channel Latin America",
        "category": "Animes & Desenhos",
        "source": "http://38.250.174.39:8199/play/a03h/index.m3u8",
        "type": "hls",
        "description": "Canal gratuito ao vivo em Português (Animes & Desenhos).",
    },
    {
        "id": "pt_disney_channel_latin_america_mex",
        "name": "Disney Channel Latin America Mexico",
        "category": "Animes & Desenhos",
        "source": "http://45.166.93.156:9999/play/a0f3/index.m3u8",
        "type": "hls",
        "description": "Canal gratuito ao vivo em Português (Animes & Desenhos).",
    },
    {
        "id": "pt_eurochannel",
        "name": "Eurochannel",
        "category": "TV Aberta",
        "source": "http://45.130.161.15:8000/play/a019/index.m3u8",
        "type": "hls",
        "description": "Canal gratuito ao vivo em Português (TV Aberta).",
    },
    {
        "id": "pt_euronews_portuguese",
        "name": "Euronews Portuguese",
        "category": "Notícias",
        "source": "https://jmp2.uk/plu-619e6614c9d9650007a2b171.m3u8",
        "type": "hls",
        "description": "Canal gratuito ao vivo em Português (Notícias).",
    },
    {
        "id": "pt_kuriakos_cine",
        "name": "Kuriakos Cine",
        "category": "Filmes Grátis",
        "source": "https://w2.manasat.com/kcine/smil:kcine.smil/playlist.m3u8",
        "type": "hls",
        "description": "Canal gratuito ao vivo em Português (Filmes Grátis).",
    },
    {
        "id": "pt_kuriakos_music",
        "name": "Kuriakos Music",
        "category": "Música",
        "source": "http://195.23.211.179:1935/kmusic/smil:kmusic.smil/playlist.m3u8",
        "type": "hls",
        "description": "Canal gratuito ao vivo em Português (Música).",
    },
    {
        "id": "pt_mtv_are_you_the_one",
        "name": "MTV Are you the One?",
        "category": "Séries",
        "source": "https://jmp2.uk/plu-5f6108d8cc331900075e98e4.m3u8",
        "type": "hls",
        "description": "Canal gratuito ao vivo em Português (Séries).",
    },
    {
        "id": "pt_mtv_catfish_br",
        "name": "MTV Catfish BR",
        "category": "Entretenimento",
        "source": "https://jmp2.uk/plu-626c2a3502d84a0007cec817.m3u8",
        "type": "hls",
        "description": "Canal gratuito ao vivo em Português (Entretenimento).",
    },
    {
        "id": "pt_mtv_com_o_ex",
        "name": "MTV Com o Ex",
        "category": "Séries",
        "source": "https://jmp2.uk/plu-61a528267e1b8b0007357920.m3u8",
        "type": "hls",
        "description": "Canal gratuito ao vivo em Português (Séries).",
    },
    {
        "id": "pt_mtv_dating",
        "name": "MTV Dating",
        "category": "Séries",
        "source": "https://jmp2.uk/plu-6851bb3426beced4f2f67ee6.m3u8",
        "type": "hls",
        "description": "Canal gratuito ao vivo em Português (Séries).",
    },
    {
        "id": "pt_mtv_drag",
        "name": "MTV Drag",
        "category": "Entretenimento",
        "source": "https://jmp2.uk/plu-645111f1d8436e00081bb2bd.m3u8",
        "type": "hls",
        "description": "Canal gratuito ao vivo em Português (Entretenimento).",
    },
    {
        "id": "pt_mtv_jovens_e_maes",
        "name": "MTV Jovens e Maes",
        "category": "Entretenimento",
        "source": "https://jmp2.uk/plu-620fdc7d8a36fc000710e3ba.m3u8",
        "type": "hls",
        "description": "Canal gratuito ao vivo em Português (Entretenimento).",
    },
    {
        "id": "pt_mtv_pluto_tv_br",
        "name": "MTV Pluto TV BR",
        "category": "Entretenimento",
        "source": "https://jmp2.uk/plu-5f1212fb81e85c00077ae9ef.m3u8",
        "type": "hls",
        "description": "Canal gratuito ao vivo em Português (Entretenimento).",
    },
    {
        "id": "pt_mtv_reality",
        "name": "MTV Reality",
        "category": "Entretenimento",
        "source": "https://jmp2.uk/plu-6851bdfc9ac48fde5e07f5ae.m3u8",
        "type": "hls",
        "description": "Canal gratuito ao vivo em Português (Entretenimento).",
    },
    {
        "id": "pt_mtv_shore",
        "name": "MTV Shore",
        "category": "Entretenimento",
        "source": "https://jmp2.uk/plu-625463563b8ddc0007134aeb.m3u8",
        "type": "hls",
        "description": "Canal gratuito ao vivo em Português (Entretenimento).",
    },
    {
        "id": "pt_muzangala_tv",
        "name": "Muzangala TV",
        "category": "Música",
        "source": "https://5cf4a2c2512a2.streamlock.net/tvmuzangala/tvmuzangala/playlist.m3u8",
        "type": "hls",
        "description": "Canal gratuito ao vivo em Português (Música).",
    },
    {
        "id": "pt_nery_tv",
        "name": "NERY TV",
        "category": "TV Aberta",
        "source": "https://stmv8.samcast.com.br/neryfm/neryfm/playlist.m3u8",
        "type": "hls",
        "description": "Canal gratuito ao vivo em Português (TV Aberta).",
    },
    {
        "id": "pt_nick_jr_club_united_states_br",
        "name": "Nick Jr. Club (United States) BR",
        "category": "Infantil",
        "source": "https://jmp2.uk/plu-6824ce95f09106f4b18f4114.m3u8",
        "type": "hls",
        "description": "Canal gratuito ao vivo em Português (Infantil).",
    },
    {
        "id": "pt_on_fm",
        "name": "ON FM",
        "category": "Música",
        "source": "https://5ce9406b73c33.streamlock.net/ONFM/livestream/playlist.m3u8",
        "type": "hls",
        "description": "Canal gratuito ao vivo em Português (Música).",
    },
    {
        "id": "pt_porto_canal",
        "name": "Porto Canal",
        "category": "TV Aberta",
        "source": "https://pull-live-156-1.global.ssl.fastly.net/pc5865dc25400thmb-ea6bf03b14fa318f7133/smil:pc1-jhrgyuoqe5865db-68tkgb14fa318f7133f03.smil/playlist.m3u8",
        "type": "hls",
        "description": "Canal gratuito ao vivo em Português (TV Aberta).",
    },
    {
        "id": "pt_reino_infantil",
        "name": "Reino Infantil",
        "category": "Infantil",
        "source": "https://www.khuwemultimedia.com/hls/reinoinfantiltv/reinoinfantiltv.m3u8",
        "type": "hls",
        "description": "Canal gratuito ao vivo em Português (Infantil).",
    },
    {
        "id": "pt_rfptv",
        "name": "RFPtv",
        "category": "Música",
        "source": "https://video03.logicahost.com.br/rfptv/rfptv/playlist.m3u8",
        "type": "hls",
        "description": "Canal gratuito ao vivo em Português (Música).",
    },
    {
        "id": "pt_rtp_mundo",
        "name": "RTP Mundo",
        "category": "TV Aberta",
        "source": "https://n-5-2.eu.cdn-redge.media/livehls/oeu/mt/live/rtp_internacional/live.livx/playlist.m3u8",
        "type": "hls",
        "description": "Canal gratuito ao vivo em Português (TV Aberta).",
    },
    {
        "id": "pt_televisao_academica_576i",
        "name": "Televisao Academica (576i)",
        "category": "Educação",
        "source": "https://stream-hls.castr-cdn.com/696393a1681ed8469d37aba8/live_9fb9b070eeea11f088034b4b9dd1fd84/index.m3u8",
        "type": "hls",
        "description": "Canal gratuito ao vivo em Português (Educação).",
    },
    {
        "id": "pt_tooncast",
        "name": "Tooncast",
        "category": "Animes & Desenhos",
        "source": "http://45.184.109.10/live/69393EAE6ADBC65A68F942022362A202/69.m3u8",
        "type": "hls",
        "description": "Canal gratuito ao vivo em Português (Animes & Desenhos).",
    },
    {
        "id": "pt_trace_urban",
        "name": "Trace Urban",
        "category": "Música",
        "source": "https://lightning-traceurban-samsungau.amagi.tv/playlist.m3u8",
        "type": "hls",
        "description": "Canal gratuito ao vivo em Português (Música).",
    },
    {
        "id": "pt_tv_cidade",
        "name": "TV Cidade",
        "category": "Música",
        "source": "https://stmv1.srvif.com/tvcidade/tvcidade/playlist.m3u8",
        "type": "hls",
        "description": "Canal gratuito ao vivo em Português (Música).",
    },
    {
        "id": "pt_tv_show_fortaleza",
        "name": "TV Show Fortaleza",
        "category": "TV Aberta",
        "source": "https://stmv8.samcast.com.br/raimundoanselmolimamororo1908/raimundoanselmolimamororo1908/playlist.m3u8",
        "type": "hls",
        "description": "Canal gratuito ao vivo em Português (TV Aberta).",
    },
    {
        "id": "pt_tv_zimbo",
        "name": "TV Zimbo",
        "category": "TV Aberta",
        "source": "https://sgn-cdn-video.vods2africa.com/Tv-Zimbo/index.fmp4.m3u8",
        "type": "hls",
        "description": "Canal gratuito ao vivo em Português (TV Aberta).",
    },
    {
        "id": "pt_tvi",
        "name": "TVI",
        "category": "TV Aberta",
        "source": "https://raw.githubusercontent.com/thomraider12/canaistvpt/main/m3u8s/tvi.m3u8",
        "type": "hls",
        "description": "Canal gratuito ao vivo em Português (TV Aberta).",
    },
    {
        "id": "pt_tvi_ficcao",
        "name": "TVI Ficcao",
        "category": "Séries",
        "source": "https://raw.githubusercontent.com/thomraider12/canaistvpt/main/m3u8s/tvificcao.m3u8",
        "type": "hls",
        "description": "Canal gratuito ao vivo em Português (Séries).",
    },
    {
        "id": "pt_v_tvi",
        "name": "V+ TVI",
        "category": "TV Aberta",
        "source": "https://raw.githubusercontent.com/thomraider12/canaistvpt/main/m3u8s/vmaistvi.m3u8",
        "type": "hls",
        "description": "Canal gratuito ao vivo em Português (TV Aberta).",
    },
    {
        "id": "pt_wedotv_amor",
        "name": "wedotv Amor",
        "category": "TV Aberta",
        "source": "https://amg00735-videosolutions-amg00735c15-wedotv-eu-1915.playouts.now.amagi.tv/playlist/amg00735-videosolutionsagfast-wedoamor-wedotveu/playlist.m3u8",
        "type": "hls",
        "description": "Canal gratuito ao vivo em Português (TV Aberta).",
    },
])

TV_CHANNELS.extend(VOD_MOVIES)


def get_channel(channel_id: str) -> dict | None:
    cid = channel_id.strip().lower()
    for ch in get_all_channels():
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

