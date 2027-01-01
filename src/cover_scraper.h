#pragma once

#include "cloud_client.h"
#include "scanner.h"
#include <string>
#include <vector>

namespace FenixCoverScraper {

// Downloads missing cover art for games with valid TitleIDs from Cloud Bridge (/api/cover)
// into Hdd1:\F3NIX\Assets\Covers\<TitleID>.jpg and updates game.coverPath.
int FetchMissingCovers(const FenixCloud::CloudConfig& cfg, std::vector<FenixScanner::GameEntry>& games, bool forceRefresh = false);

} // namespace FenixCoverScraper
