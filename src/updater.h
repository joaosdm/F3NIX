#pragma once

#include "cloud_client.h"
#include "f3nix_compat.h"
#include <string>

namespace FenixUpdater {

static const char* const CURRENT_VERSION = "0.2.0-alpha";

struct UpdateInfo {
    bool available;
    std::string version;
    uint64_t sizeBytes;
    std::string crc32;
    std::string notes;

    UpdateInfo() : available(false), sizeBytes(0) {}
};

typedef void (*ProgressCallback)(float progress01);

std::string GetInstalledXexPath();
bool CheckForUpdate(const FenixCloud::CloudConfig& cfg, UpdateInfo& outInfo);
bool DownloadAndInstall(const FenixCloud::CloudConfig& cfg, const UpdateInfo& info, ProgressCallback cb = 0);

} // namespace FenixUpdater
