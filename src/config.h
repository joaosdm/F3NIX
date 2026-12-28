#pragma once

#include <string>

namespace FenixConfig {

struct Settings {
    int fanSpeedPercent;
    int lastCategory;
    bool showTempsInHud;
    std::string language;

    bool ftpEnabled;
    int ftpPort;
    std::string ftpUser;
    std::string ftpPassword;

    bool webApiEnabled;
    int webApiPort;

    bool cloudEnabled;
    std::string cloudHost;
    int cloudPort;
    std::string cloudToken;

    Settings()
        : fanSpeedPercent(0), lastCategory(0), showTempsInHud(true), language("en"),
          ftpEnabled(true), ftpPort(21), ftpUser("fenix"), ftpPassword("fenix"),
          webApiEnabled(true), webApiPort(9999),
          cloudEnabled(true), cloudHost("api.f3nix.cloud"), cloudPort(80) {}
};

Settings Load(const std::string& path = "Hdd1:\\F3NIX\\fenix.ini");
bool Save(const Settings& s, const std::string& path = "Hdd1:\\F3NIX\\fenix.ini");

} // namespace FenixConfig
