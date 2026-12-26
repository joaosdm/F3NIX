#include "library_cache.h"

#include <cstdio>
#include <cstdlib>

namespace FenixCache {

std::vector<FenixScanner::GameEntry> LoadLibrary(const std::string& path) {
    std::vector<FenixScanner::GameEntry> games;
    FILE* f = std::fopen(path.c_str(), "r");
    if (!f) return games;

    char line[1024];
    while (std::fgets(line, sizeof(line), f)) {
        std::string s(line);
        while (!s.empty() && (s.back() == '\n' || s.back() == '\r')) s.pop_back();
        if (s.empty() || s[0] == '#') continue;

        // Formato: type|titleId|title|execPath|coverPath|bgPath
        size_t p1 = s.find('|');
        size_t p2 = (p1 != std::string::npos) ? s.find('|', p1 + 1) : std::string::npos;
        size_t p3 = (p2 != std::string::npos) ? s.find('|', p2 + 1) : std::string::npos;
        size_t p4 = (p3 != std::string::npos) ? s.find('|', p3 + 1) : std::string::npos;
        size_t p5 = (p4 != std::string::npos) ? s.find('|', p4 + 1) : std::string::npos;
        if (p5 == std::string::npos) continue;

        FenixScanner::GameEntry e;
        e.type      = static_cast<FenixScanner::GameType>(std::atoi(s.substr(0, p1).c_str()));
        e.titleId   = s.substr(p1 + 1, p2 - p1 - 1);
        e.title     = s.substr(p2 + 1, p3 - p2 - 1);
        e.execPath  = s.substr(p3 + 1, p4 - p3 - 1);
        e.coverPath = s.substr(p4 + 1, p5 - p4 - 1);
        e.bgPath    = s.substr(p5 + 1);
        games.push_back(e);
    }

    std::fclose(f);
    return games;
}

bool SaveLibrary(const std::vector<FenixScanner::GameEntry>& games, const std::string& path) {
    // Gravação atômica: escreve em .tmp e renomeia para evitar corrupção se o console desligar
    std::string tmpPath = path + ".tmp";
    FILE* f = std::fopen(tmpPath.c_str(), "w");
    if (!f) return false;

    std::fprintf(f, "# F3NIX Instant Boot Library Cache\n");
    for (const auto& g : games) {
        std::fprintf(f, "%d|%s|%s|%s|%s|%s\n",
                     static_cast<int>(g.type),
                     g.titleId.c_str(),
                     g.title.c_str(),
                     g.execPath.c_str(),
                     g.coverPath.c_str(),
                     g.bgPath.c_str());
    }
    std::fclose(f);

    std::remove(path.c_str());
    return std::rename(tmpPath.c_str(), path.c_str()) == 0;
}

} // namespace FenixCache
