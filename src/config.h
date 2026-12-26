#pragma once

#include <string>

namespace FenixConfig {

struct Settings {
    int fanSpeedPercent = 0;         // 0 = Auto, 40..100 = Manual
    int lastCategory = 0;            // Última aba selecionada
    bool showTempsInHud = true;      // Mostrar CPU/GPU/eDRAM no topo

    // Servidor FTP simples e seguro (estilo Aurora)
    bool ftpEnabled = true;
    int ftpPort = 21;
    std::string ftpUser = "fenix";
    std::string ftpPassword = "fenix"; // Padrão com senha; editável em fenix.ini ou pela UI
};

Settings Load(const std::string& path = "Hdd1:\\Fenix\\fenix.ini");
bool Save(const Settings& s, const std::string& path = "Hdd1:\\Fenix\\fenix.ini");

} // namespace FenixConfig
