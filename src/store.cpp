#include "store.h"
#include "f3nix_compat.h"
#include "file_manager.h"

namespace FenixStore {

static StorePackage MakePkg(const char* id, const char* name, const char* cat,
                            const char* remote, const char* dir, const char* file) {
    StorePackage p;
    p.id = id;
    p.name = name;
    p.category = cat;
    p.remotePath = remote;
    p.installDir = dir;
    p.fileName = file;
    return p;
}

static bool ParseCatalogLine(const std::string& line, StorePackage& out) {
    std::vector<std::string> parts;
    std::size_t start = 0;
    while (start <= line.size()) {
        std::size_t bar = line.find('|', start);
        if (bar == std::string::npos) {
            parts.push_back(line.substr(start));
            break;
        }
        parts.push_back(line.substr(start, bar - start));
        start = bar + 1;
    }
    if (parts.size() < 6 || parts[0].empty() || parts[3].empty()) return false;
    out.id = parts[0];
    out.name = parts[1];
    out.category = parts[2];
    out.remotePath = parts[3];
    out.installDir = parts[4];
    out.fileName = parts[5];
    return true;
}

std::vector<StorePackage> GetCatalog() {
    std::vector<StorePackage> list;
    list.push_back(MakePkg("snes360", "SNES360 Enhanced", "Emulator", "/Store/snes360.xex", "Hdd1:\\Emuladores\\SNES360", "default.xex"));
    list.push_back(MakePkg("pcsxr360", "PCSXR-360 (PS1)", "Emulator", "/Store/pcsxr360.xex", "Hdd1:\\Emuladores\\PCSXR-360", "default.xex"));
    list.push_back(MakePkg("retroarch", "RetroArch 360", "Emulator", "/Store/retroarch.xex", "Hdd1:\\Emuladores\\RetroArch", "default.xex"));
    list.push_back(MakePkg("fbanext", "FBA Next (Arcade)", "Emulator", "/Store/fbanext.xex", "Hdd1:\\Emuladores\\FBANext", "default.xex"));
    list.push_back(MakePkg("mupen64", "Mupen64-360 (N64)", "Emulator", "/Store/mupen64.xex", "Hdd1:\\Emuladores\\Mupen64-360", "default.xex"));
    list.push_back(MakePkg("genplus", "Genesis Plus GX", "Emulator", "/Store/genplus.xex", "Hdd1:\\Emuladores\\GenesisPlusGX", "default.xex"));
    list.push_back(MakePkg("fce360", "FCE360 (NES)", "Emulator", "/Store/fce360.xex", "Hdd1:\\Emuladores\\FCE360", "default.xex"));
    list.push_back(MakePkg("vba360", "VBA360 / mGBA", "Emulator", "/Store/vba360.xex", "Hdd1:\\Emuladores\\VBA360", "default.xex"));
    list.push_back(MakePkg("xexmenu", "XeXMenu 1.2", "Utility", "/Store/xexmenu.xex", "Hdd1:\\Apps\\XeXMenu", "default.xex"));
    list.push_back(MakePkg("dashlaunch", "Dashlaunch Installer", "Utility", "/Store/dashlaunch.xex", "Hdd1:\\Apps\\Dashlaunch", "default.xex"));
    return list;
}

std::vector<StorePackage> FetchCatalog(const FenixCloud::CloudConfig& cfg) {
    if (!cfg.enabled || cfg.host.empty()) return GetCatalog();
    FenixCloud::Client client(cfg);
    std::string payload;
    if (!client.FetchText("/api/store/catalog", payload) || payload.empty()) {
        return GetCatalog();
    }

    std::vector<StorePackage> list;
    std::size_t start = 0;
    while (start < payload.size()) {
        std::size_t end = payload.find('\n', start);
        if (end == std::string::npos) end = payload.size();
        std::string line = payload.substr(start, end - start);
        if (!line.empty() && f3nix_str_back(line) == '\r') f3nix_str_pop_back(line);
        StorePackage pkg;
        if (ParseCatalogLine(line, pkg)) {
            list.push_back(pkg);
        }
        start = end + 1;
    }
    return list.empty() ? GetCatalog() : list;
}

bool InstallPackage(const FenixCloud::CloudConfig& cfg, const StorePackage& pkg,
                    FenixCloud::ProgressCallback cb) {
    if (!cfg.enabled || cfg.host.empty()) return false;
    FenixCloud::Client client(cfg);
    if (!client.Ping()) return false;

    FenixFileManager::CreateFolder(pkg.installDir);
    std::string localDst = pkg.installDir + "\\" + pkg.fileName;
    return client.DownloadFile(pkg.remotePath, localDst, cb);
}

} // namespace FenixStore
