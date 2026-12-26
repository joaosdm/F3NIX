#pragma once

#include <string>

namespace FenixConfig {

struct Settings {
    int fanSpeedPercent = 0;         // 0 = Auto, 40..100 = Manual
    int lastCategory = 0;            // Última aba selecionada
    bool showTempsInHud = true;      // Mostrar CPU/GPU/eDRAM no topo
    std::string language = "en";     // Idioma da UI: en, pt-BR, es, fr

    // Servidor FTP simples e seguro (estilo Aurora)
    bool ftpEnabled = true;
    int ftpPort = 21;
    std::string ftpUser = "fenix";
    std::string ftpPassword = "fenix"; // Padrão com senha; editável em fenix.ini ou pela UI

    // Web Control & REST API na LAN local (desativável em modo estritamente offline)
    bool webApiEnabled = true;
    int webApiPort = 9999;

    // F3NIX Cloud (acesso a Google Drive / rclone / servidor pessoal via F3NIX Cloud Bridge)
    bool cloudEnabled = false;
    std::string cloudHost;
    int cloudPort = 8080;
    std::string cloudToken;
};

Settings Load(const std::string& path = "Hdd1:\\F3NIX\\fenix.ini");
bool Save(const Settings& s, const std::string& path = "Hdd1:\\F3NIX\\fenix.ini");

} // namespace FenixConfig
