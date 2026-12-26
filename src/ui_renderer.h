#pragma once

#include "config.h"
#include "scanner.h"
#include "smc.h"
#include "user_profile.h"
#include <vector>

namespace FenixUI {

struct AppState {
    std::vector<FenixScanner::GameEntry> games;
    std::vector<int> filteredIndices;
    FenixScanner::Category activeCategory = FenixScanner::Category::Games;
    int selectedIndex = 0;
    float scrollOffset = 0.0f;
    FenixSMC::Temperatures temps = { 0, 0, 0, 0 };
    FenixProfile::UserInfo activeUser;
    FenixConfig::Settings settings;
    bool quickMenuOpen = false;
    int quickMenuCursor = 0;
    bool deleteConfirmOpen = false;
    bool splashActive = true;       // Splash rápida (~0.9s) na abertura
    bool launchIniFound = false;    // true somente se launch.ini foi lido do disco
    bool liveblockActive = false;   // Valor efetivamente lido de launch.ini
};

class Renderer {
public:
    bool Init();
    void Shutdown();
    void RenderFrame(const AppState& state);
};

} // namespace FenixUI
