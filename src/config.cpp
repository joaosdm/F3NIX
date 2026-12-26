#include "config.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace FenixConfig {

static std::string TrimLine(const char* s) {
    std::string out(s);
    while (!out.empty() && (out.back() == '\n' || out.back() == '\r' || out.back() == ' ')) {
        out.pop_back();
    }
    return out;
}

Settings Load(const std::string& path) {
    Settings s;
    FILE* f = std::fopen(path.c_str(), "r");
    if (!f) return s;

    char line[256];
    while (std::fgets(line, sizeof(line), f)) {
        if (std::strncmp(line, "fan_speed=", 10) == 0) {
            s.fanSpeedPercent = std::atoi(line + 10);
        } else if (std::strncmp(line, "last_category=", 14) == 0) {
            s.lastCategory = std::atoi(line + 14);
        } else if (std::strncmp(line, "show_temps=", 11) == 0) {
            s.showTempsInHud = (std::atoi(line + 11) != 0);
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
        }
    }
    std::fclose(f);
    return s;
}

bool Save(const Settings& s, const std::string& path) {
    FILE* f = std::fopen(path.c_str(), "w");
    if (!f) return false;

    std::fprintf(f, "# Fenix Dashboard Config\n");
    std::fprintf(f, "fan_speed=%d\n", s.fanSpeedPercent);
    std::fprintf(f, "last_category=%d\n", s.lastCategory);
    std::fprintf(f, "show_temps=%d\n", s.showTempsInHud ? 1 : 0);
    std::fprintf(f, "ftp_enabled=%d\n", s.ftpEnabled ? 1 : 0);
    std::fprintf(f, "ftp_port=%d\n", s.ftpPort);
    std::fprintf(f, "ftp_user=%s\n", s.ftpUser.c_str());
    std::fprintf(f, "ftp_password=%s\n", s.ftpPassword.c_str());
    std::fclose(f);
    return true;
}

} // namespace FenixConfig
