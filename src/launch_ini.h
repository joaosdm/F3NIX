#pragma once

#include <string>

namespace FenixDashlaunch {

struct LaunchConfig {
    std::string defaultXex = "Hdd:\\F3NIX\\F3NIX.xex";
    std::string plugins[5];

    // Proteções essenciais para Xbox 360 desbloqueado (ABadAvatar/XeUnshackle/RGH)
    bool liveblock = true;
    bool livestrong = false;
    bool noupdater = true;
    bool pingpatch = true;
    bool contpatch = true;
    bool licpatch = true;
    bool fatalreboot = true;
    bool exchandler = true;
};

// Carrega launch.ini de Usb0:\launch.ini ou Hdd1:\launch.ini
LaunchConfig Load(const std::string& path = "Usb0:\\launch.ini");

// Salva launch.ini atualizado com segurança
bool Save(const LaunchConfig& cfg, const std::string& path = "Usb0:\\launch.ini");

} // namespace FenixDashlaunch
