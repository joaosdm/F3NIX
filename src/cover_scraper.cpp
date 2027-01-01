#include "cover_scraper.h"
#include "f3nix_compat.h"
#include "file_manager.h"

#include <cstdio>

namespace FenixCoverScraper {

static std::string UrlEncodeTitle(const std::string& s) {
    std::string out;
    for (std::size_t i = 0; i < s.size() && out.size() < 96; ++i) {
        unsigned char c = static_cast<unsigned char>(s[i]);
        if ((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-' || c == '_') {
            out.push_back(static_cast<char>(c));
        } else if (c == ' ') {
            out.push_back('+');
        }
    }
    return out;
}

static std::string HashTitleToId(const std::string& title) {
    uint32_t h = 2166136261u;
    for (std::size_t i = 0; i < title.size(); ++i) {
        h ^= static_cast<unsigned char>(title[i]);
        h *= 16777619u;
    }
    char buf[16];
    std::sprintf(buf, "%08X", h);
    return std::string(buf);
}

static bool FileExists(const std::string& path) {
#ifdef _XBOX
    DWORD attr = GetFileAttributesA(path.c_str());
    return (attr != INVALID_FILE_ATTRIBUTES) && !(attr & FILE_ATTRIBUTE_DIRECTORY);
#else
    (void)path;
    return false;
#endif
}

static bool FetchGameMetadata(const FenixCloud::Client& client, FenixScanner::GameEntry& g) {
    if (g.titleId.empty() || !g.synopsis.empty()) return false;
    std::string body;
    if (!client.FetchText("/api/metadata?titleid=" + g.titleId, body) || body.empty()) return false;

    std::size_t start = 0;
    bool updated = false;
    while (start < body.size()) {
        std::size_t end = body.find('\n', start);
        if (end == std::string::npos) end = body.size();
        std::string line = body.substr(start, end - start);
        if (!line.empty() && f3nix_str_back(line) == '\r') f3nix_str_pop_back(line);
        std::size_t eq = line.find('=');
        if (eq != std::string::npos) {
            std::string k = line.substr(0, eq);
            std::string v = line.substr(eq + 1);
            if (k == "title" && !v.empty() && (g.title.empty() || g.title == g.titleId)) {
                g.title = v;
                updated = true;
            } else if (k == "synopsis" && !v.empty()) {
                g.synopsis = v;
                updated = true;
            }
        }
        start = end + 1;
    }
    return updated;
}

int FetchMissingCovers(const FenixCloud::CloudConfig& cfg, std::vector<FenixScanner::GameEntry>& games, bool forceRefresh) {
    if (!cfg.enabled || cfg.host.empty()) return 0;
    FenixCloud::Client client(cfg);
    if (!client.Ping()) return 0;

    const std::string coverDir = "game:\\Assets\\Covers";
    const std::string bgDir    = "game:\\Assets\\Backdrops";
    FenixFileManager::CreateFolder("game:\\Assets");
    FenixFileManager::CreateFolder(coverDir);
    FenixFileManager::CreateFolder(bgDir);

    int fetched = 0;
    for (std::size_t i = 0; i < games.size(); ++i) {
        FenixScanner::GameEntry& g = games[i];
        std::string id = !g.titleId.empty() ? g.titleId : HashTitleToId(g.title);
        if (id.empty()) continue;

        if (!g.titleId.empty()) {
            FetchGameMetadata(client, g);
        }

        std::string qTitle = UrlEncodeTitle(g.title);
        std::string suffix = qTitle.empty() ? "" : ("&title=" + qTitle);
        if (g.isRomEntry && !g.subtitle.empty()) {
            std::size_t dash = g.subtitle.find("  -  ");
            std::string sysName = (dash != std::string::npos) ? g.subtitle.substr(0, dash) : g.subtitle;
            std::string qSys = UrlEncodeTitle(sysName);
            if (!qSys.empty()) suffix += "&system=" + qSys;
        }

        std::string localCover = coverDir + "\\" + id + ".jpg";
        if (!forceRefresh && FileExists(localCover)) {
            if (g.coverPath.empty()) g.coverPath = localCover;
        } else {
            std::string remoteCover = "/Covers/" + id + ".jpg" + suffix;
            if (client.DownloadFile(remoteCover, localCover)) {
                g.coverPath = localCover;
                fetched++;
            }
        }

        std::string localBg = bgDir + "\\" + id + ".jpg";
        if (!forceRefresh && FileExists(localBg)) {
            g.bgPath = localBg;
        } else {
            std::string remoteBg = "/Backdrops/" + id + ".jpg" + suffix;
            if (client.DownloadFile(remoteBg, localBg)) {
                g.bgPath = localBg;
                fetched++;
            }
        }
    }
    return fetched;
}

} // namespace FenixCoverScraper
