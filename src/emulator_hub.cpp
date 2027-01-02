#include "emulator_hub.h"
#include "launcher.h"
#include "f3nix_compat.h"

#include <algorithm>
#include <cctype>
#include <set>

namespace FenixEmulators {

static std::string ToLower(std::string s) {
    for (size_t i = 0; i < s.size(); ++i) {
        s[i] = static_cast<char>(std::tolower(static_cast<unsigned char>(s[i])));
    }
    return s;
}

static bool HasSupportedExtension(const std::string& filename, const std::vector<std::string>& exts) {
    std::string low = ToLower(filename);
    for (size_t i = 0; i < exts.size(); ++i) {
        const std::string& ext = exts[i];
        if (low.size() >= ext.size() &&
            low.compare(low.size() - ext.size(), ext.size(), ext) == 0) {
            return true;
        }
    }
    return false;
}

static EmulatorProfile MakeProfile(const char* id, const char* name, const char* sys,
                                   const char* folder, const char* romsDir, const char* extsCsv) {
    EmulatorProfile p;
    p.id = id;
    p.name = name;
    p.system = sys;
    p.folderName = folder;
    p.xexName = "default.xex";
    p.romsSubdir = romsDir;
    std::string s(extsCsv);
    size_t start = 0;
    while (start < s.size()) {
        size_t comma = s.find(',', start);
        if (comma == std::string::npos) comma = s.size();
        p.extensions.push_back(s.substr(start, comma - start));
        start = comma + 1;
    }
    return p;
}

std::vector<EmulatorProfile> GetSupportedCatalog() {
    std::vector<EmulatorProfile> list;
    list.push_back(MakeProfile("snes360",    "SNES360 Enhanced", "Super Nintendo",        "SNES360",       "Roms",  ".smc,.sfc,.fig,.swc,.zip,.7z"));
    list.push_back(MakeProfile("pcsxr360",   "PCSXR-360",        "PlayStation 1",         "PCSXR-360",     "Roms",  ".bin,.cue,.iso,.img,.pbp,.chd"));
    list.push_back(MakeProfile("retroarch",  "RetroArch 360",    "Multi-System",          "RetroArch",     "Roms",  ".zip,.7z,.nes,.smc,.sfc,.gba,.gb,.gbc,.md,.gen,.sms,.gg"));
    list.push_back(MakeProfile("fbanext",    "FBA Next 360",     "Arcade / NeoGeo / CPS", "FBANext",       "Roms",  ".zip,.7z"));
    list.push_back(MakeProfile("genesis",    "Genesis Plus GX",  "Mega Drive / Master",   "GenesisPlusGX", "Roms",  ".bin,.md,.gen,.sms,.gg,.zip,.7z"));
    list.push_back(MakeProfile("fce360",     "FCE360",           "Nintendo (NES)",        "FCE360",        "Roms",  ".nes,.zip,.7z"));
    list.push_back(MakeProfile("advanxe360", "AdvanXe360",       "Game Boy / GBA",        "AdvanXe360",    "carts", ".gb,.gbc,.gba,.zip,.7z"));
    list.push_back(MakeProfile("vba360",     "VBA360 / mGBA",    "Game Boy / GBA",        "VBA360",        "Roms",  ".gb,.gbc,.gba,.zip,.7z"));
    list.push_back(MakeProfile("mupen64",    "Mupen64-360",      "Nintendo 64",           "Mupen64-360",   "Roms",  ".z64,.n64,.v64,.zip,.7z"));
    list.push_back(MakeProfile("ppsspp",     "PPSSPP 360",       "PlayStation Portable",  "PPSSPP",        "Roms",  ".iso,.cso"));
    list.push_back(MakeProfile("scummvm",    "ScummVM 360",      "Classic Adventures",    "ScummVM",       "Games", ".zip"));
    list.push_back(MakeProfile("dosbox",     "DOSBox 360",       "MS-DOS / Retro PC",     "DOSBox",        "Games", ".exe,.com,.bat"));
    return list;
}

#ifdef _XBOX
static void ScanRomsRecursive(const std::string& dir,
                              const std::vector<std::string>& exts,
                              std::vector<std::string>& out,
                              std::set<std::string>& seenLower,
                              int depth) {
    if (dir.empty() || depth > 2) return;
    WIN32_FIND_DATAA fd;
    HANDLE hFind = FindFirstFileA((dir + "\\*").c_str(), &fd);
    if (hFind == INVALID_HANDLE_VALUE) return;

    do {
        if (fd.cFileName[0] == '.') continue;
        std::string name = fd.cFileName;
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
            std::string low = ToLower(name);
            if (low == "saves" || low == "states" || low == "cheats" || low == "bios" ||
                low == "borders" || low == "music" || low == "skins" || low == "media" ||
                low == "screenshots" || low == "system" || low == "config") {
                continue;
            }
            ScanRomsRecursive(dir + "\\" + name, exts, out, seenLower, depth + 1);
        } else {
            if (HasSupportedExtension(name, exts)) {
                std::string low = ToLower(name);
                // Skip BIOS files and raw multi-track audio/data .bin splits (launch via .cue instead!)
                if (low.find("scph") != std::string::npos ||
                    low.find("bios") != std::string::npos ||
                    low.find("track1") != std::string::npos ||
                    low.find("track2") != std::string::npos ||
                    low.find("track 1") != std::string::npos ||
                    low.find("track 2") != std::string::npos ||
                    (low.size() > 4 && low.substr(low.size() - 4) == ".bin" &&
                     (low.find("game_track") != std::string::npos || low.find("(track ") != std::string::npos))) {
                    continue;
                }
                if (seenLower.find(low) == seenLower.end()) {
                    seenLower.insert(low);
                    out.push_back(name);
                }
            }
        }
    } while (FindNextFileA(hFind, &fd));
    FindClose(hFind);
}

static std::string DirNameOfPath(const std::string& p) {
    size_t pos = p.find_last_of("\\/");
    return (pos == std::string::npos) ? "" : p.substr(0, pos);
}

static std::vector<std::string> GlobalRomAliasesForId(const std::string& id) {
    std::vector<std::string> a;
    if (id == "snes360") { a.push_back("SNES"); a.push_back("Super Nintendo"); a.push_back("SNES360"); }
    else if (id == "pcsxr360") { a.push_back("PS1"); a.push_back("PSX"); a.push_back("PlayStation"); }
    else if (id == "fbanext") { a.push_back("Arcade"); a.push_back("FBA"); a.push_back("FBANext"); a.push_back("NeoGeo"); }
    else if (id == "genesis") { a.push_back("MegaDrive"); a.push_back("Mega Drive"); a.push_back("Genesis"); a.push_back("MasterSystem"); }
    else if (id == "fce360") { a.push_back("NES"); a.push_back("Nintendo"); }
    else if (id == "advanxe360" || id == "vba360") { a.push_back("GBA"); a.push_back("GB"); a.push_back("GBC"); a.push_back("GameBoy"); }
    else if (id == "mupen64") { a.push_back("N64"); a.push_back("Nintendo64"); }
    else if (id == "ppsspp") { a.push_back("PSP"); }
    return a;
}

static bool FolderMatchesEmulator(const std::string& folderLower, const EmulatorProfile& emu) {
    std::string target = ToLower(emu.folderName);
    if (folderLower == target) return true;
    if (emu.id == "snes360"    && folderLower.find("snes") != std::string::npos) return true;
    if (emu.id == "pcsxr360"   && (folderLower.find("pcsx") != std::string::npos || folderLower.find("ps1") != std::string::npos || folderLower.find("psx") != std::string::npos)) return true;
    if (emu.id == "retroarch"  && folderLower.find("retroarch") != std::string::npos) return true;
    if (emu.id == "fbanext"    && folderLower.find("fba") != std::string::npos) return true;
    if (emu.id == "genesis"    && (folderLower.find("genesis") != std::string::npos || folderLower.find("mega") != std::string::npos)) return true;
    if (emu.id == "fce360"     && (folderLower.find("fce") != std::string::npos || folderLower == "nes")) return true;
    if (emu.id == "advanxe360" && folderLower.find("advanxe") != std::string::npos) return true;
    if (emu.id == "vba360"     && (folderLower.find("vba") != std::string::npos || folderLower.find("mgba") != std::string::npos)) return true;
    if (emu.id == "mupen64"    && (folderLower.find("mupen") != std::string::npos || folderLower.find("n64") != std::string::npos)) return true;
    if (emu.id == "ppsspp"     && folderLower.find("ppsspp") != std::string::npos) return true;
    if (emu.id == "scummvm"    && folderLower.find("scumm") != std::string::npos) return true;
    if (emu.id == "dosbox"     && folderLower.find("dosbox") != std::string::npos) return true;
    return false;
}
#endif

std::vector<std::string> ListRoms(const EmulatorProfile& emu) {
    std::vector<std::string> roms;
#ifdef _XBOX
    std::set<std::string> seenLower;
    if (!emu.resolvedRomsDir.empty()) {
        ScanRomsRecursive(emu.resolvedRomsDir, emu.extensions, roms, seenLower, 0);
    }
    std::string emuDir = DirNameOfPath(emu.resolvedXexPath);
    if (!emuDir.empty()) {
        static const char* const kSubdirs[4] = { "Roms", "carts", "Games", "ISOs" };
        for (int s = 0; s < 4; ++s) {
            std::string sub = emuDir + "\\" + kSubdirs[s];
            if (ToLower(sub) != ToLower(emu.resolvedRomsDir)) {
                ScanRomsRecursive(sub, emu.extensions, roms, seenLower, 0);
            }
        }
        // Also check ROMs placed directly in emulator root folder (depth 0 only)
        ScanRomsRecursive(emuDir, emu.extensions, roms, seenLower, 2);
    }
    // Also check global Roms folders on Hdd1 / Usb0 / Usb1 (e.g. Hdd1:\Roms\SNES\)
    std::vector<std::string> aliases = GlobalRomAliasesForId(emu.id);
    static const char* const kDrives[3] = { "Hdd1:", "Usb0:", "Usb1:" };
    for (int d = 0; d < 3; ++d) {
        for (size_t a = 0; a < aliases.size(); ++a) {
            ScanRomsRecursive(std::string(kDrives[d]) + "\\Roms\\" + aliases[a], emu.extensions, roms, seenLower, 0);
        }
    }
#else
    (void)HasSupportedExtension;
    (void)emu;
#endif

    std::sort(roms.begin(), roms.end());

    // Deduplicate .bin/.img/.iso entries whenever a matching .cue exists (prevents Bomberman/Metal Slug/Simpsons duplicates!)
    std::set<std::string> cueStems;
    for (size_t i = 0; i < roms.size(); ++i) {
        std::string low = ToLower(roms[i]);
        if (low.size() > 4 && low.substr(low.size() - 4) == ".cue") {
            cueStems.insert(low.substr(0, low.size() - 4));
        }
    }
    if (!cueStems.empty()) {
        std::vector<std::string> dedup;
        dedup.reserve(roms.size());
        for (size_t i = 0; i < roms.size(); ++i) {
            std::string low = ToLower(roms[i]);
            bool isBinLike = (low.size() > 4) &&
                (low.substr(low.size() - 4) == ".bin" || low.substr(low.size() - 4) == ".img");
            if (isBinLike && cueStems.find(low.substr(0, low.size() - 4)) != cueStems.end()) {
                continue;
            }
            dedup.push_back(roms[i]);
        }
        roms.swap(dedup);
    }
    return roms;
}

std::vector<EmulatorProfile> ScanInstalledEmulators() {
    std::vector<EmulatorProfile> catalog = GetSupportedCatalog();
#ifdef _XBOX
    static const char* const roots[6] = {
        "Hdd1:\\Emuladores\\", "Hdd1:\\Emulators\\",
        "Usb0:\\Emuladores\\", "Usb0:\\Emulators\\",
        "Usb1:\\Emuladores\\", "Usb1:\\Emulators\\"
    };
    for (size_t i = 0; i < catalog.size(); ++i) {
        EmulatorProfile& emu = catalog[i];
        // 1. Direct folder check first (fast path)
        for (int r = 0; r < 6 && !emu.installed; ++r) {
            std::string dir = std::string(roots[r]) + emu.folderName;
            std::string xex = dir + "\\" + emu.xexName;
            DWORD attr = GetFileAttributesA(xex.c_str());
            if (attr != INVALID_FILE_ATTRIBUTES && !(attr & FILE_ATTRIBUTE_DIRECTORY)) {
                emu.installed = true;
                emu.resolvedXexPath = xex;
                emu.resolvedRomsDir = dir + "\\" + emu.romsSubdir;
                emu.romCount = static_cast<int>(ListRoms(emu).size());
            }
        }
        // 2. Dynamic folder match (handles custom folder names like "SNES360 Enhanced")
        for (int r = 0; r < 6 && !emu.installed; ++r) {
            WIN32_FIND_DATAA fd;
            HANDLE hFind = FindFirstFileA((std::string(roots[r]) + "*").c_str(), &fd);
            if (hFind == INVALID_HANDLE_VALUE) continue;
            do {
                if ((fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && fd.cFileName[0] != '.') {
                    std::string fname = fd.cFileName;
                    if (FolderMatchesEmulator(ToLower(fname), emu)) {
                        std::string dir = std::string(roots[r]) + fname;
                        std::string xex = dir + "\\default.xex";
                        DWORD attr = GetFileAttributesA(xex.c_str());
                        if (attr != INVALID_FILE_ATTRIBUTES && !(attr & FILE_ATTRIBUTE_DIRECTORY)) {
                            emu.installed = true;
                            emu.resolvedXexPath = xex;
                            emu.resolvedRomsDir = dir + "\\" + emu.romsSubdir;
                            emu.romCount = static_cast<int>(ListRoms(emu).size());
                            break;
                        }
                    }
                }
            } while (FindNextFileA(hFind, &fd));
            FindClose(hFind);
        }
    }
#endif
    return catalog;
}

bool LaunchEmulator(const EmulatorProfile& emu) {
    if (!emu.installed || emu.resolvedXexPath.empty()) return false;
    return FenixLauncher::LaunchXex(emu.resolvedXexPath);
}

} // namespace FenixEmulators
