#include "cover_scraper.h"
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

int FetchMissingCovers(const FenixCloud::CloudConfig& cfg, std::vector<FenixScanner::GameEntry>& games) {
    if (!cfg.enabled || cfg.host.empty()) return 0;
    FenixCloud::Client client(cfg);
    if (!client.Ping()) return 0;

    const std::string coverDir = "Hdd1:\\F3NIX\\Assets\\Covers";
    FenixFileManager::CreateFolder(coverDir);

    int fetched = 0;
    for (std::size_t i = 0; i < games.size(); ++i) {
        FenixScanner::GameEntry& g = games[i];
        if (g.titleId.empty() || !g.coverPath.empty()) continue;

        std::string localPath = coverDir + "\\" + g.titleId + ".jpg";
        if (FileExists(localPath)) {
            g.coverPath = localPath;
            continue;
        }

        std::string remotePath = "/Covers/" + g.titleId + ".jpg";
        if (client.DownloadFile(remotePath, localPath)) {
            g.coverPath = localPath;
            fetched++;
        }
    }
    return fetched;
}

} // namespace FenixCoverScraper
