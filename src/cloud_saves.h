#pragma once

#include "cloud_client.h"
#include <string>

namespace FenixCloudSaves {

struct SyncReport {
    int uploaded;
    int downloaded;
    int failed;

    SyncReport() : uploaded(0), downloaded(0), failed(0) {}
};

// Uploads local saves under Hdd1:\Content\<profileId>\ to /Saves/<profileId>/ on Cloud Bridge
SyncReport BackupProfileSaves(const FenixCloud::CloudConfig& cfg, const std::string& profileDir = "Hdd1:\\Content");

// Auto-sync: uploads saves for a specific TitleID across all user profiles (skips shared 0000000000000000)
SyncReport BackupTitleSaves(const FenixCloud::CloudConfig& cfg, const std::string& titleId,
                            const std::string& profileDir = "Hdd1:\\Content");

// Restores remote saves recursively from /Saves/ back to Hdd1:\F3NIX\RestoredSaves
SyncReport RestoreCloudSaves(const FenixCloud::CloudConfig& cfg, const std::string& localDest = "Hdd1:\\F3NIX\\RestoredSaves");

} // namespace FenixCloudSaves
