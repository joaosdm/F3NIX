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
    uint64_t sizeBytes;
    std::string sizeLabel;

    StorePackage() : sizeBytes(0) {}
};

// Formats byte counts into human-readable labels (e.g. "112.5 MB", "7.2 MB", "850 KB")
std::string FormatSizeBytes(uint64_t bytes);

// Downloads Store hero/card artwork into game:\Assets\store\<id>.jpg if missing
bool EnsureStoreArtwork(const FenixCloud::CloudConfig& cfg, const StorePackage& pkg);

// Resolves executable launch path for single-file or folder packages
std::string ResolvePackageLaunchXex(const StorePackage& pkg);

// Installs a PT-BR translation directly into the owned game's folder with automatic backup
// of original files (.f3nix_backup) and writes a .f3nix_ptbr_installed marker upon success.
bool InstallTranslationPackage(const FenixCloud::CloudConfig& cfg,
                               const StorePackage& pkg,
                               const std::vector<FenixScanner::GameEntry>& games,
                               FenixCloud::ProgressCallback cb,
                               std::string& outStatus);

// Returns built-in catalog of popular Xbox 360 homebrew & emulators (served via Cloud Bridge /Store/)
std::vector<StorePackage> GetCatalog();

// Loads disk-cached catalog from game:\Cache\store_catalog.txt (instant, <15ms), falling back to GetCatalog()
std::vector<StorePackage> LoadCachedCatalog();

// Fetches dynamic catalog from Cloud Bridge (/api/store/catalog), falling back to cached/built-in catalog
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
