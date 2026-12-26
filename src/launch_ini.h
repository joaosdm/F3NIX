#pragma once

#include <string>

namespace FenixDashlaunch {

struct LaunchConfig {
    bool fileFound = false;        // true apenas se launch.ini foi realmente lido do disco
    std::string loadedPath;        // Caminho efetivamente carregado (ex: Usb0:\launch.ini ou Hdd1:\launch.ini)

    std::string defaultXex = "Hdd:\\F3NIX\\F3NIX.xex";
    std::string plugins[5];

    // Bloqueios de rede / atualização da Xbox Live (reduzem risco quando ativos, sem garantia absoluta)
    bool liveblock = false;
    bool livestrong = false;
    bool noupdater = false;

    // Patches de conveniência homebrew (System Link / conteúdo / estabilidade)
    bool pingpatch = true;
    bool contpatch = true;
    bool licpatch = true;
    bool fatalreboot = true;
    bool exchandler = true;
};

// Procura e carrega launch.ini automaticamente em Usb0:\launch.ini e Hdd1:\launch.ini
LaunchConfig LoadAuto();

// Carrega launch.ini de um caminho específico
LaunchConfig Load(const std::string& path);

// Salva launch.ini atualizado com segurança
bool Save(const LaunchConfig& cfg, const std::string& path = "Usb0:\\launch.ini");

} // namespace FenixDashlaunch
