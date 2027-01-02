<p align="center">
  <img src="assets/f3nix_logo.png" alt="F3NIX Dashboard Logo" width="520" />
</p>

# F3NIX — Complete Xbox 360 Homebrew Suite & Dashboard

**F3NIX** is an open-source, next-generation **unlock ecosystem & dashboard (`.xex`)** for Xbox 360 — inspired by Aurora, rebuilt from the ground up to be more modern, easier to set up, and packed with system-level tools to get the absolute most out of your Xbox 360 (compatible with **ABadAvatar + XeUnshackle**, RGH, and JTAG).

![F3NIX Layout Preview](preview_fenix_layout.png)

---

## Key Features

- **Next-Gen Console UI/UX (PS5 Home · Netflix Store · Smart TV):**
  - Official F3NIX logo palette (`#080A0F` obsidian base, `#FF6A1A` / `#FF5514 → #FF9436` Phoenix orange CTAs, `#4CC9F0` ice-cyan accents, `#F4F7FA` silver-white text) with 3-weight **Inter** (`Regular`, `Medium`, `Bold`) UTF-8/Latin-1 typography (full PT-BR accents).
  - **PS5-Style Home:** Top horizontal game carousel (`88×88` idle / `112×112` focused with luminous Focus Ring), open edge-to-edge 1280×720 HD wallpapers with dual contrast scrims, dynamic auto-width buttons/badges (zero text overflow), and unified graphical `FooterBar` controller prompts.
  - **Dedicated Emulators Tab:** `[LT] / [RT]` platform pill bar, official Libretro boxart & snaps for PS1/SNES/retro ROMs, smart 2-line fallback cards for coverless ROMs, and support for 12 emulators (including `PCSXR-360`, `SNES360`, `AdvanXe360`, `RetroArch 360`).
- **F3NIX TV (43 Free Legal PT-BR Channels + Native Video & Live 48 kHz Stereo Audio Player):**
  - Built-in Smart TV guide with **43 free legal PT-BR channels** (Pluto TV Brasil 24/7 Movies, Animes, Series, Kids, News, Music, Documentaries + CazéTV, GE TV, TNT Sports Brasil, CNN Brasil, NASA Live) and custom studio broadcast logos (`assets/tv/`).
  - Native fullscreen player streaming zero-disk in-memory MJPEG video (`/api/tv/mjpeg`) + live 48 kHz stereo PCM audio (`/api/tv/audio`) directly through the Xbox 360 kernel audio render driver (`src/tv_audio.cpp`), with auto-hiding Smart TV OSD.
- **Offline Achievements & Classic Xbox 360 Popup:**
  - Displays offline Gamerscore in the top bar, lists unlocked/locked per-game achievements inside `[X]` Game Options, and plays the authentic native Xbox 360 *bloop* chime (`xam.xex` ordinal `656`).
- **Native Game, Original Xbox (`.xbe`), Emulator & ROM Discovery:**
  - Automatically scans **GOD** and **XBLA** packages (Big-Endian STFS headers), extracted **XEX** titles, **Original Xbox `.xbe`** games (`XBEH` TitleID + NT device launch), **Emulators**, and **ROMs**.
  - RAM-safe texture cache (`42`-texture LRU, `D3DFMT_R5G6B5` for JPEGs, evict-and-retry) ensuring covers and HD wallpapers never disappear while scrolling large libraries.
- **Direct App Deletion:**
  - Uninstall games or emulators directly inside F3NIX (`X` → `A` Confirm / `B` Cancel) without leaving to the stock NXE Storage menu, including `.data` cleanup for GOD/XBLA and safety guards against deleting system folders.
- **3-Column TV File Manager:**
  - Friendly drive navigation (`Internal HDD`, `USB 0`, `Compatibility` via `LB / RB`) with live free-space meter, color-coded type badges, contextual selected-item inspector, and safe 2-step `BACK` delete confirmation.

![F3NIX File Manager — Real Xbox 360 Capture](preview_f3nix_file_manager.png)

- **F3NIX Cloud (Personal Cloud + QR Code Onboarding):**
  - Clean Welcome + scannable QR Code onboarding to pair your own PC, NAS, or VPS (`tools/f3nix_cloud_bridge.py`) without exposing any pre-configured server.
  - Native lightweight C++ HTTP client (`src/cloud_client.cpp`) to browse folders, stream-download files in 64 KB chunks, and sync cloud saves — secured with Bearer token authentication.

![F3NIX Cloud Preview](preview_f3nix_cloud.png)

- **Built-in Secure FTP Server:**
  - Mandatory `USER`/`PASS` authentication (configurable in `Hdd1:\Fenix\fenix.ini`, default `fenix` / `fenix`), path-traversal protection (`..`), and full support for `PASV`, `LIST`, `RETR`, `STOR`, `MKD`, `DELE`, and `RMD`.
- **F3NIX Stream Play (NVIDIA GeForce NOW & PC Gaming Relay):**
  - Ultra-low-latency UDP XInput relay (`src/stream_play.cpp`, port `47990`) paired with a cross-platform Windows/Linux host (`tools/f3nix_stream_host.py`) to stream **NVIDIA GeForce NOW**, **Steam**, **Epic Games**, and PC emulators to your Xbox 360 at 720p 60 FPS.

![F3NIX Stream Play Preview](preview_f3nix_stream_play.png)

- **Netflix-Style F3NIX Store & Automatic OTA Updates:**
  - Vertical scrollable shelves (**Free Homebrew Games**, **PT-BR Translations for Owned Games**, **Console Utilities**, and **Installed Apps & Updates** for pre-installed Orbita & Emulators) with full-bleed Hero showcase, live download progress modal, automatic library refresh, and instant **`[A] Play`** transition after install.
  - Silent background OTA update checks (`src/updater.cpp`) with IEEE 802.3 CRC32 + `XEX2` validation, automatic `.bak` backup, and self-relaunch.

![F3NIX Homebrew Store Preview](preview_f3nix_store.png)

- **System Settings, Dashlaunch, System Link (XLink Kai), Cloud Saves & Cover Scraper:**
  - Built-in **Dashlaunch (`launch.ini`)** editor (`liveblock`, `noupdater`, `pingpatch`), **System Link / XLink Kai** readiness indicator, **Cloud Saves** backup to Google Drive, **Automatic Cover Art Scraper**, **PS5-style Playtime Tracker**, and **SMC Thermal Telemetry & Fan Control**.

![F3NIX Settings & Ecosystem Preview](preview_f3nix_settings.png)

- **Multi-Language Support (i18n):**
  - Built-in localization (`src/i18n.cpp`) supporting **English (`en`)**, **Portuguese (`pt-BR`)**, **Spanish (`es`)**, and **French (`fr`)**, saved persistently in `Hdd1:\F3NIX\fenix.ini`.

---

## Project Structure

```text
F3NIX/
├── README.md                 # Project overview
├── CHANGELOG.md              # Version history
├── .gitignore                # Excludes local configs and build artifacts
├── preview_fenix_layout.png  # 720p visual layout preview
├── assets/
│   ├── f3nix_logo.png        # Official F3NIX branding banner
│   ├── font_regular/medium/bold.png # 3-weight Inter UTF-8/Latin-1 font atlases
│   ├── tv/                   # 43 F3NIX TV broadcast channel logos
│   ├── store/                # 16:9 studio covers for all F3NIX Store packages
│   └── emulators/            # Studio HD covers & 720p wallpapers for emulators
├── src/
│   ├── main.cpp              # 60 FPS main loop (Direct3D 9 + XInput)
│   ├── theme_nextgen.h       # Official F3NIX palette & 720p layout tokens
│   ├── ui_renderer.h / .cpp  # Direct3D 9 UI renderer (PS5 Home, Netflix Store, Smart TV)
│   ├── asset_loader.h / .cpp # D3D9 R5G6B5/PNG LRU texture cache (42-slot RAM-safe)
│   ├── font_renderer.h / .cpp# 3-weight Inter Latin-1 renderer + graphical button sprites
│   ├── tv_audio.h / .cpp     # Native Xbox 360 48 kHz stereo kernel XAudio PCM player
│   ├── achievements.h / .cpp # Offline Gamerscore & authentic Xbox 360 unlock popup
│   ├── stfs_reader.h / .cpp  # Big-Endian STFS/GOD/XBLA header parser
│   ├── scanner.h / .cpp      # Game (.xex/.xbe/GOD/XBLA) & ROM scanner
│   ├── web_api.h / .cpp      # LAN Web Control API + /api/nav remote automation
│   ├── app_manager.h / .cpp  # Safe direct app/game deletion
│   ├── launcher.h / .cpp     # Title launching via XLaunchNewImage
│   ├── smc.h / .cpp          # SMC temperature sensors & fan control
│   ├── ftp_server.h / .cpp   # Authenticated FTP server
│   └── config.h / .cpp       # Persistent fenix.ini loader/saver
└── tools/
    ├── f3nix_cloud_bridge.py # Cross-platform cloud bridge (Store, OTA, Covers, TV, BYOC)
    ├── f3nix_tv.py           # 43 free legal PT-BR channels + in-memory MJPEG & PCM engine
    ├── f3nix_byoc.py         # Per-user Google Drive OAuth2 pairing & .zip/.7z/.rar extract
    ├── f3nix_translator.py   # Automated Gemini 3.5 Flash PT-BR game subtitle pipeline
    ├── generate_font_atlases.py # Generates 3-weight Inter Latin-1 PNG atlases & metrics
    ├── generate_tv_and_store_art.py # Generates 43 TV logos & missing Store 16:9 covers
    ├── fetch_emulator_covers.py # Official Libretro PS1/SNES boxart & snap fetcher
    ├── fix_all_game_art.py   # Missing Steam/XboxUnity art fetcher & baseline JPEG normalizer
    ├── capture_all_screens.py# Automated 720p hardware screenshot capture across all 7 screens
    ├── f3nix_stream_host.py  # Cross-platform PC relay host (GeForce NOW / Steam)
    ├── f3nix_installer.py    # Cross-platform (Windows & Linux) USB Plug & Play installer
    └── deploy_ftp.py         # Environment-driven 1-click FTP deployer
```

---

## Building & Deploying

1. **Build `F3NIX.xex`:** open `F3NIX.sln` in Visual Studio 2010 with **Xbox 360 SDK (XEDK 21256.3)** installed, select **`Release | Xbox 360`**, and build to generate `build/F3NIX.xex`.
2. **Deploy to Xbox 360 over FTP:**
   ```bash
   FENIX_XBOX_IP=192.168.1.100 FENIX_FTP_USER=fenix FENIX_FTP_PASS=your_password python3 tools/deploy_ftp.py
   ```
3. **Set as default dashboard (optional):** point `Default = Hdd:\Fenix\Fenix.xex` in your `launch.ini`.

---

## Third-Party Integrations

### Orbita (Xbox Cloud Gaming / xCloud)
F3NIX includes native detection and 1-click launching (`src/orbita_integration.cpp`) for **[Orbita](https://x360.pistatrack.com)** when installed at `Hdd1:\Apps\orbita\default.xex` (or `Usb0:\Apps\orbita\default.xex`), letting you stream modern next-gen titles (Forza Horizon, Call of Duty: Black Ops 6, EA FC, Assassin's Creed, Fortnite) at 60 FPS on your Xbox 360.

![F3NIX Orbita Integration Preview](preview_f3nix_orbita.png)

You can also install your own downloaded Orbita package via the F3NIX installer:
```bash
python3 tools/f3nix_installer.py --target /path/to/usb --orbita-zip /path/to/orbita-XEX.zip
```
> **Disclaimer:** Orbita is independent **third-party software** not developed or distributed by F3NIX. We support the project and provide seamless integration, but F3NIX is not affiliated with Orbita and assumes no responsibility for any failures, outages, or changes to its service. No third-party binaries are included in this repository.

---

## Implementation Status (`v0.2.0-alpha`)

| Component | Status | Notes |
| :--- | :--- | :--- |
| Native Xbox 360 Build (`F3NIX.xex` via XEDK 21256.3 CI) | Live on hardware | Automated `windows-latest` GitHub Actions build + OTA publish + `F3NIX-Complete-USB.zip` |
| Modern Xbox 360 UI, 3-Col File Manager, 5-Cat Settings, Netflix Store, Cloud QR | Live on hardware | Verified on retail 2015 Xbox 360 (`ABadAvatar` + `XeUnshackle`) |
| Game Scanner (GOD/XBLA STFS, XEX), Async Services, Direct App Deletion | Live on hardware | Includes live progress modals and safe 2-step delete confirmation |
| FTP Server, Web Control API, Cloud Bridge, Steam + Wallhaven HD Art Pipeline | Live on hardware | Public HD artwork cache on `api.f3nix.cloud` |
| PC Tools (`f3nix_installer.py`, `f3nix_cloud_bridge.py`, `snap_orbita.py`, `f3nix_screenshot_listener.py`) | Ready & tested | Zero-dependency Python 3 (Windows & Linux) |

---

## Security, Privacy & Xbox Live Disclaimer

- **No Ban Immunity Guarantee:** Using any modified console or homebrew software on Xbox Live violates the Microsoft Services Agreement and may result in console/account bans. **F3NIX cannot guarantee protection against Microsoft enforcement.** Always prefer **offline / local LAN** usage and local offline profiles.
- **`launch.ini` / `liveblock`:** `liveblock` and `noupdater` in Dashlaunch help block Xbox Live DNS/updates while the exploit is active in memory, but they are risk-reduction measures — not absolute guarantees. F3NIX verifies whether `Usb0:\launch.ini` or `Hdd1:\launch.ini` was actually read and warns if missing.
- **No Hardcoded Credentials:** No personal credentials or private IP addresses are stored in this repository. Change the default FTP password (`fenix` / `fenix`) in `Hdd1:\F3NIX\fenix.ini` after initial setup; FTP, Web API, and Cloud can each be toggled independently in `fenix.ini`.
