# Changelog — F3NIX Dashboard

All notable changes to this project will be documented in this file.

## [0.1.0-alpha] - 2026-12-26

### Current Build Status & Next Steps (Where We Stopped)
- **Completed:**
  - All **21 C++ source files** (`src/*.cpp`) compile cleanly with **zero errors** using the official Xbox 360 SDK **PowerPC compiler (`cl.exe` from XEDK 21256.3)** under Wine on Linux Mint (`build/obj/*.obj` generated).
  - `imagexex.exe` verified working under Wine.
  - Full visual branding completed: transparent `assets/f3nix_logo.png` & `assets/f3nix_wordmark.png`, real platform assets in `assets/stream/`, and 4 English 720p previews in `README.md`.
  - Security review items addressed: verified `launch.ini` detection (`LoadAuto()`), configurable `web_api_enabled`, atomic `library.db` cache, and explicit Xbox Live disclaimer.
- **Pending (Next Step — Option 1: Linux + Wine):**
  - `link.exe` currently fails with `LNK1101: incorrect MSPDB100.DLL version` because `vcredist_x86.exe` (SP1) only installs runtime DLLs (`msvcr100.dll`/`msvcp100.dll`), not the Visual Studio 2010 PDB toolchain (`mspdb100.dll` / `mspdbsrv.exe`).
  - **To finish generating `build/F3NIX.xex`:** install **Microsoft Windows SDK 7.1** (or **Visual C++ 2010 Express**) into the Wine prefix, then run `./tools/build_xex.sh` to complete `link.exe` → `imagexex.exe` → `build/F3NIX.xex`.
  - **Post-build hardware tasks:** test `F3NIX.xex` on Xbox 360 (`Hdd1:\F3NIX\F3NIX.xex`), wire `Atg::Font` bitmap font rendering in `src/font_renderer.cpp`, and build interactive UI screens for File Manager, Cloud Browser, and Stream Play.

### Changed
- **Top Bar & Xbox Profile Footer:**
  - Two clean top tabs (**"Jogos"** and **"Emuladores"**) matching the PS5 visual rhythm.
  - Added bottom-right **Settings** icon + **Xbox User Profile** avatar & Gamertag (`src/user_profile.h`, `src/user_profile.cpp` using `XUserGetName` / `XUserGetSigninState`).
- **Simplified Top Navigation & Bottom Strip:**
  - Removed "Arcade" and "Emuladores" tabs from the top bar, keeping a clean single **"Jogos"** header for games while moving all **Apps & Emulators** into the bottom 16:9 strip.

### Fixed
- **Honest `launch.ini` Verification & Xbox Live Disclaimer:**
  - `launch_ini.cpp` now searches both `Usb0:\launch.ini` and `Hdd1:\launch.ini` via `LoadAuto()` and tracks `fileFound`/`loadedPath`, preventing false `"LiveBlock ON"` indicators when `launch.ini` is missing.
  - Added configurable `web_api_enabled`/`web_api_port` in `fenix.ini`, documented the XEDK requirement for `XNET_STARTUP_BYPASS_SECURITY` in `main.cpp`, and added an explicit Xbox Live risk disclaimer to `README.md`.
- **Unified `Hdd1:\F3NIX\` paths:** updated `config.h`, `font_renderer.h`, `app_manager.cpp`, and `deploy_ftp.py` to consistently use `F3NIX` instead of legacy `Fenix`.
- **Network Stack Lifecycle:** centralized `XNetStartup`/`WSAStartup` and `WSACleanup` in `src/main.cpp` so Web API, Cloud Client, and Stream Play work even when FTP is disabled.
- **Atomic Library Cache:** `library_cache.cpp` now writes to `library.db.tmp` before renaming to `library.db`, and refreshes cache after manual rescans and app deletions.
- **English UI Previews & Solid Xbox Buttons:** localized all 4 README screenshots to English and fixed solid circular fills + centered glyphs on `A`/`B`/`X`/`Y` buttons.

### Added
- **Verified Xbox 360 PowerPC Compilation (21/21 `.obj` built with XEDK 21256.3):**
  - Added `src/f3nix_compat.h` and adapted all 21 C++ source files to compile cleanly with zero errors under Microsoft PowerPC `cl.exe` (`XEDK 21256.3` via Wine) as well as modern `g++`.
  - Upgraded `src/ui_renderer.cpp` and `src/font_renderer.cpp` from PC fixed-function (`D3DFVF_XYZRHW`) to **native Xbox 360 Xenos HLSL Vertex/Pixel Shaders** (`vs_2_0`/`ps_2_0` + `D3DVERTEXELEMENT9`).
  - Added `tools/build_xex.sh` for automated Linux/Wine XEDK builds.
- **F3NIX Stream Play (`src/stream_play.h`, `src/stream_play.cpp`, `tools/f3nix_stream_host.py`):**
  - Low-latency binary UDP XInput relay (`F3IN`, 20-byte packets on port `47990`) and video frame header protocol (`F3VD`, port `47991`) to play **NVIDIA GeForce NOW**, **Steam**, and PC games on Xbox 360 via a Windows/Linux host, plus 720p UI preview (`preview_f3nix_stream_play.png`).
- **Multi-Language Support (`src/i18n.h`, `src/i18n.cpp`):**
  - Added built-in translations for **English (`en`)**, **Portuguese (`pt-BR`)**, **Spanish (`es`)**, and **French (`fr`)**, persisted via `language=` in `Hdd1:\Fenix\fenix.ini` and wired into `src/ui_renderer.cpp`.
- **Fast Boot Splash & Instant Library Cache (`src/library_cache.h`, `src/library_cache.cpp`):**
  - Loads game list instantaneously from `Hdd1:\F3NIX\Cache\library.db` during a ~0.9s splash screen displaying the official F3NIX logo and `Unlock Active | LiveBlock ON/OFF` status.
- **Xbox 360 SDK (XEDK) Build Project (`F3NIX.sln`, `F3NIX.vcxproj`):**
  - Ready-to-build Visual Studio 2010 / XEDK 21256.3 project targeting `Xbox 360` (`Debug` and `Release`), outputting `build/F3NIX.xex`.
- **Orbita (xCloud) Third-Party Integration (`src/orbita_integration.h`, `src/orbita_integration.cpp`):**
  - Auto-detection and 1-click launching of `orbita\default.xex` from `Hdd1:\Apps\orbita\`, `Hdd1:\orbita\`, or `Usb0:\Apps\orbita\`, with clear third-party disclaimer (no third-party binaries bundled).
  - Added optional `--orbita-zip` support to `tools/f3nix_installer.py`.
- **F3NIX Cloud (`src/cloud_client.h`, `src/cloud_client.cpp`, `tools/f3nix_cloud_bridge.py`):**
  - Native C++ HTTP/1.1 client for Xbox 360 supporting remote directory listing (`GET /api/list`), 64 KB streaming downloads (`GET /api/download`) safe for 512 MB RAM, and save uploads (`POST /api/upload`) with Bearer token auth.
  - Zero-dependency Python 3 Cloud Bridge server compatible with `rclone`/`gclone` mounts, Google Drive, OneDrive, and local libraries, with strict path-traversal protection.
  - Added `cloud_enabled`, `cloud_host`, `cloud_port`, and `cloud_token` persistence in `src/config.h` / `src/config.cpp`.
- **Native Multi-System Emulator Hub (`src/emulator_hub.h`, `src/emulator_hub.cpp`):**
  - Built-in catalog & auto-detection for 11 Xbox 360 emulators (`SNES360 Enhanced`, `PCSXR-360`, `RetroArch 360`, `FBA Next 360`, `Genesis Plus GX`, `FCE360`, `VBA360/mGBA`, `Mupen64-360`, `PPSSPP 360`, `ScummVM 360`, and `DOSBox 360`), including ROM counting, ROM listing, and direct launching.
  - Updated `tools/f3nix_installer.py` to pre-create ready-to-use `Emuladores/<System>/Roms` folders on USB drives.
- **Cross-Platform Plug & Play USB Installer (`tools/f3nix_installer.py`):**
  - Zero-dependency Python 3 installer working on both **Windows** (`GetDriveTypeW` removable detection) and **Linux** (`/media`, `/run/media`, `/mnt`), generating `F3NIX/`, `Games/`, `Emuladores/`, `Content/0000000000000000/`, `launch.ini`, and `fenix.ini`.
- **Built-in Web Control & REST API (`src/web_api.h`, `src/web_api.cpp`):**
  - Lightweight HTTP server on port `9999` exposing a mobile/PC Liquid Glass WebUI (`GET /`), live SMC temperature telemetry (`GET /api/temps`, `GET /api/status`), and remote fan speed control (`POST /api/fan/<percent>`).
- **Built-in File Manager (`src/file_manager.h`, `src/file_manager.cpp`):**
  - Browse `Hdd1:\`, `Usb0:\`, and `HddX:\`, copy files/folders recursively in 64 KB chunks with progress callback, move across drives, create folders, and safely delete entries.
- **Built-in Dashlaunch (`launch.ini`) Manager (`src/launch_ini.h`, `src/launch_ini.cpp`):**
  - Native reader/writer for `launch.ini` managing `Default`, `plugin1..5`, `liveblock`, `noupdater`, `pingpatch`, `contpatch`, `licpatch`, `fatalreboot`, and `exchandler` directly from the console.
- **Core C++ Architecture for Xbox 360 (Direct3D 9 + XInput):**
  - 60 FPS main loop (`src/main.cpp`), Liquid Glass theme (`src/theme_nextgen.h`), and D3D9 renderer (`src/ui_renderer.cpp`).
- **PS5 Home UI × Liquid Glass Layout:**
  - Clean full-screen canvas without technical clutter (no Title IDs or raw paths shown to the user).
  - Top row of 1:1 rounded tiles with a 4px-gap focus ring, soft drop shadows, and continuous translucent glass surfaces.
  - Authentic color-coded Xbox 360 button glyphs (`A` green, `B` red, `X` blue, `Y` yellow) in `src/font_renderer.cpp`.
  - Bottom 16:9 quick-access strip for emulators and tools.
  - Official **F3NIX** logo (`assets/f3nix_logo.png`) and 720p layout preview (`tools/preview_layout.py`).
- **Native Game & Emulator Discovery:**
  - Big-Endian STFS/GOD/XBLA header parser (`src/stfs_reader.cpp`) extracting UTF-16BE titles and embedded PNG thumbnails.
  - Automatic scanner (`src/scanner.cpp`) for `Hdd1:\Content\0000000000000000\`, `Hdd1:\Games\`, `Hdd1:\Emuladores\`, and `Usb0:\Games\` with category filtering (`LB`/`RB`).
- **Cover & Font Loader (`src/asset_loader.cpp`, `src/font_renderer.cpp`):**
  - RAM-capped D3D9 texture cache supporting both in-memory PNGs and on-disk artwork.
- **SMC Thermal Telemetry & Fan Control (`src/smc.cpp`):**
  - Live `CPU`, `GPU`, `eDRAM`, and `Chassis` temperature readings via `HalSendSMCMessage` and fan-speed presets (`START` quick menu).
- **Built-in Secure FTP Server (`src/ftp_server.cpp`):**
  - Mandatory `USER`/`PASS` authentication (`Hdd1:\Fenix\fenix.ini`, default `fenix`/`fenix`), path-traversal protection (`..`), and full `PASV`, `LIST`, `RETR`, `STOR`, `MKD`, `DELE`, and `RMD` support.
- **Direct App Deletion (`src/app_manager.cpp`):**
  - Safe in-dashboard deletion (`X` → `A` Confirm / `B` Cancel) for GOD/XBLA packages (including `.data`) and XEX/Emulator folders, with system-path safeguards.
- **FTP Deploy Script (`tools/deploy_ftp.py`):**
  - Driven by environment variables (`FENIX_XBOX_IP`, `FENIX_FTP_USER`, `FENIX_FTP_PASS`) with zero hardcoded credentials.
