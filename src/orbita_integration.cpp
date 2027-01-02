#include "orbita_integration.h"
#include "launcher.h"
#include "f3nix_compat.h"

#include <cstdio>
#include <fstream>
#include <set>
#include <sstream>

namespace FenixOrbita {

static uint32_t Fnv1a32(const std::string& s) {
    uint32_t h = 0x811c9dc5u;
    for (size_t i = 0; i < s.size(); ++i) {
        h ^= static_cast<unsigned char>(s[i]);
        h *= 0x01000193u;
    }
    return h;
}

static bool FileExists(const std::string& path) {
#ifdef _XBOX
    DWORD attr = GetFileAttributesA(path.c_str());
    return (attr != INVALID_FILE_ATTRIBUTES && !(attr & FILE_ATTRIBUTE_DIRECTORY));
#else
    std::ifstream f(path.c_str());
    return f.good();
#endif
}

OrbitaStatus Detect() {
    OrbitaStatus st;
#ifdef _XBOX
    const char* dirs[5] = {
        "Hdd1:\\Apps\\orbita",
        "Hdd1:\\orbita",
        "Hdd1:\\Emuladores\\orbita",
        "Usb0:\\Apps\\orbita",
        "Usb0:\\orbita"
    };
    for (int i = 0; i < 5; ++i) {
        std::string xex = std::string(dirs[i]) + "\\default.xex";
        if (FileExists(xex)) {
            st.installed = true;
            st.baseDir = dirs[i];
            st.xexPath = xex;
            break;
        }
    }
#endif
    return st;
}

bool Launch() {
    OrbitaStatus st = Detect();
    if (!st.installed || st.xexPath.empty()) return false;
    return FenixLauncher::LaunchXex(st.xexPath);
}

bool LaunchGame(const std::string& storeId) {
    OrbitaStatus st = Detect();
    if (!st.installed || st.xexPath.empty()) return false;
#ifdef _XBOX
    if (!storeId.empty() && storeId.size() < 256) {
        XSetLaunchData(const_cast<char*>(storeId.c_str()), static_cast<DWORD>(storeId.size() + 1));
    }
#else
    (void)storeId;
#endif
    return FenixLauncher::LaunchXex(st.xexPath);
}

int LoadSyncedGames(std::vector<FenixScanner::GameEntry>& outGames) {
    OrbitaStatus st = Detect();
    if (!st.installed || st.baseDir.empty()) return 0;

    std::string rowsPath = st.baseDir + "\\XC360\\ROWS.TXT";
    std::ifstream in(rowsPath.c_str());
    if (!in.is_open()) return 0;

    std::set<std::string> seenIds;
    std::string line;
    int added = 0;
    while (std::getline(in, line)) {
        if (!line.empty() && line[line.size() - 1] == '\r') {
            line.erase(line.size() - 1);
        }
        if (line.empty() || line[0] == '#' || line.compare(0, 7, "XCCROWS") == 0) {
            continue;
        }

        // Format: SLUG \t STORE_ID \t FLAGS \t DISPLAY_TITLE
        std::vector<std::string> cols;
        std::stringstream ss(line);
        std::string tok;
        while (std::getline(ss, tok, '\t')) {
            cols.push_back(tok);
        }
        if (cols.size() < 4) continue;

        const std::string& storeId = cols[1];
        const std::string& title = cols[3];
        if (storeId.empty() || title.empty()) continue;
        if (seenIds.find(storeId) != seenIds.end()) continue;
        seenIds.insert(storeId);

        char hexBuf[16];
        std::sprintf(hexBuf, "%08X", Fnv1a32(storeId));

        std::string coverPath = st.baseDir + "\\XC360\\COVERS\\" + hexBuf + ".JPG";
        std::string heroPath = st.baseDir + "\\XC360\\HERO\\" + hexBuf + ".JPG";

        FenixScanner::GameEntry g;
        g.title = title;
        g.subtitle = "Xbox Cloud Gaming • Órbita";
        g.titleId = storeId;
        g.type = FenixScanner::GameType::CloudPlay;
        g.execPath = "orbita://" + storeId;
        if (FileExists(coverPath)) {
            g.coverPath = coverPath;
        }
        if (FileExists(heroPath)) {
            g.bgPath = heroPath;
        } else if (!g.coverPath.empty()) {
            g.bgPath = g.coverPath;
        }
        outGames.push_back(g);
        ++added;
    }
    return added;
}

const char* GetThirdPartyDisclaimer() {
    return "Orbita is third-party software (x360.pistatrack.com). "
           "F3NIX supports the project and provides a shortcut to launch it, "
           "but is not affiliated with it and assumes no responsibility for any failures or service issues.";
}

} // namespace FenixOrbita
