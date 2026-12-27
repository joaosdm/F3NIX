#include "emulator_hub.h"
#include "launcher.h"
#include "f3nix_compat.h"

#include <algorithm>
#include <cctype>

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
    list.push_back(MakeProfile("snes360",   "SNES360 Enhanced", "Super Nintendo",        "SNES360",       "Roms",  ".smc,.sfc,.zip"));
    list.push_back(MakeProfile("pcsxr360",  "PCSXR-360",        "PlayStation 1",         "PCSXR-360",     "Roms",  ".bin,.cue,.iso,.img,.pbp"));
    list.push_back(MakeProfile("retroarch", "RetroArch 360",    "Multi-System",          "RetroArch",     "Roms",  ".zip,.nes,.smc,.sfc,.gba,.md"));
    list.push_back(MakeProfile("fbanext",   "FBA Next 360",     "Arcade / NeoGeo / CPS", "FBANext",       "Roms",  ".zip"));
    list.push_back(MakeProfile("genesis",   "Genesis Plus GX",  "Mega Drive / Master",   "GenesisPlusGX", "Roms",  ".bin,.md,.gen,.sms,.gg,.zip"));
    list.push_back(MakeProfile("fce360",    "FCE360",           "Nintendo (NES)",        "FCE360",        "Roms",  ".nes,.zip"));
    list.push_back(MakeProfile("vba360",    "VBA360 / mGBA",    "Game Boy / GBA",        "VBA360",        "Roms",  ".gb,.gbc,.gba,.zip"));
    list.push_back(MakeProfile("mupen64",   "Mupen64-360",      "Nintendo 64",           "Mupen64-360",   "Roms",  ".z64,.n64,.v64,.zip"));
    list.push_back(MakeProfile("ppsspp",    "PPSSPP 360",       "PlayStation Portable",  "PPSSPP",        "Roms",  ".iso,.cso"));
    list.push_back(MakeProfile("scummvm",   "ScummVM 360",      "Classic Adventures",    "ScummVM",       "Games", ".zip"));
    list.push_back(MakeProfile("dosbox",    "DOSBox 360",       "MS-DOS / Retro PC",     "DOSBox",        "Games", ".exe,.com,.bat"));
    return list;
}

std::vector<std::string> ListRoms(const EmulatorProfile& emu) {
    std::vector<std::string> roms;
    if (emu.resolvedRomsDir.empty()) return roms;

#ifdef _XBOX
    WIN32_FIND_DATAA fd;
    HANDLE hFind = FindFirstFileA((emu.resolvedRomsDir + "\\*").c_str(), &fd);
    if (hFind == INVALID_HANDLE_VALUE) return roms;

    do {
        if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) {
            std::string name = fd.cFileName;
            if (HasSupportedExtension(name, emu.extensions)) {
                roms.push_back(name);
            }
        }
    } while (FindNextFileA(hFind, &fd));
    FindClose(hFind);
#else
    (void)HasSupportedExtension;
#endif

    std::sort(roms.begin(), roms.end());
    return roms;
}

std::vector<EmulatorProfile> ScanInstalledEmulators() {
    std::vector<EmulatorProfile> catalog = GetSupportedCatalog();
#ifdef _XBOX
    const char* roots[2] = { "Hdd1:\\Emuladores\\", "Usb0:\\Emuladores\\" };
    for (size_t i = 0; i < catalog.size(); ++i) {
        EmulatorProfile& emu = catalog[i];
        for (int r = 0; r < 2; ++r) {
            std::string dir = std::string(roots[r]) + emu.folderName;
            std::string xex = dir + "\\" + emu.xexName;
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
#endif
    return catalog;
}

bool LaunchEmulator(const EmulatorProfile& emu) {
    if (!emu.installed || emu.resolvedXexPath.empty()) return false;
    return FenixLauncher::LaunchXex(emu.resolvedXexPath);
}

} // namespace FenixEmulators
