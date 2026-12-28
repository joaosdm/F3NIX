#include "store.h"
#include "download_queue.h"
#include "f3nix_compat.h"
#include "file_manager.h"

#include <cstdio>

namespace FenixStore {

static std::string ToUpperAscii(const std::string& s) {
    std::string out = s;
    for (std::size_t i = 0; i < out.size(); ++i) {
        if (out[i] >= 'a' && out[i] <= 'z') out[i] = static_cast<char>(out[i] - 'a' + 'A');
    }
    return out;
}

static std::string DirNameOf(const std::string& path) {
    std::size_t pos = path.find_last_of("\\/");
    if (pos == std::string::npos) return "";
    return path.substr(0, pos);
}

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
    if (parts.size() >= 7) out.targetTitleId = ToUpperAscii(parts[6]);
    if (parts.size() >= 8) out.description = parts[7];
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

int QueueInstallPackage(const FenixCloud::CloudConfig& cfg,
                        const StorePackage& pkg,
                        const std::vector<FenixScanner::GameEntry>& games,
                        std::string& outStatus) {
    if (!cfg.enabled || cfg.host.empty()) {
        outStatus = "Cloud Bridge disabled (check fenix.ini)";
        return 0;
    }

    std::string baseDir = pkg.installDir;
    bool isAbsolute = (baseDir.find(':') != std::string::npos);
    if (!pkg.targetTitleId.empty() && !isAbsolute) {
        std::string targetUpper = ToUpperAscii(pkg.targetTitleId);
        std::string gameDir;
        for (std::size_t i = 0; i < games.size(); ++i) {
            if (ToUpperAscii(games[i].titleId) == targetUpper && !games[i].execPath.empty()) {
                gameDir = DirNameOf(games[i].execPath);
                break;
            }
        }
        if (gameDir.empty()) {
            outStatus = "Game not found on HDD/USB (TitleID " + targetUpper + ")";
            return 0;
        }
        if (baseDir.empty() || baseDir == ".") {
            baseDir = gameDir;
        } else {
            for (std::size_t i = 0; i < baseDir.size(); ++i) {
                if (baseDir[i] == '/') baseDir[i] = '\\';
            }
            while (!baseDir.empty() && baseDir[0] == '\\') baseDir.erase(0, 1);
            baseDir = gameDir + "\\" + baseDir;
        }
    }

    if (baseDir.empty()) {
        outStatus = "Invalid install directory";
        return 0;
    }

    bool isPackDir = (pkg.fileName == "*" ||
                      (!pkg.remotePath.empty() && f3nix_str_back(pkg.remotePath) == '/'));
    if (!isPackDir) {
        std::string localDst = baseDir + "\\" + pkg.fileName;
        FenixDownloadQueue::Enqueue(cfg, pkg.remotePath, localDst, pkg.name);
        outStatus = "Queued: " + pkg.name;
        return 1;
    }

    FenixCloud::Client client(cfg);
    std::string listBody;
    if (!client.FetchText("/api/store/files?path=" + pkg.remotePath, listBody) || listBody.empty()) {
        outStatus = "Failed to fetch pack file list";
        return 0;
    }

    std::string remoteBase = pkg.remotePath;
    while (!remoteBase.empty() && f3nix_str_back(remoteBase) == '/') {
        f3nix_str_pop_back(remoteBase);
    }

    int queued = 0;
    std::size_t start = 0;
    while (start < listBody.size()) {
        std::size_t end = listBody.find('\n', start);
        if (end == std::string::npos) end = listBody.size();
        std::string rel = listBody.substr(start, end - start);
        if (!rel.empty() && f3nix_str_back(rel) == '\r') f3nix_str_pop_back(rel);
        if (!rel.empty()) {
            std::string winRel = rel;
            for (std::size_t i = 0; i < winRel.size(); ++i) {
                if (winRel[i] == '/') winRel[i] = '\\';
            }
            std::string remoteFile = remoteBase + "/" + rel;
            std::string localDst = baseDir + "\\" + winRel;
            FenixDownloadQueue::Enqueue(cfg, remoteFile, localDst, pkg.name);
            queued++;
        }
        start = end + 1;
    }

    if (queued > 0) {
        char buf[128];
        F3NIX_SNPRINTF(buf, sizeof(buf), "Queued %d files: %s (auto-backup)", queued, pkg.name.c_str());
        outStatus = buf;
    } else {
        outStatus = "Empty package";
    }
    return queued;
}

} // namespace FenixStore
