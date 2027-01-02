# Changelog — F3NIX Dashboard

All notable changes to this project will be documented in this file.

## [Unreleased]

### Added (Full Next-Gen UI/UX Redesign, F3NIX TV with Live 48 kHz Audio, Offline Achievements, BYOC Cloud & 100% Artwork Coverage)
- **Next-Gen UI/UX Redesign (`Redesign.md`, `src/theme_nextgen.h`, `src/font_renderer.*`, `src/ui_renderer.cpp`, `src/i18n.cpp`):**
  - Replaced legacy ASCII font with 3 real weights of **Inter** (`Regular 400`, `Medium 500`, `Bold 700` via `tools/generate_font_atlases.py`) featuring full **UTF-8 / Latin-1** PT-BR accent support (`á, é, í, ó, ú, â, ê, ô, ã, õ, ç, •, ·`) and pixel-accurate `MeasureTextWidth`.
  - Applied official F3NIX logo palette (`#080A0F` base, `rgba(15,20,30,0.78)` glass surfaces, `#FF6A1A` / `#FF5514 → #FF9436` Phoenix orange CTAs, `#4CC9F0` ice-cyan accents, `#F4F7FA` silver-white text).
  - Eliminated all text overflows using dynamic auto-width `DrawBadge` & `DrawActionPill`, added PS5-style `DrawFocusRing` + dual `DrawScrimOverlay`, and standardized a single graphical `DrawFooterBar` with controller button sprites across every screen.
  - **Home (PS5 Layout):** moved horizontal game carousel to the top (`88×88` idle / `112×112` focused), removed the `Mods` tab from Home (`Jogos | Emuladores` only; Mods live inside F3NIX Store), added discreet silver Gamerscore + user/clock header, and styled the primary `[A] Jogar` CTA in Phoenix Orange gradient.
  - **Emulators Tab:** added `[LT] / [RT]` platform pill bar, removed duplicate platform subtitle, added smart 2-line fallback cards for coverless ROMs, filtered duplicate multi-track `Game_Track1/Track2` `.bin` and `SCPH1001.BIN` BIOS files (`src/emulator_hub.cpp`), and added **AdvanXe360** support.
  - **F3NIX Store (Netflix Layout):** compact left icon sidebar (`64px`), full-bleed Hero Banner, horizontal `16:9` shelves (`4` cards visible per row) with dynamic category/size badges, dedicated **Mods para Seus Jogos** shelf, and `100%` (13/13) verified open-source catalog coverage with studio art (`assets/store/`).
  - **F3NIX Cloud & Settings:** fixed all button/badge/footer overflows, added connection status pill + cyan-framed QR card on Cloud, added monochrome sidebar icons to Settings, and restored full PT-BR accents across all UI strings.
- **F3NIX TV — 43 Free Legal PT-BR Channels + Native Video & Live 48 kHz Stereo Audio Player (`tools/f3nix_tv.py`, `src/tv_audio.*`, `src/cloud_client.*`, `src/main.cpp`, `assets/tv/`):**
  - Curated **43 free 100% legal PT-BR channels** (Pluto TV Brasil 24/7 Movies, Animes, Series, Kids, News, Music, Documentaries + CazéTV, GE TV, TNT Sports Brasil, Desimpedidos, CNN Brasil, NASA Live) with 24/7 Pluto TV channels prioritized first.
  - Built a zero-disk **in-memory `HTTP/1.0` MJPEG video engine** (`/api/tv/mjpeg`, default `360p` `512×288` at 18 FPS for smooth PowerPC decode) streaming directly into RAM + `D3DXCreateTextureFromFileInMemoryEx` (`D3DFMT_R5G6B5`).
  - Built a **native Xbox 360 hardware audio player** (`src/tv_audio.cpp`) streaming live 48 kHz stereo `s16be` PCM from `/api/tv/audio` directly to `xboxkrnl.exe` (`XAudioRegisterRenderDriverClient` `0x1F3` / `XAudioSubmitRenderDriverFrame` `0x1F5`) with strict 4-byte stereo ring-buffer alignment (zero static noise) and sample clamping.
  - Generated **43 custom studio broadcast logos** (`assets/tv/<id>.jpg`) rendered in both the channel guide and the translucent player OSD.
- **Offline Achievements & Classic Xbox 360 Unlock Popup (`src/achievements.*`, `tools/build_xex.ps1`):**
  - Reads offline profile Gamerscore and per-game achievements via `<xonline.h>`/`xonline.lib`, triggers the authentic native Xbox 360 *bloop* sound via `xam.xex` ordinal `656` (`XNotifyQueueUI`), and displays a **Conquistas (Gamerscore)** modal inside `[X]` Game Options.
- **Original Xbox (`.xbe`) Support (`src/scanner.*`, `src/launcher.cpp`):**
  - Added `default.xbe` detection, `XBEH` TitleID parsing, and NT device path launching via `XLaunchNewImage`.
- **BYOC Personal Cloud (Google Drive OAuth2 + Archive Extraction) & PT-BR Translation Pipeline (`tools/f3nix_byoc.py`, `tools/f3nix_translator.py`, `plugins/f3nix_vfs/`):**
  - Implemented per-user device pairing (`FNX-XXXX`) for Google Drive and on-demand server-side `.zip`/`.7z`/`.rar` extraction via `p7zip-full`.
  - Built a reusable Gemini 3.5 Flash (`MEDIUM` thinking) PT-BR translation pipeline with placeholder preservation and universal VFS overlay (`Hdd1:\F3NIX\Translations\<TitleID>\`).
- **Texture RAM Stability, 100% Game/ROM Artwork & Remote Screenshot Automation (`src/asset_loader.cpp`, `src/web_api.cpp`, `tools/fetch_emulator_covers.py`, `tools/fix_all_game_art.py`, `tools/capture_all_screens.py`):**
  - Fixed Xbox 360 texture OOM by capping LRU cache at `42` textures, loading `.jpg` covers/backdrops as `D3DFMT_R5G6B5` (half RAM), and adding automatic evict-and-retry before blacklisting.
  - Normalized 15 progressive/grayscale covers and 1 CMYK backdrop to Xbox-safe baseline RGB JPEGs and fetched official Steam/Libretro covers & wallpapers for 100% of installed Xbox 360 GOD/XBLA games (`75/75`), folder games, and PS1/SNES ROMs.
  - Added `SO_INSECURE (0x5801)` + `GET /api/nav/<screen>` to `src/web_api.cpp` and `tools/capture_all_screens.py` for automated 720p hardware screenshot capture across all 7 dashboard screens.

### Added (Modern Xbox 360 Redesign, Personal Cloud QR Onboarding & Global HD Artwork Pipeline)
- **Modern Xbox 360 Visual Identity & Shared Design Tokens (`src/theme_nextgen.h`, `src/ui_renderer.cpp`, `web/styles.css`):**
  - Unified native console and web design tokens (`#0A0C10` obsidian base, `#12161F` matte surfaces, `#FF6B2B` brand orange primary action, `#38BDF8` sky blue focus/navigation, `#22C55E` healthy state, `#EF4444` delete/risk only) with smooth 10-frame screen fade transitions.
  - Redesigned **Home** with a 3-stop lateral dark scrim over dynamic HD wallpapers, expressive `1.26×` lifted focus tile, compact press-only `[A] Jogar` / `[X] Opções` prompts, conditional **Continuar Jogando** badge (only for played titles), and dynamic **Apps e serviços** pills with crisp 1:1 vector icons (`assets/icons/app_*.png`).
  - Redesigned **File Manager** into a 3-column TV interface: friendly drives (`HD Interno`, `USB 0`, `Compatibilidade`) with live free-space meter (`LB/RB` to switch), color-coded type badges + file sizes, contextual right-hand inspector, and safe 2-step `BACK` delete confirmation.
  - Reorganized **Settings** into 5 focused categories (**Geral**, **Saúde do Console**, **Biblioteca**, **Rede e Cloud**, **Segurança e Sobre**) with **Normal Mode vs. Advanced Mode** (`advanced_mode` in `fenix.ini`) and async background service progress modals (zero UI freeze when updating covers, rescanning library, or backing up cloud saves).
- **F3NIX Cloud Welcome + QR Code Pairing & Keyboard Freeze Fix (`src/main.cpp`, `src/ui_renderer.cpp`, `assets/icons/cloud_qr.png`):**
  - Replaced default cloud listing with a clean first-time **Welcome + Scannable QR Code** onboarding screen (`cloud_paired=0` default) allowing any user to pair their own PC, NAS, or VPS via phone or manual controller setup.
  - Fixed `XShowKeyboardUI` console freeze by pumping `renderer.RenderFrame(state)` inside the overlapped wait loop.
- **Global Vibrant HD Artwork & Emulator Art (`tools/f3nix_cloud_bridge.py`, `src/ui_renderer.cpp`, `src/scanner.cpp`, `assets/emulators/`):**
  - Generated studio-grade HD covers (`640×360`) and `1280×720` wallpapers for all **11 Emulators + Orbita** (`assets/emulators/emu_*.jpg` & `bg_*.jpg`).
  - Added aspect-ratio-preserving `object-fit: cover` (`GetLevelDesc`) for all game covers and wallpapers, accurate DVD-wrap front-art cropping (`>= 500px`), and exact MediaID distinction for **GTA IV: Episodes from Liberty City (`06759F9C`)** vs **GTA IV (`545407F2`)**, **Red Dead Redemption (`5454082B`)**, and **Max Payne 3 (`5454086B`)**.
  - Upgraded `f3nix_cloud_bridge.py` globally: banned washed-out `page_bg_generated_v6b.jpg`, added Steam 1080p screenshot + **Wallhaven 16:9 HD** wallpaper fallback, Wikipedia `pilicense=any` cover fallback, and abbreviated Xbox 360 title expansion.

- **Netflix-Style F3NIX Store & Live Install Flow (`src/ui_renderer.cpp`, `src/main.cpp`, `src/store.cpp`, `tools/f3nix_cloud_bridge.py`, `assets/store/`):**
  - Redesigned **F3NIX Store** into vertical scrollable Netflix-style shelves (**Jogos Homebrew Gratuitos**, **Traduções PT-BR para Seus Jogos** filtered strictly by owned `TitleID`, **Utilitários do Console**, and a discreet **Apps Instalados & Atualizações** shelf for pre-installed Orbita & Emulators) with full-bleed Hero showcase and dedicated 16:9 artwork for every single item.
  - Added live background download/install progress modal (`StoreInstallThreadProc`) that automatically rescans the library, moves installed packages into **Apps Instalados**, and switches their primary CTA to **`[A] Jogar`**.
- **Emulator ROMs in Cinematic Home View (`src/scanner.h`, `src/scanner.cpp`, `src/ui_renderer.cpp`):**
  - Added automatic ROM scanning across installed emulators (`ScanEmulatorRoms`), grouping ROMs by emulator with a clear platform subtitle (e.g., `Super Nintendo - SNES360 Enhanced`) and automatic per-ROM HD cover & wallpaper lookup (falling back to studio emulator artwork).
- **PC Screenshot Tools & Live Documentation (`tools/snap_orbita.py`, `tools/f3nix_screenshot_listener.py`, `README.md`, `web/`):**
  - Added `LB + RB` (1.2s) console screenshot shortcut with on-TV `"Screenshot salvo"` confirmation and `tools/snap_orbita.py` for 1-key XBDM captures inside Orbita or any Xbox 360 game.
  - Updated `README.md` and live `https://f3nix.cloud/` with real 1280×720 Xbox 360 hardware captures.

### Added (PS5-UX Visual Engine, AI Artwork Curator & Complete USB Release)
- **PS5-UX Liquid Glass D3D9 Engine (`src/ui_renderer.cpp`, `src/font_renderer.cpp`, `src/asset_loader.cpp`):**
  - Added HLSL `ps_2_0` SDF rounded-corner shaders (`ps_rounded_color`, `ps_rounded_tex`, `ps_rounded_ring`) for anti-aliased rounded game tiles (`132×132` focused / `96×96` idle), pill buttons, and focus rings.
  - Added proportional anti-aliased `Ubuntu Regular` PNG font atlas (`assets/font_atlas.png`) with UTF-8 sanitizer (removes `™`/`®` and normalizes Latin accents) and studio-grade 4× supersampled 3D glossy Xbox 360 jewel button PNGs (`assets/icons/btn_*.png`).
  - Replaced Quick Access strip with 6 full-bleed 4× supersampled Liquid Glass cards (`assets/cards/card_*.jpg`) featuring 1-click **F3NIX Store**, **Emulators**, **Orbita**, **F3NIX Cloud**, **File Manager**, and **Settings**.
  - Added `MipLevels = 1` fast texture decoding, 1 texture/frame USB load budget, 320 ms backdrop debounce, infinite wrap-around carousel scrolling, and Left Analog Stick + hold-to-repeat navigation.
- **Game Options Modal (`[X]`) & Async Uninstall (`src/main.cpp`, `src/ui_renderer.cpp`, `src/ui_renderer.h`):**
  - Added `[X]` Game Options modal with **Edit Game Name** (native `XShowKeyboardUI`), **Refresh Cover & Wallpaper**, **Hide Game** (`game:\hidden.txt`), **System Settings**, and **Uninstall Game**.
  - Upgraded game uninstall to an async background worker with live progress bar and success/error confirmation popup.
- **Xbox 360 Drive Mounting, Networking & Clean Scanner (`src/main.cpp`, `src/scanner.cpp`, `src/cloud_client.cpp`, `src/updater.cpp`):**
  - Mounted `Hdd1:`, `HddX:`, `Usb0:`, `Usb1:`, `Usb2:`, `Flash:` at boot via `ObCreateSymbolicLink`.
  - Added `SO_MARKINSECURE` (`0x5801`) on outbound TCP/UDP sockets and direct UDP DNS fallback (`1.1.1.1` / `8.8.8.8`) for reliable `api.f3nix.cloud` connectivity even with `liveblock = true`.
  - Added XEX2 TitleID header parsing, system/cache package filtering (`FFFE07D1`/`FFFE07D2`/`Progress Cache`), and title cleanup (`Super_Bomba_Patch_8` → `Super Bomba Patch 8`, `FortniteS1` → `Fortnite`).
- **VPS AI Artwork Curator & Complete USB Release CI (`tools/f3nix_ai_curator.py`, `tools/f3nix_cloud_bridge.py`, `.github/workflows/build-xex.yml`):**
  - Added strict sequel-aware HD backdrop/cover matching on `f3nix_cloud_bridge.py` and automated **Gemini Vision + Gemini Flash Image** curation (`tools/f3nix_ai_curator.py`) scheduled on VPS.
  - Upgraded GitHub Actions workflow to auto-publish OTA updates on `main` and package a clean public **`F3NIX-Complete-USB.zip`** release bundle (pre-installing **Orbita** & **SNES360 Enhanced** with zero personal credentials).

### Added (Automated Windows XEDK CI & First `F3NIX.xex` Binary)
- **Native Windows Build Script (`tools/build_xex.ps1`):**
  - Compiles all 29 C++ sources (`src/*.cpp`) with XEDK 21256.3 PowerPC `cl.exe`, links `build/F3NIX.exe` via `link.exe`, and packages `build/F3NIX.xex` via `imagexex.exe` with SHA256 output.
  - Resolves the Wine `LNK1101` (`MSPDBXX.DLL` / `mspdbsrvx.exe` RPC) blocker by running natively on Windows.
- **GitHub Actions CI/CD Workflow (`.github/workflows/build-xex.yml`):**
  - Runs on `windows-latest`, fetches the private minimal XEDK toolchain over HTTPS with Bearer token authentication (`F3NIX_VPS_TOKEN`), builds `build/F3NIX.xex`, and uploads it as the `F3NIX-xex` workflow artifact.
  - Includes optional `workflow_dispatch` OTA publishing (`publish_ota`) directly to `https://api.f3nix.cloud/api/upload` with automatic IEEE 802.3 CRC32 generation for `update.txt`.
- **First Verified `F3NIX.xex` Build:**
  - Successfully compiled, linked, and packaged all 29 C++ modules into `build/F3NIX.xex` (`3,186,688` bytes, CRC32 `09C84D75`, SHA256 `CFC9E89B866C6C2217C5B5DEE4CBAD11B759D2E8EA12EF9280C0032EE2A80CC5`) and published to `f3nix.cloud` OTA (`0.2.0-alpha`).

## [0.2.0-alpha] - 2026-12-28

### Added (Official Website — `https://f3nix.cloud/`)
- **Flagship Homepage (`web/index.html`, `web/styles.css`, `web/app.js`, `web/assets/`):**
  - Created and published the official `https://f3nix.cloud/` homepage inspired by **PlayStation.com** and **Xbox.com**, keeping F3NIX's Liquid Glass 3D palette (`#060911`, `#FF6B2B`, `#38BDF8`).
  - Full-bleed cinematic Hero with lightweight looping background video (`web/assets/hero_bg.mp4`, 655 KB, H.264 `yuv420p` + `faststart`, `prefers-reduced-motion` support) and interactive 5-card thumbnail rail (*Next-Gen*, *Modern Menu*, *GeForce & Steam*, *Cloud Games*, *1-Click Store*).
  - Asymmetric visual mosaic showcasing **Epic Games / Game Pass / Orbita (xCloud)**, **NVIDIA GeForce NOW**, **Steam**, **F3NIX Cloud & Saves**, and **1-Click Emulator Store** using real platform visuals.
  - Accessible, gamer-friendly copy in **PT-BR** and **EN** (live language switcher), 3-step onboarding with expandable advanced install commands, and FAQ accordion.
  - Deployed static assets over HTTPS/HTTP2 via Caddy on `f3nix.cloud` with zero credentials or sensitive files exposed.

### Added (Cloud Ecosystem, Store Mods/Translations & Performance)
- **Public Cloud Endpoint Default (`src/config.h`):** F3NIX now defaults to `api.f3nix.cloud:80` for unauthenticated read-only public services (OTA updates, Store catalog, XboxUnity covers, and game metadata) with zero embedded credentials; private routes (Cloud Saves & personal libraries) remain protected by per-user Bearer token in local `fenix.ini`.
- **Dynamic F3NIX Store + Mods & Translations (`src/store.*`, `src/ui_renderer.*`, `src/main.cpp`, `tools/f3nix_cloud_bridge.py`):**
  - Dynamic catalog served via `GET /api/store/catalog` with automatic offline fallback.
  - Category tabs navigable with **`LB` / `RB`**: `All | Emulators | Utilities | Mods | Translations`.
  - **1-Click Mod & Translation Auto-Installer:** resolves the installed game folder on HDD/USB automatically by `TitleID`, supports both single-file and multi-file packs (`GET /api/store/files`), and preserves original game files once as `<file>.f3nix.bak` before overwriting.
- **Automatic XboxUnity Cover & Metadata Cache (`tools/f3nix_cloud_bridge.py`, `src/cover_scraper.cpp`, `src/scanner.h`, `src/library_cache.cpp`):**
  - On-demand cover fetching & caching (`/Covers/<TitleID>.jpg`) and game metadata/synopsis endpoint (`GET /api/metadata?titleid=<TitleID>`).
  - Backward-compatible `library_cache` extension storing `synopsis`.
- **Cloud Saves Auto-Sync & Versioning (`src/cloud_saves.*`, `src/main.cpp`, `tools/f3nix_cloud_bridge.py`):**
  - Automatic title save backup (`BackupTitleSaves`) before launching games when Cloud is enabled, plus recursive restore (`RestoreCloudSaves`).
  - Atomic save uploads on the bridge keeping up to 5 rolling snapshots in `/Saves/.history/`.
- **OTA Updater Hardening (`src/updater.*`, `src/cloud_client.cpp`, `tools/f3nix_cloud_bridge.py`):**
  - Added IEEE 802.3 **CRC32** verification in `/api/update/check` and before swapping `F3NIX.xex`.
  - Added Xbox 360 **DNS hostname resolution** (`XNetDnsLookup`) alongside direct IPv4 in both Updater and Cloud Client.
- **Background Download Queue & LRU Texture Cache (`src/download_queue.*`, `src/asset_loader.*`, `F3NIX.vcxproj`):**
  - Thread-safe async download worker (`FenixDownloadQueue`) for non-blocking Store/Mod/Translation downloads.
  - Upgraded `TextureCache` from full-clear at 48 textures to true **LRU eviction** (64 textures) plus negative path caching.
- **Cloud Bridge Security & Admin Tool (`tools/f3nix_cloud_bridge.py`, `tools/f3nix_admin.py`):**
  - Added `--public-readonly` mode separating public read-only routes from token-protected private routes, constant-time Bearer token comparison (`hmac.compare_digest`), per-IP sliding-window rate limiting (`HTTP 429`), brute-force lockout, and cover cache disk cap.
  - Added lightweight stdlib-only `tools/f3nix_admin.py` web panel (intended for localhost/SSH-tunnel use) with OTA publishing and server-side Zip-Slip-safe `.zip` extraction for Mod/Translation packs.

## [0.1.0-alpha] - 2026-12-26

### Current Build Status & Next Steps (Where We Stopped)
- **Completed:**
  - All **21 C++ source files** (`src/*.cpp`) compile cleanly with **zero errors** using the official Xbox 360 SDK **PowerPC compiler (`cl.exe` from XEDK 21256.3)** under Wine on Linux Mint (`build/obj/*.obj` generated).
  - `imagexex.exe` verified working under Wine.
  - Full visual branding completed: transparent `assets/f3nix_logo.png` & `assets/f3nix_wordmark.png`, real platform assets in `assets/stream/`, and 4 English 720p previews in `README.md`.
  - Security review items addressed: verified `launch.ini` detection (`LoadAuto()`), configurable `web_api_enabled`, atomic `library.db` cache, and explicit Xbox Live disclaimer.
- **Pending (Final Link Step — Windows / VM):**
  - All 21 `.obj` files (including the new interactive screens and 5×7 GPU font renderer) compile cleanly with 0 errors under XEDK 21256.3 PowerPC `cl.exe` on Linux/Wine.
  - `link.exe` under Wine hits `LNK1101` due to a Wine RPC limitation with XEDK's `MSPDBXX.DLL` / `mspdbsrvx.exe` handshake.
  - **To generate `build/F3NIX.xex`:** open `F3NIX.sln` in Visual Studio 2010 with XEDK 21256.3 on Windows (or a Windows VM) and build **`Release | Xbox 360`**.
  - **Post-build hardware tasks:** test `F3NIX.xex` on Xbox 360 (`Hdd1:\F3NIX\F3NIX.xex`).

### Fixed (Tools & PowerPC Build)
- **USB Installer FAT32/FUSE Compatibility (`tools/f3nix_installer.py`):** switched `shutil.copytree` to `copy_function=shutil.copy` so asset copying succeeds reliably on FAT32 USB drives and FUSE mounts.
- **Orbita Launch Call (`src/main.cpp`):** wired Quick Access Orbita card directly to `FenixOrbita::Launch()`, passing full PowerPC `cl.exe` compilation across all 21 `.cpp` files.
- **End-to-End Service Validation:** verified `tools/f3nix_cloud_bridge.py` (Bearer Auth, `/api/health`, `/api/list`, `/api/download`, `/api/upload`, path-traversal protection) and `tools/f3nix_stream_host.py` (20-byte `F3IN` UDP XInput relay).

### Added (v0.1.0-alpha Polish — All 6 Enhancements)
- **Virtual Xbox 360 Gamepad Injection (`tools/f3nix_stream_host.py`):** added cross-platform `VirtualGamepad` backend (`vgamepad` / ViGEmBus on Windows, `evdev` / `uinput` on Linux) with automatic monitor-mode fallback and `--no-gamepad` flag for Steam Big Picture & NVIDIA GeForce NOW.
- **Interactive Settings & Dashlaunch (`launch.ini`) Screen (`src/ui_renderer.h`, `src/ui_renderer.cpp`, `src/main.cpp`):** toggle language (`EN`/`PT-BR`/`ES`/`FR`), SMC fan speed, FTP server, Web Control API, `liveblock`, and `noupdater` directly from the controller.
- **Interactive Emulator Hub Screen (`src/ui_renderer.h`, `src/ui_renderer.cpp`, `src/main.cpp`):** lists all 11 supported emulators with installation status, ROM counts, rescan (`Y`), and 1-click launch (`A`).
- **Async Cloud Downloads + Progress Bar (`src/main.cpp`, `src/ui_renderer.cpp`):** background `CreateThread` download in F3NIX Cloud Browser with live Liquid Glass progress bar and percentage readout.
- **Native Xbox 360 Virtual Keyboard (`XShowKeyboardUI` in `src/main.cpp`):** press `X` in Stream Play to edit and save the PC Host IP directly from the controller.
- **Optional PNG Font Atlas Support (`src/font_renderer.h`, `src/font_renderer.cpp`):** loads `Hdd1:\F3NIX\Assets\font_atlas.png` when present, with automatic fallback to the zero-dependency 5×7 GPU bitmap font.
- **Dev-Only Network Screen Capture (`src/dev_capture.h`, `src/dev_capture.cpp`, `src/ui_renderer.cpp`, `src/web_api.cpp`):** opt-in compile-time `#ifdef F3NIX_DEV_CAPTURE` MJPEG live stream (`GET /dev/stream`, ~15 FPS) and JPEG snapshot (`GET /dev/frame.jpg`) on port `9999` for recording/demos — disabled by default for end users and trivially removable.
- **Automatic OTA Update System (`src/updater.h`, `src/updater.cpp`, `tools/f3nix_cloud_bridge.py`, `src/main.cpp`, `src/ui_renderer.cpp`):**
  - Silent background update check on boot via HTTP (`GET /api/update/check`) backed by **GitHub Releases** (`joaosdm/F3NIX`) or local `.f3nix_update/`.
  - Liquid Glass confirmation modal (`[A] Update Now` | `[B] Later`) with live download progress bar.
  - Atomic install: downloads to `F3NIX.xex.new`, validates `XEX2` magic header & exact byte size, backs up `F3NIX.xex` -> `F3NIX.xex.bak`, swaps atomically, and relaunches F3NIX automatically.
- **5 Next-Gen Ecosystem Modules (`src/playtime.*`, `src/cloud_saves.*`, `src/cover_scraper.*`, `src/store.*`, `src/system_link.*`):**
  - **Playtime Tracker:** records launches & play hours in `Hdd1:\F3NIX\Cache\playtime.db` and displays PS5-style playtime under the Hero title.
  - **Cloud Saves Sync:** backs up `Hdd1:\Content\<Profile>\` saves to `/Saves/` via F3NIX Cloud Bridge (`Settings` -> Backup Profile Saves).
  - **Cover Art Scraper:** downloads missing boxart for games by `TitleID` into `Hdd1:\F3NIX\Assets\Covers\` (`Settings` -> Fetch Missing Covers).
  - **F3NIX Homebrew Store:** interactive 1-click installer screen (`Screen::Store`) for 10 popular Xbox 360 emulators & utilities via Cloud Bridge `/Store/`.
  - **System Link / XLink Kai:** detects LAN IP & Dashlaunch `pingpatch`, with 1-click `pingpatch=true` toggle in `Settings` for free online System Link multiplayer.

### Added (Native Font Renderer & Interactive Sub-Screens)
- **Zero-Dependency Native 5x7 GPU Font Renderer (`src/font_renderer.cpp`):**
  - Implemented embedded ASCII (`0x20`–`0x7E`) bitmap font rendering batched via `D3DPT_TRIANGLELIST` on the active Xbox 360 Xenos 2D HLSL shader — no external `.xpr` or `AtgFramework` sample library required.
  - Added centered button letters (`A`, `B`, `X`, `Y`, `>`) inside `DrawXboxButtonGlyph`.
- **Interactive UI Screens (`src/ui_renderer.h`, `src/ui_renderer.cpp`, `src/main.cpp`, `src/i18n.h`, `src/i18n.cpp`):**
  - Added Quick Access strip navigation (`DPAD_DOWN`/`UP`/`LEFT`/`RIGHT` + `A`) on the Home screen to launch **File Manager**, **F3NIX Cloud Browser**, **F3NIX Stream Play**, and **Orbita**.
  - **File Manager UI:** browse drives (`Hdd1`, `Usb0`, `HddX`) and directories, launch `.xex` files (`A`), copy (`X`), paste (`Y`), delete (`RB`), and go back (`B`) with scrolling list & status bar.
  - **F3NIX Cloud Browser UI:** connect to Cloud Bridge, browse remote folders, stream-download files to `Hdd1:\F3NIX\Downloads\` (`A`), refresh (`Y`), and navigate back (`B`).
  - **F3NIX Stream Play UI:** select presets (GeForce NOW, Steam Big Picture, Epic/Game Pass, Next-Gen Emulators), toggle UDP XInput relay (`A`), and stream live controller state every frame while connected.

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
