#include "app_manager.h"
#include "config.h"
#include "f3nix_compat.h"
#include "ftp_server.h"
#include "i18n.h"
#include "launch_ini.h"
#include "launcher.h"
#include "library_cache.h"
#include "scanner.h"
#include "smc.h"
#include "theme_nextgen.h"
#include "ui_renderer.h"
#include "user_profile.h"
#include "web_api.h"

#ifdef _XBOX
#include <winsockx.h>
#endif

static void InitNetworkStack() {
#ifdef _XBOX
    // XEDK requirement: XNET_STARTUP_BYPASS_SECURITY enables standard LAN TCP/UDP sockets
    // (FTP, local Web API, Cloud Bridge, Stream Play) without Xbox Live IPSec tunneling.
    XNetStartupParams xnsp;
    ZeroMemory(&xnsp, sizeof(xnsp));
    xnsp.cfgSizeOfStruct = sizeof(XNetStartupParams);
    xnsp.cfgFlags = XNET_STARTUP_BYPASS_SECURITY;
    XNetStartup(&xnsp);

    WSADATA wsa;
    WSAStartup(MAKEWORD(2, 2), &wsa);
#endif
}

static void ShutdownNetworkStack() {
#ifdef _XBOX
    WSACleanup();
    XNetCleanup();
#endif
}

static void RefreshFiltered(FenixUI::AppState& state) {
    state.filteredIndices = FenixScanner::FilterByCategory(state.games, state.activeCategory);
    if (state.selectedIndex >= static_cast<int>(state.filteredIndices.size())) {
        state.selectedIndex = 0;
    }
}

static int NextFanPreset(int current) {
    if (current <= 0) return 60;
    if (current < 70) return 70;
    if (current < 80) return 80;
    return 0;
}

int main() {
    InitNetworkStack();

    FenixUI::Renderer renderer;
    if (!renderer.Init()) {
        ShutdownNetworkStack();
        return -1;
    }

    FenixUI::AppState state;
    state.settings = FenixConfig::Load();
    FenixI18n::SetLanguageByCode(state.settings.language);
    if (state.settings.fanSpeedPercent > 0) {
        FenixSMC::SetFanSpeed(state.settings.fanSpeedPercent);
    }

    FenixFTP::Server ftpServer;
    if (state.settings.ftpEnabled) {
        FenixFTP::ServerConfig ftpCfg;
        ftpCfg.port = state.settings.ftpPort;
        ftpCfg.username = state.settings.ftpUser;
        ftpCfg.password = state.settings.ftpPassword;
        ftpServer.Start(ftpCfg);
    }

    FenixWebAPI::Server webApi;
    if (state.settings.webApiEnabled) {
        webApi.Start(state.settings.webApiPort);
    }

    FenixDashlaunch::LaunchConfig launchCfg = FenixDashlaunch::LoadAuto();
    state.launchIniFound = launchCfg.fileFound;
    state.liveblockActive = launchCfg.fileFound && launchCfg.liveblock;

    state.activeCategory = static_cast<FenixScanner::Category::Value>(
        state.settings.lastCategory % static_cast<int>(FenixScanner::Category::Count)
    );

    state.games = FenixCache::LoadLibrary();
    if (state.games.empty()) {
        state.games = FenixScanner::ScanAllDefaultPaths();
        FenixCache::SaveLibrary(state.games);
    }
    RefreshFiltered(state);
    state.temps = FenixSMC::ReadTemperatures();
    state.activeUser = FenixProfile::ReadActiveUser();

    unsigned int frameCount = 0;
    bool running = true;

    while (running) {
        if (state.splashActive && frameCount >= 54) {
            state.splashActive = false;
        }
        if (frameCount % 60 == 0) {
            state.temps = FenixSMC::ReadTemperatures();
        }

#ifdef _XBOX
        XINPUT_STATE pad;
        if (XInputGetState(0, &pad) == ERROR_SUCCESS) {
            static WORD prevButtons = 0;
            WORD pressed = pad.Gamepad.wButtons & ~prevButtons;
            prevButtons = pad.Gamepad.wButtons;

            if (state.deleteConfirmOpen) {
                if (pressed & XINPUT_GAMEPAD_B) {
                    state.deleteConfirmOpen = false;
                } else if (pressed & XINPUT_GAMEPAD_A) {
                    if (!state.filteredIndices.empty()) {
                        int idx = state.filteredIndices[state.selectedIndex];
                        if (FenixAppManager::DeleteGame(state.games[idx])) {
                            state.games = FenixScanner::ScanAllDefaultPaths();
                            FenixCache::SaveLibrary(state.games);
                            RefreshFiltered(state);
                        }
                    }
                    state.deleteConfirmOpen = false;
                }
            } else if (state.quickMenuOpen) {
                if (pressed & (XINPUT_GAMEPAD_B | XINPUT_GAMEPAD_START)) {
                    state.quickMenuOpen = false;
                } else if (pressed & XINPUT_GAMEPAD_DPAD_DOWN) {
                    state.quickMenuCursor = (state.quickMenuCursor + 1) % 3;
                } else if (pressed & XINPUT_GAMEPAD_DPAD_UP) {
                    state.quickMenuCursor = (state.quickMenuCursor + 2) % 3;
                } else if (pressed & XINPUT_GAMEPAD_A) {
                    if (state.quickMenuCursor == 0) {
                        state.settings.fanSpeedPercent = NextFanPreset(state.settings.fanSpeedPercent);
                        FenixSMC::SetFanSpeed(state.settings.fanSpeedPercent);
                        FenixConfig::Save(state.settings);
                    } else if (state.quickMenuCursor == 1) {
                        state.games = FenixScanner::ScanAllDefaultPaths();
                        FenixCache::SaveLibrary(state.games);
                        RefreshFiltered(state);
                        state.quickMenuOpen = false;
                    } else if (state.quickMenuCursor == 2) {
                        FenixLauncher::ReturnToNXE();
                        running = false;
                    }
                }
            } else {
                if ((pressed & XINPUT_GAMEPAD_DPAD_RIGHT) &&
                    state.selectedIndex + 1 < static_cast<int>(state.filteredIndices.size())) {
                    state.selectedIndex++;
                }
                if ((pressed & XINPUT_GAMEPAD_DPAD_LEFT) && state.selectedIndex > 0) {
                    state.selectedIndex--;
                }
                if (pressed & XINPUT_GAMEPAD_RIGHT_SHOULDER) {
                    int next = (static_cast<int>(state.activeCategory) + 1) %
                               static_cast<int>(FenixScanner::Category::Count);
                    state.activeCategory = static_cast<FenixScanner::Category::Value>(next);
                    state.settings.lastCategory = next;
                    FenixConfig::Save(state.settings);
                    RefreshFiltered(state);
                }
                if (pressed & XINPUT_GAMEPAD_LEFT_SHOULDER) {
                    int count = static_cast<int>(FenixScanner::Category::Count);
                    int prev = (static_cast<int>(state.activeCategory) + count - 1) % count;
                    state.activeCategory = static_cast<FenixScanner::Category::Value>(prev);
                    state.settings.lastCategory = prev;
                    FenixConfig::Save(state.settings);
                    RefreshFiltered(state);
                }
                if (pressed & XINPUT_GAMEPAD_X) {
                    if (!state.filteredIndices.empty()) {
                        state.deleteConfirmOpen = true;
                    }
                }
                if (pressed & XINPUT_GAMEPAD_START) {
                    state.quickMenuOpen = true;
                    state.quickMenuCursor = 0;
                }
                if (pressed & XINPUT_GAMEPAD_A) {
                    if (!state.filteredIndices.empty()) {
                        int idx = state.filteredIndices[state.selectedIndex];
                        FenixLauncher::LaunchXex(state.games[idx].execPath);
                    }
                }
                if (pressed & XINPUT_GAMEPAD_BACK) {
                    FenixLauncher::ReturnToNXE();
                    running = false;
                }
            }
        }
#else
        running = false;
#endif

        float targetScroll = state.selectedIndex * (FenixTheme::TILE_IDLE_SIZE + FenixTheme::TILE_GAP);
        if (targetScroll < 0.0f) targetScroll = 0.0f;
        state.scrollOffset += (targetScroll - state.scrollOffset) * 0.18f;

        renderer.RenderFrame(state);
        frameCount++;
    }

    webApi.Stop();
    ftpServer.Stop();
    renderer.Shutdown();
    ShutdownNetworkStack();
    return 0;
}
