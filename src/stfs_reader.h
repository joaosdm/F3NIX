#pragma once

#include "f3nix_compat.h"
#include <string>
#include <vector>

namespace FenixSTFS {

struct PackageInfo {
    bool valid;
    uint32_t titleId;
    uint32_t contentType;
    std::string displayName;
    std::string titleName;
    std::vector<uint8_t> thumbnailPng;

    PackageInfo() : valid(false), titleId(0), contentType(0) {}
};

PackageInfo ReadPackageHeader(const std::string& filePath);
std::string FormatTitleId(uint32_t titleId);

} // namespace FenixSTFS
