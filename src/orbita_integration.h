#pragma once

#include "scanner.h"

#include <string>
#include <vector>

namespace FenixOrbita {

struct OrbitaStatus {
    bool installed;
    std::string xexPath;
    std::string baseDir;

    OrbitaStatus() : installed(false) {}
};

OrbitaStatus Detect();
bool Launch();
bool LaunchGame(const std::string& storeId);
int LoadSyncedGames(std::vector<FenixScanner::GameEntry>& outGames);
const char* GetThirdPartyDisclaimer();

} // namespace FenixOrbita
