#include "store.h"
#include "download_queue.h"
#include "f3nix_compat.h"
#include "file_manager.h"

#include <cstdio>
#include <cstdlib>

namespace FenixStore {

static void CreateFoldersRecursive(const std::string& path) {
    if (path.empty()) return;
    std::string cur;
    for (std::size_t i = 0; i < path.size(); ++i) {
        char c = path[i];
        cur.push_back(c);
        if (c == '\\' || c == '/') {
            if (cur.size() > 3) {
                FenixFileManager::CreateFolder(cur.substr(0, cur.size() - 1));
            }
        }
    }
    FenixFileManager::CreateFolder(path);
}

std::string FormatSizeBytes(uint64_t bytes) {
    char buf[48];
    if (bytes == 0) return "";
    if (bytes >= 1073741824ULL) {
        double gb = static_cast<double>(bytes) / 1073741824.0;
        F3NIX_SNPRINTF(buf, sizeof(buf), "%.2f GB", gb);
    } else if (bytes >= 1048576ULL) {
        double mb = static_cast<double>(bytes) / 1048576.0;
        F3NIX_SNPRINTF(buf, sizeof(buf), "%.1f MB", mb);
    } else if (bytes >= 1024ULL) {
        double kb = static_cast<double>(bytes) / 1024.0;
        F3NIX_SNPRINTF(buf, sizeof(buf), "%.0f KB", kb);
    } else {
        F3NIX_SNPRINTF(buf, sizeof(buf), "%u B", static_cast<unsigned>(bytes));
    }
    return std::string(buf);
}

std::string ResolvePackageLaunchXex(const StorePackage& pkg) {
    if (pkg.installDir.empty()) return "";
    if (pkg.fileName.empty() || pkg.fileName == "*") {
        return pkg.installDir + "\\default.xex";
    }
    return pkg.installDir + "\\" + pkg.fileName;
}

bool EnsureStoreArtwork(const FenixCloud::CloudConfig& cfg, const StorePackage& pkg) {
    if (!cfg.enabled || cfg.host.empty() || pkg.id.empty()) return false;
#ifdef _XBOX
    std::string localDir = "game:\\Assets\\store";
    CreateFoldersRecursive(localDir);
    std::string localPath = localDir + "\\" + pkg.id + ".jpg";
    DWORD attr = GetFileAttributesA(localPath.c_str());
    if (attr != INVALID_FILE_ATTRIBUTES && !(attr & FILE_ATTRIBUTE_DIRECTORY)) {
        return true;
    }
    FenixCloud::Client client(cfg);
    if (client.DownloadFile("/Backdrops/" + pkg.id + ".jpg", localPath)) return true;
    if (client.DownloadFile("/Covers/" + pkg.id + ".jpg", localPath)) return true;
#else
    (void)cfg; (void)pkg;
#endif
    return false;
}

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
    if (parts.size() >= 9 && !parts[8].empty()) {
        uint64_t val = 0;
        for (std::size_t k = 0; k < parts[8].size(); ++k) {
            char c = parts[8][k];
            if (c >= '0' && c <= '9') {
                val = val * 10ULL + static_cast<uint64_t>(c - '0');
            }
        }
        out.sizeBytes = val;
        out.sizeLabel = FormatSizeBytes(out.sizeBytes);
    }
    return true;
}

std::vector<StorePackage> GetCatalog() {
    std::vector<StorePackage> list;
    list.push_back(MakePkg("doom360",   "DOOM 360 (PrBoom)",     "Homebrew",     "/Store/Homebrew/doom360.xex",   "Hdd1:\\Games\\DOOM360",       "default.xex"));
    list.push_back(MakePkg("quake360",  "Quake 360",             "Homebrew",     "/Store/Homebrew/quake360.xex",  "Hdd1:\\Games\\Quake360",      "default.xex"));
    list.push_back(MakePkg("smw360",    "Super Mario War",       "Homebrew",     "/Store/Homebrew/smw360.xex",    "Hdd1:\\Games\\SuperMarioWar", "default.xex"));
    list.push_back(MakePkg("cavestory", "Cave Story (NXEngine)", "Homebrew",     "/Store/Homebrew/cavestory.xex", "Hdd1:\\Games\\CaveStory",     "default.xex"));
    list.push_back(MakePkg("openbor",   "OpenBOR 360",           "Homebrew",     "/Store/Homebrew/openbor.xex",   "Hdd1:\\Games\\OpenBOR",       "default.xex"));
    list.push_back(MakePkg("game2048",  "2048 Xbox 360",         "Homebrew",     "/Store/Homebrew/2048.xex",      "Hdd1:\\Games\\2048",          "default.xex"));
    list.push_back(MakePkg("xexmenu",   "XeXMenu 1.2",           "Utility",      "/Store/xexmenu.xex",            "Hdd1:\\Apps\\XeXMenu",        "default.xex"));
    list.push_back(MakePkg("dashlaunch","Dashlaunch Installer",  "Utility",      "/Store/dashlaunch.xex",         "Hdd1:\\Apps\\Dashlaunch",     "default.xex"));
    list.push_back(MakePkg("orbita",    "Orbita (v1.3.78)",      "InstalledApp", "/Store/orbita.xex",             "Usb0:\\Apps\\orbita",         "default.xex"));
    list.push_back(MakePkg("snes360",   "SNES360 Enhanced",      "InstalledApp", "/Store/snes360.xex",            "Usb0:\\Emuladores\\SNES360",  "default.xex"));
    return list;
}

static std::vector<StorePackage> ParseCatalogPayload(const std::string& payload) {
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
    return list;
}

std::vector<StorePackage> LoadCachedCatalog() {
#ifdef _XBOX
    FILE* f = std::fopen("game:\\Cache\\store_catalog.txt", "rb");
    if (f) {
        std::fseek(f, 0, SEEK_END);
        long sz = std::ftell(f);
        std::fseek(f, 0, SEEK_SET);
        if (sz > 0 && sz < 2 * 1024 * 1024) {
            std::string payload(static_cast<std::size_t>(sz), '\0');
            std::size_t rd = std::fread(&payload[0], 1, static_cast<std::size_t>(sz), f);
            std::fclose(f);
            payload.resize(rd);
            std::vector<StorePackage> cached = ParseCatalogPayload(payload);
            if (!cached.empty()) return cached;
        } else {
            std::fclose(f);
        }
    }
#endif
    return GetCatalog();
}

std::vector<StorePackage> FetchCatalog(const FenixCloud::CloudConfig& cfg) {
    if (!cfg.enabled || cfg.host.empty()) return LoadCachedCatalog();
    FenixCloud::Client client(cfg);
    std::string payload;
    if (!client.FetchText("/api/store/catalog", payload) || payload.empty()) {
        return LoadCachedCatalog();
    }

    std::vector<StorePackage> list = ParseCatalogPayload(payload);
    if (!list.empty()) {
#ifdef _XBOX
        CreateFoldersRecursive("game:\\Cache");
        FILE* out = std::fopen("game:\\Cache\\store_catalog.txt", "wb");
        if (out) {
            std::fwrite(payload.data(), 1, payload.size(), out);
            std::fclose(out);
        }
#endif
        return list;
    }
    return LoadCachedCatalog();
}

struct MultiFileCbCtx {
    FenixCloud::ProgressCallback outer;
    int fileIdx;
    int totalFiles;
};

static MultiFileCbCtx* g_multiCbCtx = NULL;

static void MultiFileProgressBridge(float fileProgress01, uint64_t done, uint64_t total) {
    if (!g_multiCbCtx || !g_multiCbCtx->outer || g_multiCbCtx->totalFiles <= 0) return;
    float p = (static_cast<float>(g_multiCbCtx->fileIdx) + fileProgress01) /
              static_cast<float>(g_multiCbCtx->totalFiles);
    if (p < 0.0f) p = 0.0f;
    if (p > 1.0f) p = 1.0f;
    g_multiCbCtx->outer(p, done, total);
}

bool InstallPackage(const FenixCloud::CloudConfig& cfg, const StorePackage& pkg,
                    FenixCloud::ProgressCallback cb) {
    if (!cfg.enabled || cfg.host.empty()) return false;
    FenixCloud::Client client(cfg);
    if (!client.Ping()) return false;

    bool isPackDir = (pkg.fileName == "*" ||
                      (!pkg.remotePath.empty() && f3nix_str_back(pkg.remotePath) == '/'));
    if (!isPackDir) {
        CreateFoldersRecursive(pkg.installDir);
        std::string localDst = pkg.installDir + "\\" + pkg.fileName;
        return client.DownloadFile(pkg.remotePath, localDst, cb);
    }

    std::string listBody;
    if (!client.FetchText("/api/store/files?path=" + pkg.remotePath, listBody) || listBody.empty()) {
        return false;
    }

    std::vector<std::string> relFiles;
    std::size_t start = 0;
    while (start < listBody.size()) {
        std::size_t end = listBody.find('\n', start);
        if (end == std::string::npos) end = listBody.size();
        std::string rel = listBody.substr(start, end - start);
        if (!rel.empty() && f3nix_str_back(rel) == '\r') f3nix_str_pop_back(rel);
        if (!rel.empty()) relFiles.push_back(rel);
        start = end + 1;
    }
    if (relFiles.empty()) return false;

    std::string remoteBase = pkg.remotePath;
    while (!remoteBase.empty() && f3nix_str_back(remoteBase) == '/') {
        f3nix_str_pop_back(remoteBase);
    }

    CreateFoldersRecursive(pkg.installDir);
    MultiFileCbCtx ctx;
    ctx.outer = cb;
    ctx.totalFiles = static_cast<int>(relFiles.size());
    g_multiCbCtx = &ctx;

    int okCount = 0;
    for (std::size_t i = 0; i < relFiles.size(); ++i) {
        ctx.fileIdx = static_cast<int>(i);
        std::string winRel = relFiles[i];
        for (std::size_t k = 0; k < winRel.size(); ++k) {
            if (winRel[k] == '/') winRel[k] = '\\';
        }
        std::string remoteFile = remoteBase + "/" + relFiles[i];
        std::string localDst = pkg.installDir + "\\" + winRel;
        std::string parentDir = DirNameOf(localDst);
        if (!parentDir.empty()) CreateFoldersRecursive(parentDir);

        if (client.DownloadFile(remoteFile, localDst, cb ? MultiFileProgressBridge : 0)) {
            okCount++;
        } else {
            g_multiCbCtx = NULL;
            return false;
        }
    }
    g_multiCbCtx = NULL;
    return okCount > 0;
}

bool InstallTranslationPackage(const FenixCloud::CloudConfig& cfg,
                               const StorePackage& pkg,
                               const std::vector<FenixScanner::GameEntry>& games,
                               FenixCloud::ProgressCallback cb,
                               std::string& outStatus) {
    if (!cfg.enabled || cfg.host.empty()) {
        outStatus = "F3NIX Cloud desativado (verifique fenix.ini).";
        return false;
    }
    std::string targetUpper = ToUpperAscii(pkg.targetTitleId);
    if (targetUpper.empty()) {
        outStatus = "TitleID invalido para traducao.";
        return false;
    }

    // Verify player owns this title (GOD, XBLA, XEX, or Xbox Classic)
    bool owned = false;
    std::string xexGameDir;
    for (std::size_t i = 0; i < games.size(); ++i) {
        if (ToUpperAscii(games[i].titleId) == targetUpper) {
            owned = true;
            if (games[i].type == FenixScanner::GameType::Xbox360XEX && !games[i].execPath.empty()) {
                xexGameDir = DirNameOf(games[i].execPath);
            }
            break;
        }
    }
    if (!owned) {
        outStatus = "Jogo nao encontrado no HD/USB (TitleID " + targetUpper + ").";
        return false;
    }

    FenixCloud::Client client(cfg);
    if (!client.Ping()) {
        outStatus = "Sem conexao com a F3NIX Store na VPS.";
        return false;
    }

    std::string listBody;
    if (!client.FetchText("/api/store/files?path=" + pkg.remotePath, listBody) || listBody.empty()) {
        outStatus = "Traducao ainda nao disponivel na VPS: " + pkg.name;
        return false;
    }

    std::vector<std::string> relFiles;
    std::size_t start = 0;
    while (start < listBody.size()) {
        std::size_t end = listBody.find('\n', start);
        if (end == std::string::npos) end = listBody.size();
        std::string rel = listBody.substr(start, end - start);
        if (!rel.empty() && f3nix_str_back(rel) == '\r') f3nix_str_pop_back(rel);
        if (!rel.empty()) relFiles.push_back(rel);
        start = end + 1;
    }
    if (relFiles.empty()) {
        outStatus = "Pacote de traducao vazio.";
        return false;
    }

    std::string remoteBase = pkg.remotePath;
    while (!remoteBase.empty() && f3nix_str_back(remoteBase) == '/') {
        f3nix_str_pop_back(remoteBase);
    }

    // Universal VFS overlay directory (works for GOD, XEX, XBLA, and Disc via f3nix_vfs.xex!)
    bool isMod = (pkg.category == "Mod");
    std::string vfsRoot = std::string(isMod ? "Hdd1:\\F3NIX\\Mods\\" : "Hdd1:\\F3NIX\\Translations\\") + targetUpper;
    CreateFoldersRecursive(vfsRoot);

    MultiFileCbCtx ctx;
    ctx.outer = cb;
    ctx.totalFiles = static_cast<int>(relFiles.size());
    g_multiCbCtx = &ctx;

    int okCount = 0;
    for (std::size_t i = 0; i < relFiles.size(); ++i) {
        ctx.fileIdx = static_cast<int>(i);
        std::string winRel = relFiles[i];
        for (std::size_t k = 0; k < winRel.size(); ++k) {
            if (winRel[k] == '/') winRel[k] = '\\';
        }
        std::string vfsDst = vfsRoot + "\\" + winRel;
        std::string vfsParent = DirNameOf(vfsDst);
        if (!vfsParent.empty()) CreateFoldersRecursive(vfsParent);

        std::string remoteFile = remoteBase + "/" + relFiles[i];
        if (!client.DownloadFile(remoteFile, vfsDst, cb ? MultiFileProgressBridge : 0)) {
            g_multiCbCtx = NULL;
            outStatus = "Erro ao baixar arquivo de traducao (" + relFiles[i] + ").";
            return false;
        }

#ifdef _XBOX
        // For extracted XEX games, also mirror into game folder with automatic backup
        if (!xexGameDir.empty()) {
            std::string localDst = xexGameDir + "\\" + winRel;
            std::string localParent = DirNameOf(localDst);
            if (!localParent.empty()) CreateFoldersRecursive(localParent);
            DWORD dstAttr = GetFileAttributesA(localDst.c_str());
            if (dstAttr != INVALID_FILE_ATTRIBUTES && !(dstAttr & FILE_ATTRIBUTE_DIRECTORY)) {
                std::string bakDst = xexGameDir + "\\.f3nix_backup\\" + winRel;
                std::string bakParent = DirNameOf(bakDst);
                if (!bakParent.empty()) CreateFoldersRecursive(bakParent);
                if (GetFileAttributesA(bakDst.c_str()) == INVALID_FILE_ATTRIBUTES) {
                    CopyFileA(localDst.c_str(), bakDst.c_str(), TRUE);
                }
            }
            CopyFileA(vfsDst.c_str(), localDst.c_str(), FALSE);
        }
#endif
        okCount++;
    }
    g_multiCbCtx = NULL;

    // Write universal installed marker
    std::string marker = vfsRoot + (isMod ? "\\.f3nix_mod_installed" : "\\.f3nix_ptbr_installed");
    FILE* mf = std::fopen(marker.c_str(), "w");
    if (mf) {
        std::fprintf(mf, "id=%s\ntitleId=%s\nmode=universal_vfs\n", pkg.id.c_str(), targetUpper.c_str());
        std::fclose(mf);
    }
    outStatus = pkg.name + (isMod ? " instalado na aba Mods (" : " instalada em ") + vfsRoot + ").";
    return okCount > 0;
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
        outStatus = "Em breve no servidor: " + pkg.name;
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
