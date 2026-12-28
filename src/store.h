#pragma once

#include "cloud_client.h"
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
};

// Returns built-in catalog of popular Xbox 360 homebrew & emulators (served via Cloud Bridge /Store/)
std::vector<StorePackage> GetCatalog();

// Fetches dynamic catalog from Cloud Bridge (/api/store/catalog), falling back to built-in catalog
std::vector<StorePackage> FetchCatalog(const FenixCloud::CloudConfig& cfg);

// Downloads package binary from Cloud Bridge (/Store/<remotePath>) into Hdd1:\<installDir>\<fileName>
bool InstallPackage(const FenixCloud::CloudConfig& cfg, const StorePackage& pkg,
                    FenixCloud::ProgressCallback cb = 0);

} // namespace FenixStore
