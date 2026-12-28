<p align="center">
  <img src="assets/f3nix_logo.png" alt="F3NIX Dashboard Logo" width="520" />
</p>

# F3NIX — Complete Xbox 360 Homebrew Suite & Dashboard

**F3NIX** is an open-source, next-generation **unlock ecosystem & dashboard (`.xex`)** for Xbox 360 — inspired by Aurora, rebuilt from the ground up to be more modern, easier to set up, and packed with system-level tools to get the absolute most out of your Xbox 360 (compatible with **ABadAvatar + XeUnshackle**, RGH, and JTAG).

![F3NIX Layout Preview](preview_fenix_layout.png)

---

## Key Features

- **Modern UI (PS5 Home UI × Liquid Glass):**
  - Open edge-to-edge canvas for full-screen game key art, free of technical clutter (no Title IDs or raw file paths exposed to the player).
  - Top row of 1:1 rounded tiles with a clean focus ring (4px gap), soft drop shadows, and authentic color-coded Xbox 360 button glyphs (`A`, `B`, `X`, `Y`).
  - Bottom 16:9 quick-access strip for emulators and system tools.
- **Native Game & Emulator Discovery:**
  - Automatically scans **GOD** and **XBLA** packages (parsing Big-Endian STFS headers for UTF-16BE titles and embedded PNG icons), extracted **XEX** titles, and **Emulators**.
- **Direct App Deletion:**
  - Uninstall games or emulators directly inside F3NIX (`X` → `A` Confirm / `B` Cancel) without leaving to the stock NXE Storage menu, including `.data` cleanup for GOD/XBLA and safety guards against deleting system folders.
- **F3NIX Cloud (Google Drive / `rclone` / `gclone` Bridge):**
  - Native lightweight C++ HTTP client (`src/cloud_client.cpp`) paired with a zero-dependency cross-platform bridge (`tools/f3nix_cloud_bridge.py`) to browse cloud folders, stream-download games/ROMs/covers directly to `Hdd1:\` in 64 KB chunks, and upload save backups — secured with Bearer token authentication.

![F3NIX Cloud Preview](preview_f3nix_cloud.png)

- **Built-in Secure FTP Server:**
  - Mandatory `USER`/`PASS` authentication (configurable in `Hdd1:\Fenix\fenix.ini`, default `fenix` / `fenix`), path-traversal protection (`..`), and full support for `PASV`, `LIST`, `RETR`, `STOR`, `MKD`, `DELE`, and `RMD`.
- **F3NIX Stream Play (NVIDIA GeForce NOW & PC Gaming Relay):**
  - Ultra-low-latency UDP XInput relay (`src/stream_play.cpp`, port `47990`) paired with a cross-platform Windows/Linux host (`tools/f3nix_stream_host.py`) to stream **NVIDIA GeForce NOW**, **Steam**, **Epic Games**, and PC emulators to your Xbox 360 at 720p 60 FPS.

![F3NIX Stream Play Preview](preview_f3nix_stream_play.png)

- **F3NIX Homebrew Store & Automatic OTA Updates:**
  - 1-click install catalog (`src/store.cpp`) for 10 popular Xbox 360 emulators and utilities (PCSXR-360, SNES360, RetroArch, FBA Next, Mupen64-360, XeXMenu, Dashlaunch) directly from the console.
  - Silent background OTA update checks (`src/updater.cpp`) backed by **GitHub Releases** with atomic `XEX2` validation, automatic `.bak` backup, and self-relaunch.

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
│   └── f3nix_logo.png        # Official F3NIX branding banner
├── src/
│   ├── main.cpp              # 60 FPS main loop (Direct3D 9 + XInput)
│   ├── theme_nextgen.h       # Liquid Glass palette & 720p layout metrics
│   ├── ui_renderer.h / .cpp  # Direct3D 9 UI renderer
│   ├── asset_loader.h / .cpp # D3D9 PNG/DDS texture cache (RAM-capped)
│   ├── font_renderer.h / .cpp# Font wrapper & color-coded Xbox 360 button glyphs
│   ├── stfs_reader.h / .cpp  # Big-Endian STFS/GOD/XBLA header parser
│   ├── scanner.h / .cpp      # Game scanner & category filters
│   ├── app_manager.h / .cpp  # Safe direct app/game deletion
│   ├── launcher.h / .cpp     # Title launching via XLaunchNewImage
│   ├── smc.h / .cpp          # SMC temperature sensors & fan control
│   ├── ftp_server.h / .cpp   # Authenticated FTP server
│   └── config.h / .cpp       # Persistent Hdd1:\Fenix\fenix.ini loader/saver
└── tools/
    ├── f3nix_cloud_bridge.py # Cross-platform cloud bridge (rclone/gclone/Google Drive)
    ├── f3nix_stream_host.py  # Cross-platform PC relay host (GeForce NOW / Steam)
    ├── f3nix_installer.py    # Cross-platform (Windows & Linux) USB Plug & Play installer
    ├── preview_layout.py     # PC 720p UI preview generator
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

## Implementation Status (`v0.1.0-alpha`)

| Component | Status | Notes |
| :--- | :--- | :--- |
| Core C++ modules (`src/*.cpp`, XEDK `.vcxproj`/`.sln`) | Ready for XEDK build | Syntax-validated with `g++ -Wall -Wextra`; awaiting first Xbox 360 SDK (XEDK) hardware compile |
| Game Scanner (GOD/XBLA STFS, XEX), Atomic Cache (`library.db`), Direct App Deletion | Implemented in C++ | Uses `Hdd1:\F3NIX\` consistently |
| FTP Server, Web Control API (`:9999`), Cloud Client, Stream Play UDP Relay | Implemented in C++ | Shared network lifecycle initialized in `main.cpp` |
| PC Tools (`f3nix_installer.py`, `f3nix_cloud_bridge.py`, `f3nix_stream_host.py`, `deploy_ftp.py`) | Ready & tested | Zero-dependency Python 3 (Windows & Linux) |
| XEDK Font Rendering (`Atg::Font`) & Full Interactive Sub-Screens | In progress | `font_renderer.cpp` stubbed for XEDK `Atg::Font` hookup during hardware compile |

---

## Security, Privacy & Xbox Live Disclaimer

- **No Ban Immunity Guarantee:** Using any modified console or homebrew software on Xbox Live violates the Microsoft Services Agreement and may result in console/account bans. **F3NIX cannot guarantee protection against Microsoft enforcement.** Always prefer **offline / local LAN** usage and local offline profiles.
- **`launch.ini` / `liveblock`:** `liveblock` and `noupdater` in Dashlaunch help block Xbox Live DNS/updates while the exploit is active in memory, but they are risk-reduction measures — not absolute guarantees. F3NIX verifies whether `Usb0:\launch.ini` or `Hdd1:\launch.ini` was actually read and warns if missing.
- **No Hardcoded Credentials:** No personal credentials or private IP addresses are stored in this repository. Change the default FTP password (`fenix` / `fenix`) in `Hdd1:\F3NIX\fenix.ini` after initial setup; FTP, Web API, and Cloud can each be toggled independently in `fenix.ini`.
