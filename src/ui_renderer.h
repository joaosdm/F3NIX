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
    FenixScanner::Category::Value activeCategory;
    int selectedIndex;
    float scrollOffset;
    FenixSMC::Temperatures temps;
    FenixProfile::UserInfo activeUser;
    FenixConfig::Settings settings;
    bool quickMenuOpen;
    int quickMenuCursor;
    bool deleteConfirmOpen;
    bool splashActive;
    bool launchIniFound;
    bool liveblockActive;

    AppState()
        : activeCategory(FenixScanner::Category::Games), selectedIndex(0), scrollOffset(0.0f),
          quickMenuOpen(false), quickMenuCursor(0), deleteConfirmOpen(false),
          splashActive(true), launchIniFound(false), liveblockActive(false) {
        temps.cpu = 0.0f; temps.gpu = 0.0f; temps.edram = 0.0f; temps.chassis = 0.0f;
    }
};

class Renderer {
public:
    bool Init();
    void Shutdown();
    void RenderFrame(const AppState& state);
};

} // namespace FenixUI
