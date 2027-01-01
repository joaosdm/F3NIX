#include "config.h"
#include "f3nix_compat.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace FenixConfig {

static std::string TrimLine(const char* s) {
    std::string out(s);
    while (!out.empty() && (f3nix_str_back(out) == '\n' || f3nix_str_back(out) == '\r' || f3nix_str_back(out) == ' ')) {
        f3nix_str_pop_back(out);
    }
    return out;
}

Settings Load(const std::string& path) {
    Settings s;
    FILE* f = std::fopen(path.c_str(), "r");
    if (!f && path == "game:\\fenix.ini") {
        f = std::fopen("Usb0:\\F3NIX\\fenix.ini", "r");
        if (!f) f = std::fopen("Hdd1:\\F3NIX\\fenix.ini", "r");
    }
    if (!f) return s;

    char line[256];
    while (std::fgets(line, sizeof(line), f)) {
        if (std::strncmp(line, "fan_speed=", 10) == 0) {
            s.fanSpeedPercent = std::atoi(line + 10);
        } else if (std::strncmp(line, "last_category=", 14) == 0) {
            s.lastCategory = std::atoi(line + 14);
        } else if (std::strncmp(line, "show_temps=", 11) == 0) {
            s.showTempsInHud = (std::atoi(line + 11) != 0);
        } else if (std::strncmp(line, "advanced_mode=", 14) == 0) {
            s.advancedMode = (std::atoi(line + 14) != 0);
        } else if (std::strncmp(line, "language=", 9) == 0) {
            std::string lang = TrimLine(line + 9);
            if (!lang.empty()) s.language = lang;
        } else if (std::strncmp(line, "ftp_enabled=", 12) == 0) {
            s.ftpEnabled = (std::atoi(line + 12) != 0);
        } else if (std::strncmp(line, "ftp_port=", 9) == 0) {
            int p = std::atoi(line + 9);
            if (p > 0 && p <= 65535) s.ftpPort = p;
        } else if (std::strncmp(line, "ftp_user=", 9) == 0) {
            std::string u = TrimLine(line + 9);
            if (!u.empty()) s.ftpUser = u;
        } else if (std::strncmp(line, "ftp_password=", 13) == 0) {
            std::string pw = TrimLine(line + 13);
            if (!pw.empty()) s.ftpPassword = pw;
        } else if (std::strncmp(line, "web_api_enabled=", 16) == 0) {
            s.webApiEnabled = (std::atoi(line + 16) != 0);
        } else if (std::strncmp(line, "web_api_port=", 13) == 0) {
            int p = std::atoi(line + 13);
            if (p > 0 && p <= 65535) s.webApiPort = p;
        } else if (std::strncmp(line, "cloud_enabled=", 14) == 0) {
            s.cloudEnabled = (std::atoi(line + 14) != 0);
        } else if (std::strncmp(line, "cloud_paired=", 13) == 0) {
            s.cloudPaired = (std::atoi(line + 13) != 0);
        } else if (std::strncmp(line, "cloud_host=", 11) == 0) {
            s.cloudHost = TrimLine(line + 11);
        } else if (std::strncmp(line, "cloud_port=", 11) == 0) {
            int p = std::atoi(line + 11);
            if (p > 0 && p <= 65535) s.cloudPort = p;
        } else if (std::strncmp(line, "cloud_token=", 12) == 0) {
            s.cloudToken = TrimLine(line + 12);
        }
    }
    std::fclose(f);
    return s;
}

bool Save(const Settings& s, const std::string& path) {
    FILE* f = std::fopen(path.c_str(), "w");
    if (!f) return false;

    std::fprintf(f, "# F3NIX Dashboard Config\n");
    std::fprintf(f, "fan_speed=%d\n", s.fanSpeedPercent);
    std::fprintf(f, "last_category=%d\n", s.lastCategory);
    std::fprintf(f, "show_temps=%d\n", s.showTempsInHud ? 1 : 0);
    std::fprintf(f, "advanced_mode=%d\n", s.advancedMode ? 1 : 0);
    std::fprintf(f, "language=%s\n", s.language.c_str());
    std::fprintf(f, "ftp_enabled=%d\n", s.ftpEnabled ? 1 : 0);
    std::fprintf(f, "ftp_port=%d\n", s.ftpPort);
    std::fprintf(f, "ftp_user=%s\n", s.ftpUser.c_str());
    std::fprintf(f, "ftp_password=%s\n", s.ftpPassword.c_str());
    std::fprintf(f, "web_api_enabled=%d\n", s.webApiEnabled ? 1 : 0);
    std::fprintf(f, "web_api_port=%d\n", s.webApiPort);
    std::fprintf(f, "cloud_enabled=%d\n", s.cloudEnabled ? 1 : 0);
    std::fprintf(f, "cloud_paired=%d\n", s.cloudPaired ? 1 : 0);
    std::fprintf(f, "cloud_host=%s\n", s.cloudHost.c_str());
    std::fprintf(f, "cloud_port=%d\n", s.cloudPort);
    std::fprintf(f, "cloud_token=%s\n", s.cloudToken.c_str());
    std::fclose(f);
    return true;
}

} // namespace FenixConfig
