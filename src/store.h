#pragma once

#include "cloud_client.h"
#include "scanner.h"
#include <string>
#include <vector>

namespace FenixStore {

struct StorePackage {
    std::string id;
    std::string name;
    std::string category;
    std::string remotePath;
    std::string installDir;
    std::string fileName;
    std::string targetTitleId;
    std::string description;
};

// Returns built-in catalog of popular Xbox 360 homebrew & emulators (served via Cloud Bridge /Store/)
std::vector<StorePackage> GetCatalog();

// Fetches dynamic catalog from Cloud Bridge (/api/store/catalog), falling back to built-in catalog
std::vector<StorePackage> FetchCatalog(const FenixCloud::CloudConfig& cfg);

// Downloads package binary from Cloud Bridge (/Store/<remotePath>) into Hdd1:\<installDir>\<fileName>
bool InstallPackage(const FenixCloud::CloudConfig& cfg, const StorePackage& pkg,
                    FenixCloud::ProgressCallback cb = 0);

// Resolves target directory (auto-detecting game folder by TitleID for Mods/Translations)
// and enqueues single-file or multi-file pack downloads asynchronously with auto-backup.
int QueueInstallPackage(const FenixCloud::CloudConfig& cfg,
                        const StorePackage& pkg,
                        const std::vector<FenixScanner::GameEntry>& games,
                        std::string& outStatus);

} // namespace FenixStore
