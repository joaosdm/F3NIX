#include "scanner.h"
#include "stfs_reader.h"
#include "f3nix_compat.h"

#include <algorithm>

namespace FenixScanner {

static bool CompareGamesByTitle(const GameEntry& a, const GameEntry& b) {
    return a.title < b.title;
}

void ScanXexDirectory(const std::string& rootPath, GameType::Value type, std::vector<GameEntry>& out) {
#ifdef _XBOX
    WIN32_FIND_DATAA fd;
    std::string pattern = rootPath + "\\*";
    HANDLE hFind = FindFirstFileA(pattern.c_str(), &fd);
    if (hFind == INVALID_HANDLE_VALUE) return;

    do {
        if ((fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && fd.cFileName[0] != '.') {
            std::string subDir = rootPath + "\\" + fd.cFileName;
            std::string xexPath = subDir + "\\default.xex";

            DWORD attr = GetFileAttributesA(xexPath.c_str());
            if (attr != INVALID_FILE_ATTRIBUTES && !(attr & FILE_ATTRIBUTE_DIRECTORY)) {
                GameEntry entry;
                entry.title = fd.cFileName;
                entry.execPath = xexPath;
                entry.type = type;
                out.push_back(entry);
            }
        }
    } while (FindNextFileA(hFind, &fd));

    FindClose(hFind);
#else
    (void)rootPath; (void)type; (void)out;
#endif
}

static void ScanStfsSubfolder(const std::string& folder, GameType::Value type, std::vector<GameEntry>& out) {
#ifdef _XBOX
    WIN32_FIND_DATAA fd;
    std::string pattern = folder + "\\*";
    HANDLE hFind = FindFirstFileA(pattern.c_str(), &fd);
    if (hFind == INVALID_HANDLE_VALUE) return;

    do {
        if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) {
            std::string filePath = folder + "\\" + fd.cFileName;
            FenixSTFS::PackageInfo pkg = FenixSTFS::ReadPackageHeader(filePath);
            if (pkg.valid) {
                GameEntry entry;
                entry.title = !pkg.displayName.empty() ? pkg.displayName : pkg.titleName;
                if (entry.title.empty()) entry.title = fd.cFileName;
                entry.execPath = filePath;
                entry.titleId = FenixSTFS::FormatTitleId(pkg.titleId);
                entry.type = type;
                entry.embeddedIconPng = pkg.thumbnailPng;
                out.push_back(entry);
            }
        }
    } while (FindNextFileA(hFind, &fd));

    FindClose(hFind);
#else
    (void)folder; (void)type; (void)out;
#endif
}

void ScanContentDirectory(const std::string& contentRoot, std::vector<GameEntry>& out) {
#ifdef _XBOX
    WIN32_FIND_DATAA fd;
    std::string pattern = contentRoot + "\\*";
    HANDLE hFind = FindFirstFileA(pattern.c_str(), &fd);
    if (hFind == INVALID_HANDLE_VALUE) return;

    do {
        if ((fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && fd.cFileName[0] != '.') {
            std::string titleDir = contentRoot + "\\" + fd.cFileName;
            ScanStfsSubfolder(titleDir + "\\00007000", GameType::Xbox360GOD, out);
            ScanStfsSubfolder(titleDir + "\\000D0000", GameType::Xbox360XBLA, out);
        }
    } while (FindNextFileA(hFind, &fd));

    FindClose(hFind);
#else
    (void)contentRoot; (void)out; (void)ScanStfsSubfolder;
#endif
}

std::vector<GameEntry> ScanAllDefaultPaths() {
    std::vector<GameEntry> games;

    ScanContentDirectory("Hdd1:\\Content\\0000000000000000", games);
    ScanXexDirectory("Hdd1:\\Games", GameType::Xbox360XEX, games);
    ScanXexDirectory("Hdd1:\\Emuladores", GameType::Emulator, games);
    ScanXexDirectory("Usb0:\\Games", GameType::Xbox360XEX, games);

    std::sort(games.begin(), games.end(), CompareGamesByTitle);

    if (games.empty()) {
        GameEntry demo;
        demo.title = "F3NIX Dashboard (No games found)";
        demo.type = GameType::Homebrew;
        games.push_back(demo);
    }

    return games;
}

std::vector<int> FilterByCategory(const std::vector<GameEntry>& games, Category::Value cat) {
    std::vector<int> indices;
    for (size_t i = 0; i < games.size(); ++i) {
        bool match = false;
        switch (cat) {
            case Category::Games:
                match = (games[i].type == GameType::Xbox360GOD ||
                         games[i].type == GameType::Xbox360XBLA ||
                         games[i].type == GameType::Xbox360XEX);
                break;
            case Category::AppsAndEmus:
                match = (games[i].type == GameType::Emulator ||
                         games[i].type == GameType::Homebrew);
                break;
            default:
                break;
        }
        if (match) indices.push_back(static_cast<int>(i));
    }
    return indices;
}

const char* CategoryName(Category::Value cat) {
    switch (cat) {
        case Category::Games:       return "Games";
        case Category::AppsAndEmus: return "Emulators";
        default:                    return "";
    }
}

const char* GameTypeBadge(GameType::Value type) {
    switch (type) {
        case GameType::Xbox360GOD:  return "GOD";
        case GameType::Xbox360XBLA: return "XBLA";
        case GameType::Xbox360XEX:  return "XEX";
        case GameType::Emulator:    return "EMU";
        case GameType::Homebrew:    return "HOMEBREW";
        default:                    return "APP";
    }
}

} // namespace FenixScanner
