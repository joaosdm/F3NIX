#include "scanner.h"
#include "emulator_hub.h"
#include "stfs_reader.h"
#include "f3nix_compat.h"

#include <algorithm>
#include <cstdio>

namespace FenixScanner {

static uint32_t ReadBE32(const unsigned char* p) {
    return (static_cast<uint32_t>(p[0]) << 24) |
           (static_cast<uint32_t>(p[1]) << 16) |
           (static_cast<uint32_t>(p[2]) << 8)  |
           static_cast<uint32_t>(p[3]);
}

// Reads the 8-hex-char TitleID from an Xbox 360 XEX2 header (Execution Info 0x00040006)
static std::string ReadXexTitleId(const std::string& xexPath) {
    FILE* f = std::fopen(xexPath.c_str(), "rb");
    if (!f) return "";
    unsigned char hdr[24];
    if (std::fread(hdr, 1, 24, f) != 24 ||
        hdr[0] != 'X' || hdr[1] != 'E' || hdr[2] != 'X' || hdr[3] != '2') {
        std::fclose(f);
        return "";
    }
    uint32_t optCount = ReadBE32(hdr + 20);
    if (optCount > 128) optCount = 128;
    std::string result;
    for (uint32_t i = 0; i < optCount; ++i) {
        unsigned char entry[8];
        if (std::fread(entry, 1, 8, f) != 8) break;
        uint32_t key = ReadBE32(entry);
        uint32_t val = ReadBE32(entry + 4);
        if (key == 0x00040006) {
            if (std::fseek(f, static_cast<long>(val + 12), SEEK_SET) == 0) {
                unsigned char tid[4];
                if (std::fread(tid, 1, 4, f) == 4) {
                    char buf[16];
                    std::sprintf(buf, "%02X%02X%02X%02X", tid[0], tid[1], tid[2], tid[3]);
                    result = buf;
                }
            }
            break;
        }
    }
    std::fclose(f);
    return result;
}

static std::string CleanGameTitle(const std::string& raw, const std::string& titleId = "") {
    std::string out;
    out.reserve(raw.size());
    bool capNext = true;
    for (std::size_t i = 0; i < raw.size(); ++i) {
        char c = raw[i];
        if (c == '_' || c == '.') c = ' ';
        if (c == ' ') {
            if (!out.empty() && out[out.size() - 1] != ' ') {
                out.push_back(' ');
                capNext = true;
            }
        } else {
            if (capNext && c >= 'a' && c <= 'z') {
                c = static_cast<char>(c - 'a' + 'A');
            }
            out.push_back(c);
            capNext = false;
        }
    }
    while (!out.empty() && out[out.size() - 1] == ' ') out.erase(out.size() - 1);

    // Strip noisy release tags (PTBR / S1) and distinguish GTA IV vs Episodes from Liberty City
    std::size_t p = out.find(" PTBR");
    if (p != std::string::npos) out.erase(p, 5);
    p = out.find(" Ptbr");
    if (p != std::string::npos) out.erase(p, 5);
    if (out == "FortniteS1" || out == "Fortnite S1") out = "Fortnite";
    if (titleId == "5454082B") out = "Red Dead Redemption";
    if (titleId == "5454086B") out = "Max Payne 3";
    if (titleId == "4B4E085C" && out == "MGSVGZ") out = "Metal Gear Solid V: Ground Zeroes";
    if (titleId == "4B4D0800" && out.find("SR ") == 0) out = "Saints Row: Gat out of Hell";
    if (titleId == "424107DC" && out.find("DBZ") == 0) out = "Dragon Ball Z: Burst Limit";
    if (titleId == "434D0811" && out.find("OF ") == 0) out = "Operation Flashpoint: Dragon Rising";
    if (titleId == "4156091B" && out == "Pro Skater 5") out = "Tony Hawk's Pro Skater 5";
    return out;
}

static bool IsSystemOrCacheTitle(const std::string& titleId, const std::string& title) {
    if (titleId == "FFFE07D1" || titleId == "FFFE07D2" || titleId == "00000000") return true;
    std::string low = title;
    for (std::size_t i = 0; i < low.size(); ++i) {
        if (low[i] >= 'A' && low[i] <= 'Z') low[i] = static_cast<char>(low[i] - 'A' + 'a');
    }
    if (low.find("progress cache") != std::string::npos) return true;
    if (low.find("title context") != std::string::npos) return true;
    if (low.find("system update") != std::string::npos) return true;
    if (low.find("avatar item") != std::string::npos) return true;
    return false;
}

static bool CompareGamesByTitle(const GameEntry& a, const GameEntry& b) {
    // Keep emulator ROMs grouped cleanly by emulator subtitle, then sorted by title!
    if (a.type == GameType::Emulator && b.type == GameType::Emulator) {
        if (a.subtitle != b.subtitle) return a.subtitle < b.subtitle;
        if (a.isRomEntry != b.isRomEntry) return !a.isRomEntry;
    }
    return a.title < b.title;
}

static std::string CleanRomFilename(const std::string& filename) {
    std::string s = filename;
    std::size_t dot = s.find_last_of('.');
    if (dot != std::string::npos) s = s.substr(0, dot);
    // Strip region/dump tags like (USA), (Rev 1), [!]
    std::string out;
    bool inParen = false, inBracket = false;
    for (std::size_t i = 0; i < s.size(); ++i) {
        char c = s[i];
        if (c == '(') { inParen = true; continue; }
        if (c == ')') { inParen = false; continue; }
        if (c == '[') { inBracket = true; continue; }
        if (c == ']') { inBracket = false; continue; }
        if (!inParen && !inBracket) out.push_back(c);
    }
    return CleanGameTitle(out);
}

static void ScanEmulatorRoms(std::vector<GameEntry>& out) {
    std::vector<FenixEmulators::EmulatorProfile> emus = FenixEmulators::ScanInstalledEmulators();
    for (std::size_t i = 0; i < emus.size(); ++i) {
        const FenixEmulators::EmulatorProfile& emu = emus[i];
        if (!emu.installed || emu.resolvedXexPath.empty()) continue;
        std::vector<std::string> roms = FenixEmulators::ListRoms(emu);
        for (std::size_t r = 0; r < roms.size(); ++r) {
            GameEntry entry;
            entry.title = CleanRomFilename(roms[r]);
            if (entry.title.empty()) continue;
            entry.subtitle = emu.system + "  -  " + emu.name;
            entry.execPath = emu.resolvedXexPath;
            entry.type = GameType::Emulator;
            entry.isRomEntry = true;
            out.push_back(entry);
        }
    }
}

// Reads the 8-hex-char TitleID from an Original Xbox XBE header ("XBEH")
static std::string ReadXbeTitleId(const std::string& xbePath) {
    FILE* f = std::fopen(xbePath.c_str(), "rb");
    if (!f) return "";
    unsigned char hdr[0x120];
    if (std::fread(hdr, 1, sizeof(hdr), f) < sizeof(hdr) ||
        hdr[0] != 'X' || hdr[1] != 'B' || hdr[2] != 'E' || hdr[3] != 'H') {
        std::fclose(f);
        return "";
    }
    uint32_t baseAddr = static_cast<uint32_t>(hdr[0x104]) |
                        (static_cast<uint32_t>(hdr[0x105]) << 8) |
                        (static_cast<uint32_t>(hdr[0x106]) << 16) |
                        (static_cast<uint32_t>(hdr[0x107]) << 24);
    uint32_t certAddr = static_cast<uint32_t>(hdr[0x118]) |
                        (static_cast<uint32_t>(hdr[0x119]) << 8) |
                        (static_cast<uint32_t>(hdr[0x11A]) << 16) |
                        (static_cast<uint32_t>(hdr[0x11B]) << 24);
    std::string tid;
    if (certAddr > baseAddr && (certAddr - baseAddr) < 0x100000u) {
        uint32_t certOff = certAddr - baseAddr;
        if (std::fseek(f, static_cast<long>(certOff + 8u), SEEK_SET) == 0) {
            unsigned char tbuf[4];
            if (std::fread(tbuf, 1, 4, f) == 4) {
                uint32_t v = static_cast<uint32_t>(tbuf[0]) |
                             (static_cast<uint32_t>(tbuf[1]) << 8) |
                             (static_cast<uint32_t>(tbuf[2]) << 16) |
                             (static_cast<uint32_t>(tbuf[3]) << 24);
                if (v != 0) {
                    char hex[12];
                    F3NIX_SNPRINTF(hex, sizeof(hex), "%08X", v);
                    tid = hex;
                }
            }
        }
    }
    std::fclose(f);
    return tid;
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
                entry.execPath = xexPath;
                entry.titleId = ReadXexTitleId(xexPath);
                entry.title = CleanGameTitle(fd.cFileName, entry.titleId);
                entry.type = type;
                if (!IsSystemOrCacheTitle(entry.titleId, entry.title)) {
                    out.push_back(entry);
                }
            } else if (type == GameType::Xbox360XEX || type == GameType::XboxClassic) {
                std::string xbePath = subDir + "\\default.xbe";
                DWORD xbeAttr = GetFileAttributesA(xbePath.c_str());
                if (xbeAttr != INVALID_FILE_ATTRIBUTES && !(xbeAttr & FILE_ATTRIBUTE_DIRECTORY)) {
                    GameEntry entry;
                    entry.execPath = xbePath;
                    entry.titleId = ReadXbeTitleId(xbePath);
                    entry.title = CleanGameTitle(fd.cFileName, entry.titleId);
                    entry.subtitle = "Xbox Classico";
                    entry.type = GameType::XboxClassic;
                    if (!IsSystemOrCacheTitle(entry.titleId, entry.title)) {
                        out.push_back(entry);
                    }
                }
            }
        }
    } while (FindNextFileA(hFind, &fd));

    FindClose(hFind);
#else
    (void)rootPath; (void)type; (void)out; (void)ReadXexTitleId; (void)ReadXbeTitleId;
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
                std::string rawTitle = !pkg.displayName.empty() ? pkg.displayName : pkg.titleName;
                if (rawTitle.empty()) rawTitle = fd.cFileName;
                entry.execPath = filePath;
                entry.titleId = FenixSTFS::FormatTitleId(pkg.titleId);
                entry.title = CleanGameTitle(rawTitle, entry.titleId);
                // Distinguish GTA IV: Episodes from Liberty City (MediaID 06759F9C) from base GTA IV (both share TitleID 545407F2)
                if (entry.titleId == "545407F2" && filePath.find("06759F9C") != std::string::npos) {
                    entry.title = "GTA IV: Episodes from Liberty City";
                    entry.coverPath = "game:\\Assets\\Covers\\545407F2_EFLC.jpg";
                    entry.bgPath = "game:\\Assets\\Backdrops\\545407F2_EFLC.jpg";
                }
                entry.type = type;
                entry.embeddedIconPng = pkg.thumbnailPng;
                if (!IsSystemOrCacheTitle(entry.titleId, entry.title)) {
                    out.push_back(entry);
                }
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

    // Scan internal HDD and USB drives (GOD/XBLA Content + extracted XEX + Emulators + Apps)
    static const char* const kDrives[3] = { "Hdd1:", "Usb0:", "Usb1:" };
    for (int i = 0; i < 3; ++i) {
        std::string drv(kDrives[i]);
        ScanContentDirectory(drv + "\\Content\\0000000000000000", games);
        ScanXexDirectory(drv + "\\Games", GameType::Xbox360XEX, games);
        ScanXexDirectory(drv + "\\Jogos", GameType::Xbox360XEX, games);
        ScanXexDirectory(drv + "\\Xbox1", GameType::XboxClassic, games);
        ScanXexDirectory(drv + "\\Emuladores", GameType::Emulator, games);
        ScanXexDirectory(drv + "\\Emulators", GameType::Emulator, games);
        ScanXexDirectory(drv + "\\Apps", GameType::Homebrew, games);
    }

    ScanEmulatorRoms(games);
    std::sort(games.begin(), games.end(), CompareGamesByTitle);

    if (games.empty()) {
        GameEntry demo;
        demo.title = "No Games Found (Place games in Games/ or Content/)";
        demo.type = GameType::Xbox360XEX;
        games.push_back(demo);
    }

    return games;
}

static bool GameHasInstalledMod(const GameEntry& g) {
#ifdef _XBOX
    if (!g.titleId.empty()) {
        std::string modDir = "Hdd1:\\F3NIX\\Mods\\" + g.titleId;
        DWORD a1 = GetFileAttributesA(modDir.c_str());
        if (a1 != INVALID_FILE_ATTRIBUTES && (a1 & FILE_ATTRIBUTE_DIRECTORY)) return true;
        std::string trMarker = "Hdd1:\\F3NIX\\Translations\\" + g.titleId + "\\.f3nix_ptbr_installed";
        DWORD a2 = GetFileAttributesA(trMarker.c_str());
        if (a2 != INVALID_FILE_ATTRIBUTES && !(a2 & FILE_ATTRIBUTE_DIRECTORY)) return true;
    }
    if (!g.execPath.empty()) {
        std::size_t sl = g.execPath.find_last_of("\\/");
        if (sl != std::string::npos) {
            std::string dir = g.execPath.substr(0, sl);
            DWORD a3 = GetFileAttributesA((dir + "\\.f3nix_mod_installed").c_str());
            if (a3 != INVALID_FILE_ATTRIBUTES && !(a3 & FILE_ATTRIBUTE_DIRECTORY)) return true;
            DWORD a4 = GetFileAttributesA((dir + "\\.f3nix_ptbr_installed").c_str());
            if (a4 != INVALID_FILE_ATTRIBUTES && !(a4 & FILE_ATTRIBUTE_DIRECTORY)) return true;
        }
    }
#else
    (void)g;
#endif
    return false;
}

std::vector<int> FilterByCategory(const std::vector<GameEntry>& games, Category::Value cat) {
    std::vector<int> indices;
    for (size_t i = 0; i < games.size(); ++i) {
        bool match = false;
        switch (cat) {
            case Category::Games:
                match = (games[i].type == GameType::Xbox360GOD ||
                         games[i].type == GameType::Xbox360XBLA ||
                         games[i].type == GameType::Xbox360XEX ||
                         games[i].type == GameType::XboxClassic);
                break;
            case Category::AppsAndEmus:
                match = (games[i].type == GameType::Emulator ||
                         games[i].type == GameType::Homebrew);
                break;
            case Category::Mods:
                match = ((games[i].type == GameType::Xbox360GOD ||
                          games[i].type == GameType::Xbox360XBLA ||
                          games[i].type == GameType::Xbox360XEX ||
                          games[i].type == GameType::XboxClassic) &&
                         GameHasInstalledMod(games[i]));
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
        case Category::Mods:        return "Mods";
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
        case GameType::XboxClassic: return "XBOX";
        default:                    return "APP";
    }
}

} // namespace FenixScanner
