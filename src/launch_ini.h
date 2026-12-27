#pragma once

#include <string>

namespace FenixDashlaunch {

struct LaunchConfig {
    bool fileFound;
    std::string loadedPath;
    std::string defaultXex;
    std::string plugins[5];

    bool liveblock;
    bool livestrong;
    bool noupdater;

    bool pingpatch;
    bool contpatch;
    bool licpatch;
    bool fatalreboot;
    bool exchandler;

    LaunchConfig()
        : fileFound(false), defaultXex("Hdd:\\F3NIX\\F3NIX.xex"),
          liveblock(false), livestrong(false), noupdater(false),
          pingpatch(true), contpatch(true), licpatch(true),
          fatalreboot(true), exchandler(true) {}
};

LaunchConfig LoadAuto();
LaunchConfig Load(const std::string& path);
bool Save(const LaunchConfig& cfg, const std::string& path = "Usb0:\\launch.ini");

} // namespace FenixDashlaunch
