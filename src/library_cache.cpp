#include "library_cache.h"
#include "f3nix_compat.h"

#include <cstdio>
#include <cstdlib>

namespace FenixCache {

std::vector<FenixScanner::GameEntry> LoadLibrary(const std::string& path) {
    std::vector<FenixScanner::GameEntry> games;
    FILE* f = std::fopen(path.c_str(), "r");
    if (!f) return games;

    char line[1024];
    bool versionOk = false;
    bool firstLine = true;
    while (std::fgets(line, sizeof(line), f)) {
        std::string s(line);
        while (!s.empty() && (f3nix_str_back(s) == '\n' || f3nix_str_back(s) == '\r')) f3nix_str_pop_back(s);
        if (firstLine) {
            firstLine = false;
            if (s == "# F3NIX Instant Boot Library Cache v3") {
                versionOk = true;
                continue;
            }
            // Older cache format (pre-.xbe / pre-ROM): force one clean rescan on boot
            std::fclose(f);
            return games;
        }
        if (!versionOk || s.empty() || s[0] == '#') continue;

        size_t p1 = s.find('|');
        size_t p2 = (p1 != std::string::npos) ? s.find('|', p1 + 1) : std::string::npos;
        size_t p3 = (p2 != std::string::npos) ? s.find('|', p2 + 1) : std::string::npos;
        size_t p4 = (p3 != std::string::npos) ? s.find('|', p3 + 1) : std::string::npos;
        size_t p5 = (p4 != std::string::npos) ? s.find('|', p4 + 1) : std::string::npos;
        if (p5 == std::string::npos) continue;
        size_t p6 = s.find('|', p5 + 1);
        size_t p7 = (p6 != std::string::npos) ? s.find('|', p6 + 1) : std::string::npos;
        size_t p8 = (p7 != std::string::npos) ? s.find('|', p7 + 1) : std::string::npos;

        FenixScanner::GameEntry e;
        e.type      = static_cast<FenixScanner::GameType::Value>(std::atoi(s.substr(0, p1).c_str()));
        e.titleId   = s.substr(p1 + 1, p2 - p1 - 1);
        e.title     = s.substr(p2 + 1, p3 - p2 - 1);
        e.execPath  = s.substr(p3 + 1, p4 - p3 - 1);
        e.coverPath = s.substr(p4 + 1, p5 - p4 - 1);
        if (p6 == std::string::npos) {
            e.bgPath = s.substr(p5 + 1);
        } else if (p7 == std::string::npos) {
            e.bgPath   = s.substr(p5 + 1, p6 - p5 - 1);
            e.synopsis = s.substr(p6 + 1);
        } else if (p8 == std::string::npos) {
            e.bgPath     = s.substr(p5 + 1, p6 - p5 - 1);
            e.synopsis   = s.substr(p6 + 1, p7 - p6 - 1);
            e.isRomEntry = (std::atoi(s.substr(p7 + 1).c_str()) != 0);
        } else {
            e.bgPath     = s.substr(p5 + 1, p6 - p5 - 1);
            e.synopsis   = s.substr(p6 + 1, p7 - p6 - 1);
            e.isRomEntry = (std::atoi(s.substr(p7 + 1, p8 - p7 - 1).c_str()) != 0);
            e.subtitle   = s.substr(p8 + 1);
        }
        games.push_back(e);
    }

    std::fclose(f);
    return games;
}

bool SaveLibrary(const std::vector<FenixScanner::GameEntry>& games, const std::string& path) {
    std::string tmpPath = path + ".tmp";
    FILE* f = std::fopen(tmpPath.c_str(), "w");
    if (!f) return false;

    std::fprintf(f, "# F3NIX Instant Boot Library Cache v3\n");
    for (size_t i = 0; i < games.size(); ++i) {
        const FenixScanner::GameEntry& g = games[i];
        std::fprintf(f, "%d|%s|%s|%s|%s|%s|%s|%d|%s\n",
                     static_cast<int>(g.type),
                     g.titleId.c_str(),
                     g.title.c_str(),
                     g.execPath.c_str(),
                     g.coverPath.c_str(),
                     g.bgPath.c_str(),
                     g.synopsis.c_str(),
                     g.isRomEntry ? 1 : 0,
                     g.subtitle.c_str());
    }
    std::fclose(f);

    std::remove(path.c_str());
    return std::rename(tmpPath.c_str(), path.c_str()) == 0;
}

} // namespace FenixCache
