#include "emulator_hub.h"
#include "launcher.h"

#include <algorithm>
#include <cctype>

#ifdef _XBOX
#include <xtl.h>
#endif

namespace FenixEmulators {

static std::string ToLower(std::string s) {
    for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

static bool HasSupportedExtension(const std::string& filename, const std::vector<std::string>& exts) {
    std::string low = ToLower(filename);
    for (const auto& ext : exts) {
        if (low.size() >= ext.size() &&
            low.compare(low.size() - ext.size(), ext.size(), ext) == 0) {
            return true;
        }
    }
    return false;
}

std::vector<EmulatorProfile> GetSupportedCatalog() {
    return {
        { "snes360",   "SNES360 Enhanced", "Super Nintendo",       "SNES360",       "default.xex", "Roms", { ".smc", ".sfc", ".zip" }, false, "", "", 0 },
        { "pcsxr360",  "PCSXR-360",        "PlayStation 1",        "PCSXR-360",     "default.xex", "Roms", { ".bin", ".cue", ".iso", ".img", ".pbp" }, false, "", "", 0 },
        { "retroarch", "RetroArch 360",    "Multi-System",         "RetroArch",     "default.xex", "Roms", { ".zip", ".nes", ".smc", ".sfc", ".gba", ".md" }, false, "", "", 0 },
        { "fbanext",   "FBA Next 360",     "Arcade / NeoGeo / CPS","FBANext",       "default.xex", "Roms", { ".zip" }, false, "", "", 0 },
        { "genesis",   "Genesis Plus GX",  "Mega Drive / Master",  "GenesisPlusGX", "default.xex", "Roms", { ".bin", ".md", ".gen", ".sms", ".gg", ".zip" }, false, "", "", 0 },
        { "fce360",    "FCE360",           "Nintendo (NES)",       "FCE360",        "default.xex", "Roms", { ".nes", ".zip" }, false, "", "", 0 },
        { "vba360",    "VBA360 / mGBA",    "Game Boy / GBA",       "VBA360",        "default.xex", "Roms", { ".gb", ".gbc", ".gba", ".zip" }, false, "", "", 0 },
        { "mupen64",   "Mupen64-360",      "Nintendo 64",          "Mupen64-360",   "default.xex", "Roms", { ".z64", ".n64", ".v64", ".zip" }, false, "", "", 0 },
        { "ppsspp",    "PPSSPP 360",       "PlayStation Portable", "PPSSPP",        "default.xex", "Roms", { ".iso", ".cso" }, false, "", "", 0 },
        { "scummvm",   "ScummVM 360",      "Classic Adventures",   "ScummVM",       "default.xex", "Games",{ ".zip" }, false, "", "", 0 },
        { "dosbox",    "DOSBox 360",       "MS-DOS / Retro PC",    "DOSBox",        "default.xex", "Games",{ ".exe", ".com", ".bat" }, false, "", "", 0 },
    };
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
    auto catalog = GetSupportedCatalog();
#ifdef _XBOX
    const char* roots[] = { "Hdd1:\\Emuladores\\", "Usb0:\\Emuladores\\" };
    for (auto& emu : catalog) {
        for (const char* root : roots) {
            std::string dir = std::string(root) + emu.folderName;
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
