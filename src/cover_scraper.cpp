#include "cover_scraper.h"
#include "f3nix_compat.h"
#include "file_manager.h"

namespace FenixCoverScraper {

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

int FetchMissingCovers(const FenixCloud::CloudConfig& cfg, std::vector<FenixScanner::GameEntry>& games) {
    if (!cfg.enabled || cfg.host.empty()) return 0;
    FenixCloud::Client client(cfg);
    if (!client.Ping()) return 0;

    const std::string coverDir = "game:\\Assets\\Covers";
    FenixFileManager::CreateFolder("game:\\Assets");
    FenixFileManager::CreateFolder(coverDir);

    int fetched = 0;
    for (std::size_t i = 0; i < games.size(); ++i) {
        FenixScanner::GameEntry& g = games[i];
        if (g.titleId.empty()) continue;

        FetchGameMetadata(client, g);

        std::string localPath = coverDir + "\\" + g.titleId + ".jpg";
        if (FileExists(localPath)) {
            if (g.coverPath.empty()) g.coverPath = localPath;
            if (g.bgPath.empty()) g.bgPath = localPath;
            continue;
        }

        if (!g.coverPath.empty()) {
            if (g.bgPath.empty()) g.bgPath = g.coverPath;
            continue;
        }

        std::string remotePath = "/Covers/" + g.titleId + ".jpg";
        if (client.DownloadFile(remotePath, localPath)) {
            g.coverPath = localPath;
            if (g.bgPath.empty()) g.bgPath = localPath;
            fetched++;
        }
    }
    return fetched;
}

} // namespace FenixCoverScraper
