#pragma once

#include <string>
#include <vector>

namespace FenixEmulators {

struct EmulatorProfile {
    std::string id;
    std::string name;
    std::string system;
    std::string folderName;
    std::string xexName;
    std::string romsSubdir;
    std::vector<std::string> extensions;

    bool installed;
    std::string resolvedXexPath;
    std::string resolvedRomsDir;
    int romCount;

    EmulatorProfile() : installed(false), romCount(0) {}
};

std::vector<EmulatorProfile> GetSupportedCatalog();
std::vector<EmulatorProfile> ScanInstalledEmulators();
std::vector<std::string> ListRoms(const EmulatorProfile& emu);
bool LaunchEmulator(const EmulatorProfile& emu);

} // namespace FenixEmulators
