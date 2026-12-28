#pragma once

#include "launch_ini.h"
#include <string>

namespace FenixSystemLink {

struct Status {
    bool pingPatchEnabled;
    bool networkReady;
    std::string localIp;
    std::string summary;

    Status() : pingPatchEnabled(false), networkReady(false), localIp("0.0.0.0") {}
};

// Reads current System Link / XLink Kai readiness (Dashlaunch pingpatch + LAN IP)
Status QueryStatus(const FenixDashlaunch::LaunchConfig& launchCfg);

// Enables pingpatch in launch.ini so System Link works over XLink Kai / LiNK (>30ms ping)
bool EnablePingPatch(FenixDashlaunch::LaunchConfig& launchCfg);

} // namespace FenixSystemLink
