#include "achievements.h"
#include "app_manager.h"
#include "cloud_client.h"
#include "cloud_play.h"
#include "cloud_saves.h"
#include "config.h"
#include "cover_scraper.h"
#include "download_queue.h"
#include "emulator_hub.h"
#include "f3nix_compat.h"
#include "file_manager.h"
#include "ftp_server.h"
#include "i18n.h"
#include "launch_ini.h"
#include "launcher.h"
#include "library_cache.h"
#include "orbita_integration.h"
#include "playtime.h"
#include "scanner.h"
#include "smc.h"
#include "store.h"
#include "stream_play.h"
#include "system_link.h"
#include "theme_nextgen.h"
#include "tv_audio.h"
#include "ui_renderer.h"
#include "updater.h"
#include "user_profile.h"
#include "web_api.h"

#ifdef _XBOX
#include <winsockx.h>
#endif

static const int kVisibleListRows = 10;

static bool IsNativePtBrTitleId(const std::string& tid) {
    static const char* const kNativePtBr[] = {
        "545408A7", // GTA V
        "5454086B", // Max Payne 3
        "4D5309C9", // Forza Horizon
        "4D5308AB", // Gears of War 3
        "4D530919", // Halo 4
        "555308AE", // Assassin's Creed III
        "555308C2", // Assassin's Creed IV: Black Flag
        "555308CE", // Assassin's Creed Rogue
        "5553088C", // Watch Dogs
        "5553088B", // Far Cry 3
        "555308CA", // Far Cry 4
        "53510802", // Tomb Raider (2013)
        NULL
    };
    for (int i = 0; kNativePtBr[i] != NULL; ++i) {
        if (tid == kNativePtBr[i]) return true;
    }
    return false;
}

static bool HasNativeOrInstalledPortuguese(const std::vector<FenixScanner::GameEntry>& games,
                                           const std::string& targetTid) {
    if (targetTid.empty()) return false;
    if (IsNativePtBrTitleId(targetTid)) return true;
#ifdef _XBOX
    {
        std::string vfsMarker = "Hdd1:\\F3NIX\\Translations\\" + targetTid + "\\.f3nix_ptbr_installed";
        DWORD vAttr = GetFileAttributesA(vfsMarker.c_str());
        if (vAttr != INVALID_FILE_ATTRIBUTES && !(vAttr & FILE_ATTRIBUTE_DIRECTORY)) {
            return true;
        }
    }
#endif
    for (std::size_t i = 0; i < games.size(); ++i) {
        if (games[i].titleId != targetTid) continue;
        // Check if path/title already explicitly indicates PT-BR
        std::string upper = games[i].execPath + " " + games[i].title;
        for (std::size_t k = 0; k < upper.size(); ++k) {
            if (upper[k] >= 'a' && upper[k] <= 'z') upper[k] = static_cast<char>(upper[k] - 'a' + 'A');
        }
        if (upper.find("PTBR") != std::string::npos ||
            upper.find("PT-BR") != std::string::npos ||
            upper.find("PORTUGUES") != std::string::npos) {
            return true;
        }
#ifdef _XBOX
        std::size_t slash = games[i].execPath.find_last_of("\\/");
        if (slash != std::string::npos) {
            std::string marker = games[i].execPath.substr(0, slash) + "\\.f3nix_ptbr_installed";
            DWORD attr = GetFileAttributesA(marker.c_str());
            if (attr != INVALID_FILE_ATTRIBUTES && !(attr & FILE_ATTRIBUTE_DIRECTORY)) {
                return true;
            }
        }
#endif
    }
    return false;
}

static bool UserOwnsTitleId(const std::vector<FenixScanner::GameEntry>& games, const std::string& targetTid) {
    if (targetTid.empty()) return true;
    for (std::size_t i = 0; i < games.size(); ++i) {
        if (games[i].titleId == targetTid) return true;
    }
    return false;
}

static bool IsStorePkgInstalled(const FenixStore::StorePackage& p) {
#ifdef _XBOX
    if (p.installDir.empty()) return false;
    std::string xex = FenixStore::ResolvePackageLaunchXex(p);
    if (!xex.empty()) {
        DWORD xattr = GetFileAttributesA(xex.c_str());
        if (xattr != INVALID_FILE_ATTRIBUTES && !(xattr & FILE_ATTRIBUTE_DIRECTORY)) return true;
    }
    DWORD attr = GetFileAttributesA(p.installDir.c_str());
    return (attr != INVALID_FILE_ATTRIBUTES && (attr & FILE_ATTRIBUTE_DIRECTORY));
#else
    (void)p;
    return false;
#endif
}

static void BuildStoreRows(FenixUI::StoreScreenState& ss, const std::vector<FenixScanner::GameEntry>& games) {
    ss.rows.clear();
    FenixUI::StoreRow rowHomebrew;     rowHomebrew.title     = "Jogos Xbox 360 Gratuitos";
    FenixUI::StoreRow rowRetro;        rowRetro.title        = "Jogos Retro (Emuladores)";
    FenixUI::StoreRow rowTranslations; rowTranslations.title = "Traducoes PT-BR para Seus Jogos";
    FenixUI::StoreRow rowMods;         rowMods.title         = "Mods para Seus Jogos";
    FenixUI::StoreRow rowUtilities;    rowUtilities.title    = "Utilitarios & Streaming";
    FenixUI::StoreRow rowInstalled;    rowInstalled.title    = "Emuladores & Apps Instalados";

    for (std::size_t i = 0; i < ss.allPackages.size(); ++i) {
        const FenixStore::StorePackage& p = ss.allPackages[i];
        bool alreadyInstalled = IsStorePkgInstalled(p);
        if (p.category == "InstalledApp" || p.category == "Emulator" || alreadyInstalled) {
            rowInstalled.items.push_back(p);
        } else if (p.category == "Homebrew") {
            rowHomebrew.items.push_back(p);
        } else if (p.category == "EmulatorRom") {
            rowRetro.items.push_back(p);
        } else if (p.category == "Translation") {
            if (UserOwnsTitleId(games, p.targetTitleId) &&
                !HasNativeOrInstalledPortuguese(games, p.targetTitleId)) {
                rowTranslations.items.push_back(p);
            }
        } else if (p.category == "Mod") {
            if (UserOwnsTitleId(games, p.targetTitleId)) {
                rowMods.items.push_back(p);
            }
        } else if (p.category == "Utility") {
            rowUtilities.items.push_back(p);
        }
    }

    if (!rowHomebrew.items.empty())     ss.rows.push_back(rowHomebrew);
    if (!rowRetro.items.empty())        ss.rows.push_back(rowRetro);
    if (!rowTranslations.items.empty()) ss.rows.push_back(rowTranslations);
    if (!rowMods.items.empty())         ss.rows.push_back(rowMods);
    if (!rowUtilities.items.empty())    ss.rows.push_back(rowUtilities);
    if (!rowInstalled.items.empty())    ss.rows.push_back(rowInstalled);

    if (ss.selectedRow >= static_cast<int>(ss.rows.size())) ss.selectedRow = 0;
    if (ss.scrollRow > ss.selectedRow) ss.scrollRow = ss.selectedRow;
}

static void RefreshFenixTVFilter(FenixUI::FenixTVState& tv) {
    tv.filteredIndices.clear();
    if (tv.activeCategoryIndex < 0 || tv.activeCategoryIndex >= static_cast<int>(tv.categories.size())) {
        tv.activeCategoryIndex = 0;
    }
    const std::string& activeCat = tv.categories.empty() ? std::string("Todos") : tv.categories[tv.activeCategoryIndex];
    for (std::size_t i = 0; i < tv.allChannels.size(); ++i) {
        if (tv.activeCategoryIndex == 0 || tv.allChannels[i].category == activeCat) {
            tv.filteredIndices.push_back(static_cast<int>(i));
        }
    }
    tv.selectedIndex = 0;
    tv.scrollOffset = 0;
}

static FenixCloud::CloudConfig BuildCloudConfig(const FenixConfig::Settings& s);

static void ParseFenixTVPayload(const std::string& payload,
                                std::vector<FenixUI::FenixTVChannel>& outChannels,
                                std::vector<std::string>& outCategories) {
    outChannels.clear();
    outCategories.clear();
    outCategories.push_back("Todos");
    std::size_t start = 0;
    while (start < payload.size()) {
        std::size_t end = payload.find('\n', start);
        if (end == std::string::npos) end = payload.size();
        std::string line = payload.substr(start, end - start);
        if (!line.empty() && f3nix_str_back(line) == '\r') f3nix_str_pop_back(line);
        if (!line.empty()) {
            std::vector<std::string> parts;
            std::size_t pos = 0;
            while (pos <= line.size()) {
                std::size_t bar = line.find('|', pos);
                if (bar == std::string::npos) { parts.push_back(line.substr(pos)); break; }
                parts.push_back(line.substr(pos, bar - pos));
                pos = bar + 1;
            }
            if (parts.size() >= 6 && !parts[0].empty()) {
                FenixUI::FenixTVChannel ch;
                ch.id = parts[0];
                ch.name = parts[1];
                ch.category = parts[2];
                ch.status = parts[3];
                ch.description = parts[4];
                ch.streamUrl = parts[5];
                outChannels.push_back(ch);
                if (!ch.category.empty()) {
                    bool exists = false;
                    for (std::size_t ci = 0; ci < outCategories.size(); ++ci) {
                        if (outCategories[ci] == ch.category) { exists = true; break; }
                    }
                    if (!exists) outCategories.push_back(ch.category);
                }
            }
        }
        start = end + 1;
    }
}

static void FetchFenixTVChannels(FenixUI::FenixTVState& tv, const FenixConfig::Settings& settings) {
    tv.allChannels.clear();
    tv.categories.clear();
    tv.categories.push_back("Todos");
    tv.online = false;

    FenixCloud::Client client(BuildCloudConfig(settings));
    std::string payload;
    if (client.FetchText("/api/tv/channels", payload) && !payload.empty()) {
        tv.online = true;
        ParseFenixTVPayload(payload, tv.allChannels, tv.categories);
        tv.statusMessage = "Selecione um canal e pressione A para assistir.";
    } else {
        tv.statusMessage = "VPS F3NIX TV offline. Verifique sua conexao de rede.";
    }
    tv.activeCategoryIndex = 0;
    RefreshFenixTVFilter(tv);
}

#ifdef _XBOX
static CRITICAL_SECTION g_asyncCatalogCs;
static bool g_asyncCatalogCsInit = false;
static bool g_tvFetchBusy = false;
static bool g_tvFetchReady = false;
static bool g_pendingTvOnline = false;
static std::string g_pendingTvStatus;
static std::vector<FenixUI::FenixTVChannel> g_pendingTvChannels;
static std::vector<std::string> g_pendingTvCategories;

static bool g_storeFetchBusy = false;
static bool g_storeFetchReady = false;
static std::vector<FenixStore::StorePackage> g_pendingStorePackages;

static void EnsureAsyncCatalogCs() {
    if (!g_asyncCatalogCsInit) {
        InitializeCriticalSection(&g_asyncCatalogCs);
        g_asyncCatalogCsInit = true;
    }
}

static void SaveCachedFenixTV(const std::string& payload) {
#ifdef _XBOX
    if (payload.empty()) return;
    CreateDirectoryA("game:\\Cache", NULL);
    FILE* f = std::fopen("game:\\Cache\\tv_channels.txt", "wb");
    if (f) {
        std::fwrite(payload.data(), 1, payload.size(), f);
        std::fclose(f);
    }
#else
    (void)payload;
#endif
}

static bool LoadCachedFenixTV(FenixUI::FenixTVState& tv) {
#ifdef _XBOX
    FILE* f = std::fopen("game:\\Cache\\tv_channels.txt", "rb");
    if (!f) return false;
    std::fseek(f, 0, SEEK_END);
    long sz = std::ftell(f);
    std::fseek(f, 0, SEEK_SET);
    if (sz <= 0 || sz > 2 * 1024 * 1024) {
        std::fclose(f);
        return false;
    }
    std::string payload(static_cast<std::size_t>(sz), '\0');
    std::size_t rd = std::fread(&payload[0], 1, static_cast<std::size_t>(sz), f);
    std::fclose(f);
    payload.resize(rd);
    ParseFenixTVPayload(payload, tv.allChannels, tv.categories);
    if (!tv.allChannels.empty()) {
        tv.online = true;
        tv.activeCategoryIndex = 0;
        tv.statusMessage = "Selecione um canal e pressione A para assistir.";
        RefreshFenixTVFilter(tv);
        return true;
    }
#else
    (void)tv;
#endif
    return false;
}

static DWORD WINAPI TvCatalogFetchThreadProc(LPVOID param) {
    FenixCloud::CloudConfig* cfg = static_cast<FenixCloud::CloudConfig*>(param);
    std::vector<FenixUI::FenixTVChannel> chs;
    std::vector<std::string> cats;
    cats.push_back("Todos");
    bool online = false;
    std::string statusMsg;

    FenixCloud::Client client(*cfg);
    delete cfg;
    std::string payload;
    if (client.FetchText("/api/tv/channels", payload) && !payload.empty()) {
        online = true;
        SaveCachedFenixTV(payload);
        ParseFenixTVPayload(payload, chs, cats);
        statusMsg = "Selecione um canal e pressione A para assistir.";
    } else {
        statusMsg = "VPS F3NIX TV offline. Verifique sua conexao de rede.";
    }

    EnterCriticalSection(&g_asyncCatalogCs);
    g_pendingTvChannels.swap(chs);
    g_pendingTvCategories.swap(cats);
    g_pendingTvOnline = online;
    g_pendingTvStatus = statusMsg;
    g_tvFetchReady = true;
    g_tvFetchBusy = false;
    LeaveCriticalSection(&g_asyncCatalogCs);
    return 0;
}

static DWORD WINAPI StoreCatalogFetchThreadProc(LPVOID param) {
    FenixCloud::CloudConfig* cfg = static_cast<FenixCloud::CloudConfig*>(param);
    std::vector<FenixStore::StorePackage> pkgs = FenixStore::FetchCatalog(*cfg);
    delete cfg;

    EnterCriticalSection(&g_asyncCatalogCs);
    g_pendingStorePackages.swap(pkgs);
    g_storeFetchReady = true;
    g_storeFetchBusy = false;
    LeaveCriticalSection(&g_asyncCatalogCs);
    return 0;
}

static void StartAsyncTvFetch(FenixUI::FenixTVState& tv, const FenixConfig::Settings& settings) {
    EnsureAsyncCatalogCs();
    EnterCriticalSection(&g_asyncCatalogCs);
    if (g_tvFetchBusy) {
        LeaveCriticalSection(&g_asyncCatalogCs);
        return;
    }
    g_tvFetchBusy = true;
    LeaveCriticalSection(&g_asyncCatalogCs);

    if (tv.allChannels.empty()) {
        tv.statusMessage = "Carregando canais F3NIX TV...";
    }
    FenixCloud::CloudConfig* cfg = new FenixCloud::CloudConfig(BuildCloudConfig(settings));
    HANDLE h = CreateThread(NULL, 0, TvCatalogFetchThreadProc, cfg, 0, NULL);
    if (h) {
        CloseHandle(h);
    } else {
        delete cfg;
        EnterCriticalSection(&g_asyncCatalogCs);
        g_tvFetchBusy = false;
        LeaveCriticalSection(&g_asyncCatalogCs);
    }
}

static void StartAsyncStoreFetch(FenixUI::StoreScreenState& ss, const FenixConfig::Settings& settings) {
    EnsureAsyncCatalogCs();
    EnterCriticalSection(&g_asyncCatalogCs);
    if (g_storeFetchBusy) {
        LeaveCriticalSection(&g_asyncCatalogCs);
        return;
    }
    g_storeFetchBusy = true;
    LeaveCriticalSection(&g_asyncCatalogCs);

    if (ss.allPackages.empty()) {
        ss.statusMessage = "Carregando catalogo da loja...";
    }
    FenixCloud::CloudConfig* cfg = new FenixCloud::CloudConfig(BuildCloudConfig(settings));
    HANDLE h = CreateThread(NULL, 0, StoreCatalogFetchThreadProc, cfg, 0, NULL);
    if (h) {
        CloseHandle(h);
    } else {
        delete cfg;
        EnterCriticalSection(&g_asyncCatalogCs);
        g_storeFetchBusy = false;
        LeaveCriticalSection(&g_asyncCatalogCs);
    }
}
#endif

struct FenixTVPlayerTask {
    FenixCloud::CloudConfig cfg;
    FenixUI::FenixTVState* tv;
};

#ifdef _XBOX
struct TvStreamCtx {
    FenixUI::FenixTVState* tv;
    std::string channelId;
    int qualityIndex;
};

static bool TvStreamShouldContinue(void* userData) {
    TvStreamCtx* ctx = static_cast<TvStreamCtx*>(userData);
    if (!ctx || !ctx->tv) return false;
    return ctx->tv->playerOpen &&
           !ctx->tv->playerPaused &&
           ctx->tv->playingChannelId == ctx->channelId &&
           ctx->tv->qualityIndex == ctx->qualityIndex;
}

static void TvStreamOnFrame(const uint8_t* data, std::size_t size, void* userData) {
    TvStreamCtx* ctx = static_cast<TvStreamCtx*>(userData);
    if (!ctx || !ctx->tv || ctx->tv->playerPaused) return;
    FenixUI::Renderer::PushTvFrameBytes(data, size);
    ctx->tv->frameSeq++;
}

static DWORD WINAPI FenixTVPlayerThreadProc(LPVOID param) {
    FenixTVPlayerTask* task = static_cast<FenixTVPlayerTask*>(param);
    if (!task || !task->tv) {
        delete task;
        return 0;
    }
    FenixUI::FenixTVState* tv = task->tv;
    FenixCloud::Client client(task->cfg);
    static const char* const kQuals[3] = { "360p", "480p", "720p" };

    while (tv->playerOpen) {
        if (tv->playerPaused || tv->playingChannelId.empty()) {
            Sleep(80);
            continue;
        }
        TvStreamCtx ctx;
        ctx.tv = tv;
        ctx.channelId = tv->playingChannelId;
        ctx.qualityIndex = tv->qualityIndex;
        const char* q = kQuals[ctx.qualityIndex % 3];
        std::string url = "/api/tv/mjpeg?id=" + ctx.channelId + "&q=" + q;
        if (!client.StreamLengthPrefixedFrames(url, TvStreamShouldContinue, TvStreamOnFrame, &ctx)) {
            Sleep(400);
        }
    }

    FenixUI::Renderer::ClearTvFrameBytes();
    tv->playerThreadRunning = false;
    delete task;
    return 0;
}
#endif

static void OpenFenixTVPlayer(FenixUI::FenixTVState& tv, const FenixConfig::Settings& settings, const FenixUI::FenixTVChannel& ch) {
    tv.playingChannelId = ch.id;
    tv.playingChannelName = ch.name;
    tv.playerPaused = false;
    tv.osdFrames = 240;
    tv.playerOpen = true;
    tv.frameSeq = 0;
    tv.statusMessage = "Reproduzindo " + ch.name + " no Player F3NIX TV.";
#ifdef _XBOX
    FenixTvAudio::Start(BuildCloudConfig(settings), ch.id);
    if (!tv.playerThreadRunning) {
        tv.playerThreadRunning = true;
        FenixTVPlayerTask* t = new FenixTVPlayerTask();
        t->cfg = BuildCloudConfig(settings);
        t->tv = &tv;
        HANDLE h = CreateThread(NULL, 0, FenixTVPlayerThreadProc, t, 0, NULL);
        if (h) CloseHandle(h);
        else { delete t; tv.playerThreadRunning = false; }
    }
#else
    (void)settings;
#endif
}

static void LaunchFenixTVChannel(FenixUI::FenixTVState& tv, const FenixConfig::Settings& settings, const FenixUI::FenixTVChannel& ch) {
    OpenFenixTVPlayer(tv, settings, ch);
}

static void ClampListScroll(int selected, int& scroll) {
    if (selected < scroll) scroll = selected;
    if (selected >= scroll + kVisibleListRows) scroll = selected - kVisibleListRows + 1;
    if (scroll < 0) scroll = 0;
}

static const char* DriveRootByIndex(int idx) {
    if (idx == 1) return "Usb0:\\";
    if (idx == 2) return "HddX:\\";
    return "Hdd1:\\";
}

static void RefreshFileManager(FenixUI::FileManagerState& fm) {
    if (fm.currentPath.empty()) {
        fm.currentPath = DriveRootByIndex(fm.activeDriveIndex);
    }
    fm.items = FenixFileManager::ListDirectory(fm.currentPath);
    FenixFileManager::GetDriveSpace(DriveRootByIndex(fm.activeDriveIndex), fm.driveFreeBytes, fm.driveTotalBytes);
    fm.selectedIndex = 0;
    fm.scrollOffset = 0;
}

static std::string ParentWinPath(const std::string& path) {
    if (path.empty()) return "";
    std::string p = path;
    while (!p.empty() && f3nix_str_back(p) == '\\') f3nix_str_pop_back(p);
    std::size_t slash = p.find_last_of('\\');
    if (slash == std::string::npos) return "";
    return p.substr(0, slash + 1);
}

static FenixCloud::CloudConfig BuildCloudConfig(const FenixConfig::Settings& s) {
    FenixCloud::CloudConfig cfg;
    cfg.enabled = s.cloudEnabled;
    cfg.host = s.cloudHost;
    cfg.port = s.cloudPort;
    cfg.token = s.cloudToken;
    return cfg;
}

static void RefreshCloudBrowser(FenixUI::CloudBrowserState& cb, const FenixConfig::Settings& s) {
    FenixCloud::Client client(BuildCloudConfig(s));
    cb.online = client.Ping();
    cb.entries.clear();
    if (cb.online) {
        cb.entries = client.ListFolder(cb.currentPath);
        cb.statusMessage = "Connected: " + s.cloudHost;
    } else {
        cb.statusMessage = FenixI18n::Tr(FenixI18n::Key::CloudOffline);
    }
    cb.selectedIndex = 0;
    cb.scrollOffset = 0;
}

static void StartCloudPairing(FenixUI::CloudBrowserState& cb, const FenixConfig::Settings& s) {
    cb.welcomeMode = false;
    cb.setupMode = false;
    cb.pairingMode = true;
    cb.online = false;
    cb.entries.clear();
    FenixCloud::Client client(BuildCloudConfig(s));
    std::string resp;
    if (client.FetchText("/api/pair/start", resp) && !resp.empty()) {
        while (!resp.empty() && (f3nix_str_back(resp) == '\n' || f3nix_str_back(resp) == '\r')) {
            f3nix_str_pop_back(resp);
        }
        std::size_t p1 = resp.find('|');
        std::size_t p2 = (p1 != std::string::npos) ? resp.find('|', p1 + 1) : std::string::npos;
        if (p1 != std::string::npos && p2 != std::string::npos) {
            cb.pairCode = resp.substr(0, p1);
            cb.pairPollToken = resp.substr(p1 + 1, p2 - p1 - 1);
            cb.pairUrl = resp.substr(p2 + 1);
            cb.statusMessage = "Aguardando autenticacao no celular/PC...";
            return;
        }
    }
    cb.pairCode = "OFFLINE";
    cb.pairPollToken.clear();
    cb.pairUrl = "https://api.f3nix.cloud/pair";
    cb.statusMessage = "Escaneie o QR Code ou pressione [X] para modo manual.";
}

static std::string ParentRemotePath(const std::string& path) {
    if (path.empty() || path == "/") return "/";
    std::string p = path;
    while (p.size() > 1 && f3nix_str_back(p) == '/') f3nix_str_pop_back(p);
    std::size_t slash = p.find_last_of('/');
    if (slash == std::string::npos || slash == 0) return "/";
    return p.substr(0, slash);
}

#ifdef _XBOX
static FenixUI::CloudBrowserState* g_activeDownloadState = NULL;

struct CloudDownloadTask {
    FenixCloud::CloudConfig cfg;
    std::string remotePath;
    std::string localPath;
    std::string fileName;
    FenixUI::CloudBrowserState* uiState;
};

static void CloudDownloadProgressCb(float progress01, uint64_t, uint64_t) {
    if (g_activeDownloadState) {
        g_activeDownloadState->downloadProgress = progress01;
    }
}

static bool IsCloudArchiveName(const std::string& name) {
    if (name.size() < 4) return false;
    std::string low = name;
    for (std::size_t i = 0; i < low.size(); ++i) {
        if (low[i] >= 'A' && low[i] <= 'Z') low[i] = static_cast<char>(low[i] - 'A' + 'a');
    }
    return (low.size() >= 4 && low.compare(low.size() - 4, 4, ".zip") == 0) ||
           (low.size() >= 3 && low.compare(low.size() - 3, 3, ".7z") == 0) ||
           (low.size() >= 4 && low.compare(low.size() - 4, 4, ".rar") == 0);
}

static void CreateWinDirsRecursive(const std::string& path) {
    if (path.empty()) return;
    std::string cur;
    for (std::size_t i = 0; i < path.size(); ++i) {
        char c = path[i];
        cur.push_back(c);
        if ((c == '\\' || c == '/') && cur.size() > 3) {
            FenixFileManager::CreateFolder(cur.substr(0, cur.size() - 1));
        }
    }
    FenixFileManager::CreateFolder(path);
}

static DWORD WINAPI CloudDownloadThreadProc(LPVOID param) {
    CloudDownloadTask* task = static_cast<CloudDownloadTask*>(param);
    if (!task) return 0;

    g_activeDownloadState = task->uiState;
    FenixCloud::Client client(task->cfg);
    bool ok = false;

    if (IsCloudArchiveName(task->fileName)) {
        task->uiState->statusMessage = "Extraindo " + task->fileName + " na nuvem...";
        task->uiState->downloadProgress = 0.05f;
        std::string infoBody;
        if (client.FetchText("/api/cloud/extract?path=" + task->remotePath, infoBody) && !infoBody.empty()) {
            // jobId|destDir|category|fileCount|totalBytes
            while (!infoBody.empty() && (f3nix_str_back(infoBody) == '\n' || f3nix_str_back(infoBody) == '\r')) {
                f3nix_str_pop_back(infoBody);
            }
            std::size_t p1 = infoBody.find('|');
            std::size_t p2 = (p1 != std::string::npos) ? infoBody.find('|', p1 + 1) : std::string::npos;
            if (p1 != std::string::npos && p2 != std::string::npos && infoBody.substr(0, p1) != "ERROR") {
                std::string jobId = infoBody.substr(0, p1);
                std::string destDir = infoBody.substr(p1 + 1, p2 - p1 - 1);
                std::string listBody;
                if (client.FetchText("/api/cloud/extract/files?job=" + jobId, listBody) && !listBody.empty()) {
                    std::vector<std::string> rels;
                    std::size_t st = 0;
                    while (st < listBody.size()) {
                        std::size_t en = listBody.find('\n', st);
                        if (en == std::string::npos) en = listBody.size();
                        std::string line = listBody.substr(st, en - st);
                        if (!line.empty() && f3nix_str_back(line) == '\r') f3nix_str_pop_back(line);
                        if (!line.empty()) rels.push_back(line);
                        st = en + 1;
                    }
                    CreateWinDirsRecursive(destDir);
                    ok = !rels.empty();
                    for (std::size_t i = 0; i < rels.size(); ++i) {
                        std::string winRel = rels[i];
                        for (std::size_t k = 0; k < winRel.size(); ++k) {
                            if (winRel[k] == '/') winRel[k] = '\\';
                        }
                        std::string localDst = destDir + "\\" + winRel;
                        std::size_t sl = localDst.find_last_of('\\');
                        if (sl != std::string::npos) CreateWinDirsRecursive(localDst.substr(0, sl));
                        task->uiState->downloadProgress =
                            0.10f + 0.90f * (static_cast<float>(i) / static_cast<float>(rels.size()));
                        std::string dlEndpoint = "/api/cloud/extract/download?job=" + jobId + "&file=" + rels[i];
                        if (!client.DownloadFile(dlEndpoint, localDst, NULL)) {
                            ok = false;
                            break;
                        }
                    }
                }
                std::string dummy;
                client.FetchText("/api/cloud/extract/cleanup?job=" + jobId, dummy);
                if (ok) {
                    task->uiState->statusMessage = "Instalado em " + destDir + "!";
                    task->uiState->needsRescanAfterDownload = true;
                } else {
                    task->uiState->statusMessage = "Falha ao baixar arquivos extraidos de " + task->fileName;
                }
            } else {
                task->uiState->statusMessage = "Erro na extracao na nuvem: " + task->fileName;
            }
        } else {
            task->uiState->statusMessage = "Falha ao solicitar extracao na nuvem.";
        }
    } else {
        ok = client.DownloadFile(task->remotePath, task->localPath, CloudDownloadProgressCb);
        task->uiState->statusMessage = (ok ? "Downloaded: " : "Download failed: ") + task->fileName;
    }

    task->uiState->downloadProgress = ok ? 1.0f : 0.0f;
    task->uiState->downloading = false;
    g_activeDownloadState = NULL;
    delete task;
    return 0;
}

static bool PromptVirtualKeyboard(FenixUI::Renderer& renderer, const FenixUI::AppState& state,
                                  const wchar_t* title, const wchar_t* desc,
                                  const std::string& initial, std::string& outResult) {
    WCHAR wDefault[64];
    WCHAR wResult[64];
    ZeroMemory(wDefault, sizeof(wDefault));
    ZeroMemory(wResult, sizeof(wResult));

    std::size_t n = initial.size() < 63 ? initial.size() : 63;
    for (std::size_t i = 0; i < n; ++i) {
        wDefault[i] = static_cast<WCHAR>(static_cast<unsigned char>(initial[i]));
    }

    XOVERLAPPED ov;
    ZeroMemory(&ov, sizeof(ov));
    DWORD err = XShowKeyboardUI(0, VKBD_DEFAULT, wDefault, title, desc, wResult, 64, &ov);
    if (err != ERROR_IO_PENDING && err != ERROR_SUCCESS) return false;

    // CRITICAL XEDK RULE: Xbox 360 Guide UI (XShowKeyboardUI) REQUIRES Present() every frame
    // while waiting for overlapped completion, otherwise the console freezes!
    DWORD res = 0;
    while (!XHasOverlappedIoCompleted(&ov)) {
        renderer.RenderFrame(state);
    }
    if (XGetOverlappedResult(&ov, &res, TRUE) != ERROR_SUCCESS) return false;

    outResult.clear();
    for (int i = 0; i < 64 && wResult[i] != 0; ++i) {
        if (wResult[i] >= 0x20 && wResult[i] <= 0x7E) {
            outResult.push_back(static_cast<char>(wResult[i]));
        }
    }
    return !outResult.empty();
}

static FenixUI::UpdateModalState* g_activeUpdateModal = NULL;

struct UpdateCheckTask {
    FenixCloud::CloudConfig cfg;
    FenixUI::UpdateModalState* modal;
    bool autoPopup;
    UpdateCheckTask() : modal(NULL), autoPopup(true) {}
};

static DWORD WINAPI UpdateCheckThreadProc(LPVOID param) {
    UpdateCheckTask* task = static_cast<UpdateCheckTask*>(param);
    if (!task || !task->modal) {
        delete task;
        return 0;
    }
    task->modal->checking = true;
    FenixUpdater::UpdateInfo info;
    if (FenixUpdater::CheckForUpdate(task->cfg, info)) {
        task->modal->info = info;
        if (info.available) {
            task->modal->statusMessage = "Atualizacao disponivel: v" + info.version;
            if (task->autoPopup) {
                task->modal->open = true;
            }
        } else {
            task->modal->statusMessage = "Verificado com sucesso.";
        }
    } else {
        task->modal->statusMessage = "Nao foi possivel conectar ao servidor (" + task->cfg.host + ").";
    }
    task->modal->checking = false;
    delete task;
    return 0;
}

static void UpdateProgressCb(float p) {
    if (g_activeUpdateModal) {
        g_activeUpdateModal->progress = p;
    }
}

struct CoverScrapeTask {
    FenixCloud::CloudConfig cfg;
    std::vector<FenixScanner::GameEntry> gamesCopy;
};

struct DeleteGameTask {
    FenixScanner::GameEntry game;
    FenixUI::AppState* state;
};

static DWORD WINAPI DeleteGameThreadProc(LPVOID param) {
    DeleteGameTask* task = static_cast<DeleteGameTask*>(param);
    if (!task || !task->state) {
        delete task;
        return 0;
    }
    task->state->deleteProgress = 0.25f;
    Sleep(150);
    bool ok = FenixAppManager::DeleteGame(task->game);
    task->state->deleteProgress = 1.0f;
    Sleep(180);
    task->state->deleteSuccess = ok;
    task->state->deleteResultMessage = ok
        ? ("Removido com sucesso: " + task->game.title)
        : ("Erro ao remover: " + task->game.title);
    task->state->deleteInProgress = false;
    task->state->deleteDone = true;
    delete task;
    return 0;
}

static DWORD WINAPI CoverScrapeThreadProc(LPVOID param) {
    CoverScrapeTask* task = static_cast<CoverScrapeTask*>(param);
    if (!task) return 0;
    Sleep(2500);
    FenixCoverScraper::FetchMissingCovers(task->cfg, task->gamesCopy);
    delete task;
    return 0;
}

struct SettingsAsyncTask {
    int kind; // 0=UpdateCovers, 1=RescanLibrary, 2=CloudSavesBackup
    FenixCloud::CloudConfig cfg;
    FenixUI::AppState* state;
};

static DWORD WINAPI SettingsAsyncThreadProc(LPVOID param) {
    SettingsAsyncTask* task = static_cast<SettingsAsyncTask*>(param);
    if (!task || !task->state) {
        delete task;
        return 0;
    }
    FenixUI::AppState* state = task->state;
    FenixUI::SettingsScreenState& st = state->settingsScreen;

    if (task->kind == 0) {
        // Per-game live progress cover & backdrop update
        std::vector<FenixScanner::GameEntry> gamesCopy = state->games;
        int total = static_cast<int>(gamesCopy.size());
        int downloaded = 0;
        for (int i = 0; i < total; ++i) {
            char detailBuf[128];
            F3NIX_SNPRINTF(detailBuf, sizeof(detailBuf), "(%d/%d) %s", i + 1, total, gamesCopy[i].title.c_str());
            st.taskDetail = detailBuf;
            st.taskProgress = total > 0 ? (static_cast<float>(i) / static_cast<float>(total)) : 1.0f;

            std::vector<FenixScanner::GameEntry> one;
            one.push_back(gamesCopy[i]);
            int n = FenixCoverScraper::FetchMissingCovers(task->cfg, one, true);
            if (n > 0) {
                gamesCopy[i] = one[0];
                downloaded += n;
            }
            st.taskProgress = total > 0 ? (static_cast<float>(i + 1) / static_cast<float>(total)) : 1.0f;
        }
        if (downloaded > 0) {
            state->games = gamesCopy;
            FenixCache::SaveLibrary(state->games);
        }
        char doneBuf[96];
        if (downloaded > 0) {
            F3NIX_SNPRINTF(doneBuf, sizeof(doneBuf), "%d novas artes baixadas com sucesso!", downloaded);
        } else {
            F3NIX_SNPRINTF(doneBuf, sizeof(doneBuf), "Todas as %d capas e fundos ja estao atualizados.", total);
        }
        st.taskDetail = doneBuf;
        st.statusMessage = doneBuf;
        st.taskSuccess = true;
    } else if (task->kind == 1) {
        st.taskProgress = 0.25f;
        st.taskDetail = "Escaneando HD Interno e USB...";
        std::vector<FenixScanner::GameEntry> scanned = FenixScanner::ScanAllDefaultPaths();
        st.taskProgress = 0.85f;
        st.taskDetail = "Salvando cache da biblioteca...";
        state->games = scanned;
        FenixCache::SaveLibrary(state->games);
        st.taskProgress = 1.0f;
        char doneBuf[96];
        F3NIX_SNPRINTF(doneBuf, sizeof(doneBuf), "Biblioteca atualizada: %d itens encontrados.", static_cast<int>(scanned.size()));
        st.taskDetail = doneBuf;
        st.statusMessage = doneBuf;
        st.taskSuccess = true;
    } else if (task->kind == 2) {
        st.taskProgress = 0.25f;
        st.taskDetail = "Enviando saves do perfil para o F3NIX Cloud...";
        FenixCloudSaves::SyncReport rep = FenixCloudSaves::BackupProfileSaves(task->cfg);
        st.taskProgress = 1.0f;
        char doneBuf[96];
        F3NIX_SNPRINTF(doneBuf, sizeof(doneBuf), "Cloud Saves: %d enviados, %d falhas.", rep.uploaded, rep.failed);
        st.taskDetail = doneBuf;
        st.statusMessage = doneBuf;
        st.taskSuccess = (rep.failed == 0);
    }

    st.taskRunning = false;
    st.taskDone = true;
    delete task;
    return 0;
}

static FenixUI::StoreScreenState* g_activeStoreInstall = NULL;

struct StoreInstallTask {
    FenixCloud::CloudConfig cfg;
    FenixStore::StorePackage pkg;
    FenixUI::AppState* state;
};

static void StoreInstallProgressCb(float progress01, uint64_t doneBytes, uint64_t totalBytes) {
    if (g_activeStoreInstall) {
        g_activeStoreInstall->installProgress = progress01;
        if (totalBytes > 0) {
            g_activeStoreInstall->installStatusDetail =
                "Baixando: " + FenixStore::FormatSizeBytes(doneBytes) + " / " + FenixStore::FormatSizeBytes(totalBytes);
        }
    }
}

struct StoreArtFetchTask {
    FenixCloud::CloudConfig cfg;
    std::vector<FenixStore::StorePackage> pkgs;
};

static DWORD WINAPI StoreArtFetchThreadProc(LPVOID param) {
    StoreArtFetchTask* task = static_cast<StoreArtFetchTask*>(param);
    if (!task) return 0;
    for (std::size_t i = 0; i < task->pkgs.size(); ++i) {
        FenixStore::EnsureStoreArtwork(task->cfg, task->pkgs[i]);
    }
    delete task;
    return 0;
}

static DWORD WINAPI StoreInstallThreadProc(LPVOID param) {
    StoreInstallTask* task = static_cast<StoreInstallTask*>(param);
    if (!task || !task->state) {
        delete task;
        return 0;
    }
    FenixUI::StoreScreenState& ss = task->state->storeScreen;
    g_activeStoreInstall = &ss;
    ss.installStatusDetail = "Conectando a F3NIX Store...";

    bool ok = false;
    if ((task->pkg.category == "Translation" || task->pkg.category == "Mod") && !task->pkg.targetTitleId.empty()) {
        std::string msg;
        ok = FenixStore::InstallTranslationPackage(task->cfg, task->pkg, task->state->games, StoreInstallProgressCb, msg);
        ss.installProgress = 1.0f;
        ss.installResult = msg;
    } else if (!task->pkg.targetTitleId.empty() && task->pkg.installDir.find(':') == std::string::npos) {
        std::string msg;
        int n = FenixStore::QueueInstallPackage(task->cfg, task->pkg, task->state->games, msg);
        ok = (n > 0);
        ss.installProgress = 1.0f;
        ss.installResult = msg;
    } else {
        ok = FenixStore::InstallPackage(task->cfg, task->pkg, StoreInstallProgressCb);
        ss.installProgress = 1.0f;
        if (ok) {
            FenixStore::EnsureStoreArtwork(task->cfg, task->pkg);
            if (task->pkg.category == "Homebrew" || task->pkg.installDir.find("\\Games\\") != std::string::npos) {
                ss.installResult = task->pkg.name + " instalado com sucesso! Ja disponivel na aba Games.";
            } else if (task->pkg.category == "EmulatorRom" || task->pkg.category == "Emulator" ||
                       task->pkg.installDir.find("Emuladores") != std::string::npos) {
                ss.installResult = task->pkg.name + " instalado com sucesso! Ja disponivel na aba Emuladores.";
            } else {
                ss.installResult = task->pkg.name + " instalado com sucesso! Ja disponivel na sua biblioteca.";
            }
        } else {
            ss.installResult = "Falha ao baixar/instalar " + task->pkg.name + ". Verifique a conexao com a VPS.";
        }
    }

    g_activeStoreInstall = NULL;
    ss.installSuccess = ok;
    ss.installRunning = false;
    ss.installDone = true;
    delete task;
    return 0;
}

static DWORD WINAPI UpdateInstallThreadProc(LPVOID param) {
    UpdateCheckTask* task = static_cast<UpdateCheckTask*>(param);
    if (!task) return 0;
    g_activeUpdateModal = task->modal;
    bool ok = FenixUpdater::DownloadAndInstall(task->cfg, task->modal->info, UpdateProgressCb);
    g_activeUpdateModal = NULL;
    if (ok) {
        task->modal->statusMessage = "Atualizacao instalada! Reiniciando F3NIX...";
        Sleep(800);
        FenixLauncher::LaunchXex(FenixUpdater::GetInstalledXexPath());
    } else {
        task->modal->statusMessage = "Update failed (XEX2 check or network error)";
        task->modal->installing = false;
    }
    delete task;
    return 0;
}
#endif

static void BroadcastScreenshotTrigger() {
#ifdef _XBOX
    SOCKET s = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (s == INVALID_SOCKET) return;
    BOOL insecure = TRUE;
    BOOL bcast = TRUE;
    setsockopt(s, SOL_SOCKET, 0x5801, reinterpret_cast<const char*>(&insecure), sizeof(insecure));
    setsockopt(s, SOL_SOCKET, SO_BROADCAST, reinterpret_cast<const char*>(&bcast), sizeof(bcast));
    sockaddr_in dst;
    ZeroMemory(&dst, sizeof(dst));
    dst.sin_family = AF_INET;
    dst.sin_port = htons(47991);
    dst.sin_addr.s_addr = INADDR_BROADCAST;
    const char* msg = "F3NIX_SNAP";
    sendto(s, msg, 10, 0, reinterpret_cast<sockaddr*>(&dst), sizeof(dst));
    closesocket(s);
#endif
}

static void InitNetworkStack() {
#ifdef _XBOX
    // XEDK requirement: XNET_STARTUP_BYPASS_SECURITY enables standard LAN TCP/UDP sockets
    // (FTP, local Web API, Cloud Bridge, Stream Play) without Xbox Live IPSec tunneling.
    XNetStartupParams xnsp;
    ZeroMemory(&xnsp, sizeof(xnsp));
    xnsp.cfgSizeOfStruct = sizeof(XNetStartupParams);
    xnsp.cfgFlags = XNET_STARTUP_BYPASS_SECURITY;
    XNetStartup(&xnsp);

    WSADATA wsa;
    WSAStartup(MAKEWORD(2, 2), &wsa);
#endif
}

static void ShutdownNetworkStack() {
#ifdef _XBOX
    WSACleanup();
    XNetCleanup();
#endif
}

#include <fstream>
#include <set>

static std::set<std::string> g_hiddenGames;

static std::string GameHideKey(const FenixScanner::GameEntry& g) {
    return !g.titleId.empty() ? g.titleId : g.title;
}

static void LoadHiddenGames() {
    g_hiddenGames.clear();
    std::ifstream in("game:\\hidden.txt");
    if (!in.is_open()) return;
    std::string line;
    while (std::getline(in, line)) {
        while (!line.empty() && (line[line.size() - 1] == '\r' || line[line.size() - 1] == '\n')) {
            line.erase(line.size() - 1);
        }
        if (!line.empty()) g_hiddenGames.insert(line);
    }
}

static void HideGameForever(const FenixScanner::GameEntry& g) {
    std::string key = GameHideKey(g);
    if (key.empty()) return;
    g_hiddenGames.insert(key);
    std::ofstream out("game:\\hidden.txt", std::ios::trunc);
    if (!out.is_open()) return;
    for (std::set<std::string>::const_iterator it = g_hiddenGames.begin(); it != g_hiddenGames.end(); ++it) {
        out << *it << "\n";
    }
}

static std::string ExtractEmulatorGroupName(const FenixScanner::GameEntry& g) {
    if (g.isRomEntry && !g.subtitle.empty()) {
        std::size_t dash = g.subtitle.find("  -  ");
        if (dash != std::string::npos) return g.subtitle.substr(0, dash);
        return g.subtitle;
    }
    if (g.type == FenixScanner::GameType::Homebrew) return "Apps";
    return g.title;
}

static void RefreshFiltered(FenixUI::AppState& state) {
    std::vector<int> raw = FenixScanner::FilterByCategory(state.games, state.activeCategory);
    state.filteredIndices.clear();
    state.emulatorGroups.clear();

    if (state.activeCategory == FenixScanner::Category::AppsAndEmus) {
        std::vector<int> visible;
        std::set<std::string> seenGroups;
        // Build clean per-emulator groups ONLY (never mix emulator launchers and ROMs together!)
        for (std::size_t i = 0; i < raw.size(); ++i) {
            const FenixScanner::GameEntry& g = state.games[raw[i]];
            if (g_hiddenGames.find(GameHideKey(g)) != g_hiddenGames.end()) continue;
            visible.push_back(raw[i]);
            if (g.isRomEntry) {
                std::string grp = ExtractEmulatorGroupName(g);
                if (!grp.empty() && seenGroups.find(grp) == seenGroups.end()) {
                    seenGroups.insert(grp);
                    state.emulatorGroups.push_back(grp);
                }
            }
        }
        // Fallback if no ROMs exist yet: list installed emulator launchers
        if (state.emulatorGroups.empty()) {
            for (std::size_t i = 0; i < visible.size(); ++i) {
                state.filteredIndices.push_back(visible[i]);
            }
        } else {
            if (state.activeEmulatorGroup < 0 ||
                state.activeEmulatorGroup >= static_cast<int>(state.emulatorGroups.size())) {
                state.activeEmulatorGroup = 0;
            }
            const std::string& activeGrp = state.emulatorGroups[state.activeEmulatorGroup];
            for (std::size_t i = 0; i < visible.size(); ++i) {
                const FenixScanner::GameEntry& g = state.games[visible[i]];
                if (g.isRomEntry && ExtractEmulatorGroupName(g) == activeGrp) {
                    state.filteredIndices.push_back(visible[i]);
                }
            }
        }
    } else {
        for (std::size_t i = 0; i < raw.size(); ++i) {
            const FenixScanner::GameEntry& g = state.games[raw[i]];
            if (g_hiddenGames.find(GameHideKey(g)) == g_hiddenGames.end()) {
                state.filteredIndices.push_back(raw[i]);
            }
        }
    }

    if (state.selectedIndex >= static_cast<int>(state.filteredIndices.size())) {
        state.selectedIndex = 0;
    }
}

static int NextFanPreset(int current) {
    if (current <= 0) return 60;
    if (current < 70) return 70;
    if (current < 80) return 80;
    return 0;
}

#ifdef _XBOX
extern "C" {
    typedef struct _F3NIX_ANSI_STRING {
        USHORT Length;
        USHORT MaximumLength;
        PCHAR  Buffer;
    } F3NIX_ANSI_STRING, *PF3NIX_ANSI_STRING;

    LONG __stdcall ObCreateSymbolicLink(PF3NIX_ANSI_STRING LinkName, PF3NIX_ANSI_STRING DevicePath);
}

static void MountXboxDrive(const char* symLink, const char* devicePath) {
    F3NIX_ANSI_STRING linkStr;
    F3NIX_ANSI_STRING devStr;
    linkStr.Buffer = const_cast<PCHAR>(symLink);
    linkStr.Length = static_cast<USHORT>(std::strlen(symLink));
    linkStr.MaximumLength = linkStr.Length + 1;
    devStr.Buffer = const_cast<PCHAR>(devicePath);
    devStr.Length = static_cast<USHORT>(std::strlen(devicePath));
    devStr.MaximumLength = devStr.Length + 1;
    ObCreateSymbolicLink(&linkStr, &devStr);
}

static void MountDefaultDrives() {
    MountXboxDrive("\\??\\Hdd1:", "\\Device\\Harddisk0\\Partition1");
    MountXboxDrive("\\??\\HddX:", "\\Device\\Harddisk0\\SystemPartition");
    MountXboxDrive("\\??\\Usb0:", "\\Device\\Mass0");
    MountXboxDrive("\\??\\Usb1:", "\\Device\\Mass1");
    MountXboxDrive("\\??\\Usb2:", "\\Device\\Mass2");
    MountXboxDrive("\\??\\Flash:", "\\Device\\Flash");
}
#else
static void MountDefaultDrives() {}
#endif

int main() {
    MountDefaultDrives();
    InitNetworkStack();

    FenixUI::Renderer renderer;
    if (!renderer.Init()) {
        ShutdownNetworkStack();
        return -1;
    }

    FenixUI::AppState state;
    state.settings = FenixConfig::Load();
    FenixI18n::SetLanguageByCode(state.settings.language);
    if (state.settings.fanSpeedPercent > 0) {
        FenixSMC::SetFanSpeed(state.settings.fanSpeedPercent);
    }

    FenixFTP::Server ftpServer;
    if (state.settings.ftpEnabled) {
        FenixFTP::ServerConfig ftpCfg;
        ftpCfg.port = state.settings.ftpPort;
        ftpCfg.username = state.settings.ftpUser;
        ftpCfg.password = state.settings.ftpPassword;
        ftpServer.Start(ftpCfg);
    }

    FenixWebAPI::Server webApi;
    if (state.settings.webApiEnabled) {
        webApi.Start(state.settings.webApiPort);
    }

    FenixDashlaunch::LaunchConfig launchCfg = FenixDashlaunch::LoadAuto();
    state.launchIniFound = launchCfg.fileFound;
    state.liveblockActive = launchCfg.fileFound && launchCfg.liveblock;
    state.systemLink = FenixSystemLink::QueryStatus(launchCfg);
    state.playtime.Load();

    state.activeCategory = static_cast<FenixScanner::Category::Value>(
        state.settings.lastCategory % static_cast<int>(FenixScanner::Category::Count)
    );

    LoadHiddenGames();
    state.games = FenixCache::LoadLibrary();
    bool needsRescan = state.games.empty();
    bool hasAnyCachedRom = false;
    for (std::size_t i = 0; !needsRescan && i < state.games.size(); ++i) {
        if (state.games[i].isRomEntry) {
            hasAnyCachedRom = true;
            if (state.games[i].title.find("Game Track") != std::string::npos) needsRescan = true;
            if (i > 0 && state.games[i - 1].isRomEntry && state.games[i].title == state.games[i - 1].title) needsRescan = true;
        }
        if (state.games[i].titleId == "FFFE07D1" || state.games[i].titleId == "FFFE07D2" ||
            state.games[i].title.find("Progress Cache") != std::string::npos ||
            state.games[i].title.find('_') != std::string::npos ||
            (state.games[i].titleId == "5454086B" && state.games[i].title.find("GTA") != std::string::npos) ||
            (state.games[i].titleId == "5454082B" && state.games[i].title.find("GTA") != std::string::npos) ||
            (state.games[i].execPath.find("06759F9C") != std::string::npos && state.games[i].title == "GTA IV")) {
            needsRescan = true;
        }
    }
    if (!hasAnyCachedRom) needsRescan = true;
    if (needsRescan) {
        state.games = FenixScanner::ScanAllDefaultPaths();
        FenixCache::SaveLibrary(state.games);
    }
    {
        int orbitaCount = FenixOrbita::LoadSyncedGames(state.games);
        if (orbitaCount > 0) {
            state.fenixPlay.paired = true;
            state.fenixPlay.gamertag = "Orbita Sync";
        } else {
            FenixCloud::CloudConfig playCfg = BuildCloudConfig(state.settings);
            FenixCloudPlay::LoadCloudCatalog(playCfg, state.games);
            FenixCloudPlay::CheckPairingStatus(playCfg, state.fenixPlay.paired,
                                               state.fenixPlay.gamertag, state.fenixPlay.relayHost);
        }
    }
    RefreshFiltered(state);
    state.temps = FenixSMC::ReadTemperatures();
    state.activeUser = FenixProfile::ReadActiveUser();
    FenixAchievements::LoadFenixAchievements();
    FenixAchievements::UnlockFenixAchievement("first_boot", state.achievementToast);
    if (state.games.size() >= 10) {
        FenixAchievements::UnlockFenixAchievement("collector_10", state.achievementToast);
    }
    state.profileGamerscore = FenixAchievements::ReadProfileGamerscore() + FenixAchievements::GetFenixBonusGamerscore();
    state.streamPlay.config.hostIp = state.settings.cloudHost.empty() ? "192.168.1.10" : state.settings.cloudHost;
    state.streamPlay.statusMessage = FenixI18n::Tr(FenixI18n::Key::StreamIdle);

#ifdef _XBOX
    // Instant load of Store & F3NIX TV from local disk cache (<20ms) so screens NEVER open blank!
    state.storeScreen.allPackages = FenixStore::LoadCachedCatalog();
    BuildStoreRows(state.storeScreen, state.games);
    LoadCachedFenixTV(state.fenixTV);

    if (state.settings.cloudEnabled && !state.settings.cloudHost.empty()) {
        // Silent background refresh of Store & F3NIX TV catalogs
        StartAsyncStoreFetch(state.storeScreen, state.settings);
        StartAsyncTvFetch(state.fenixTV, state.settings);

        UpdateCheckTask* checkTask = new UpdateCheckTask();
        checkTask->cfg = BuildCloudConfig(state.settings);
        checkTask->modal = &state.updateModal;
        HANDLE hUpd = CreateThread(NULL, 0, UpdateCheckThreadProc, checkTask, 0, NULL);
        if (hUpd) CloseHandle(hUpd);
        else delete checkTask;

        CoverScrapeTask* scrapeTask = new CoverScrapeTask();
        scrapeTask->cfg = BuildCloudConfig(state.settings);
        scrapeTask->gamesCopy = state.games;
        HANDLE hScr = CreateThread(NULL, 0, CoverScrapeThreadProc, scrapeTask, 0, NULL);
        if (hScr) CloseHandle(hScr);
        else delete scrapeTask;
    }
#endif

    FenixStreamPlay::Client streamClient;
    unsigned int frameCount = 0;
    bool running = true;

    while (running) {
        if (state.splashActive && frameCount >= 54) {
            state.splashActive = false;
        }
        if (state.screenshotFlashDelay > 0) {
            state.screenshotFlashDelay--;
        } else if (state.screenshotFlashFrames > 0) {
            state.screenshotFlashFrames--;
        }
        if (state.playBtnPressFrames > 0) state.playBtnPressFrames--;
        if (state.optBtnPressFrames > 0)  state.optBtnPressFrames--;
        if (state.fenixTV.osdFrames > 0)  state.fenixTV.osdFrames--;
        FenixAchievements::TickPopup(state.achievementToast);
#ifdef _XBOX
        if (g_asyncCatalogCsInit) {
            bool tvDone = false;
            bool storeDone = false;
            EnterCriticalSection(&g_asyncCatalogCs);
            if (g_tvFetchReady) {
                state.fenixTV.allChannels.swap(g_pendingTvChannels);
                state.fenixTV.categories.swap(g_pendingTvCategories);
                state.fenixTV.online = g_pendingTvOnline;
                state.fenixTV.statusMessage = g_pendingTvStatus;
                g_tvFetchReady = false;
                tvDone = true;
            }
            if (g_storeFetchReady) {
                state.storeScreen.allPackages.swap(g_pendingStorePackages);
                g_storeFetchReady = false;
                storeDone = true;
            }
            LeaveCriticalSection(&g_asyncCatalogCs);
            if (tvDone) {
                if (state.fenixTV.activeCategoryIndex >= static_cast<int>(state.fenixTV.categories.size())) {
                    state.fenixTV.activeCategoryIndex = 0;
                }
                RefreshFenixTVFilter(state.fenixTV);
            }
            if (storeDone) {
                BuildStoreRows(state.storeScreen, state.games);
                state.storeScreen.statusMessage.clear();
                FenixCloud::CloudConfig storeCfg = BuildCloudConfig(state.settings);
                if (storeCfg.enabled && !storeCfg.host.empty() && !state.storeScreen.allPackages.empty()) {
                    StoreArtFetchTask* artTask = new StoreArtFetchTask();
                    artTask->cfg = storeCfg;
                    artTask->pkgs = state.storeScreen.allPackages;
                    HANDLE hArt = CreateThread(NULL, 0, StoreArtFetchThreadProc, artTask, 0, NULL);
                    if (hArt) CloseHandle(hArt);
                    else delete artTask;
                }
            }
        }
#endif

        // Remote screen navigation helper (GET http://<xbox>:9999/api/nav/<screen>)
        std::string remoteNav = FenixWebAPI::PopRemoteNavRequest();
        if (!remoteNav.empty()) {
            state.splashActive = false;
            state.quickMenuOpen = false;
            state.achievementsModalOpen = false;
            state.fenixTV.playerOpen = false;
            FenixTvAudio::Stop();
            state.focusQuickStrip = false;
            if (remoteNav == "home") {
                state.activeCategory = FenixScanner::Category::Games;
                RefreshFiltered(state);
                state.activeScreen = FenixUI::Screen::Home;
            } else if (remoteNav == "play") {
                state.activeCategory = FenixScanner::Category::FenixPlay;
                RefreshFiltered(state);
                state.activeScreen = FenixUI::Screen::Home;
            } else if (remoteNav == "emulators") {
                state.activeCategory = FenixScanner::Category::AppsAndEmus;
                RefreshFiltered(state);
                state.activeScreen = FenixUI::Screen::Home;
            } else if (remoteNav == "store") {
                state.storeScreen.allPackages = FenixStore::FetchCatalog(BuildCloudConfig(state.settings));
                BuildStoreRows(state.storeScreen, state.games);
                state.storeScreen.detailOpen = false;
                state.activeScreen = FenixUI::Screen::Store;
            } else if (remoteNav == "tv") {
                FetchFenixTVChannels(state.fenixTV, state.settings);
                state.activeScreen = FenixUI::Screen::FenixTV;
            } else if (remoteNav == "tvplay") {
                if (state.fenixTV.allChannels.empty()) FetchFenixTVChannels(state.fenixTV, state.settings);
                state.activeScreen = FenixUI::Screen::FenixTV;
                if (!state.fenixTV.filteredIndices.empty()) {
                    LaunchFenixTVChannel(state.fenixTV, state.settings, state.fenixTV.allChannels[state.fenixTV.filteredIndices[0]]);
                }
            } else if (remoteNav == "cloud") {
                state.cloudBrowser.currentPath = "/";
                state.cloudBrowser.setupMode = false;
                if (state.settings.cloudPaired) {
                    state.cloudBrowser.welcomeMode = false;
                    state.cloudBrowser.pairingMode = false;
                    RefreshCloudBrowser(state.cloudBrowser, state.settings);
                } else {
                    StartCloudPairing(state.cloudBrowser, state.settings);
                }
                state.activeScreen = FenixUI::Screen::CloudBrowser;
            } else if (remoteNav == "settings") {
                state.settingsScreen.launchCfg = FenixDashlaunch::LoadAuto();
                state.activeScreen = FenixUI::Screen::Settings;
            }
        }
        if (frameCount % 60 == 0) {
            state.temps = FenixSMC::ReadTemperatures();
        }

#ifdef _XBOX
        XINPUT_STATE pad;
        if (XInputGetState(0, &pad) == ERROR_SUCCESS) {
            static WORD prevButtons = 0;
            static WORD heldDir = 0;
            static DWORD nextRepeatTick = 0;
            static DWORD snapHoldStart = 0;
            static DWORD snapCooldownUntil = 0;
            static bool prevLt = false;
            static bool prevRt = false;

            bool curLt = (pad.Gamepad.bLeftTrigger > 120);
            bool curRt = (pad.Gamepad.bRightTrigger > 120);
            bool ltPressed = curLt && !prevLt;
            bool rtPressed = curRt && !prevRt;
            prevLt = curLt;
            prevRt = curRt;

            if ((ltPressed || rtPressed) && state.activeScreen == FenixUI::Screen::Home &&
                state.activeCategory == FenixScanner::Category::AppsAndEmus &&
                state.emulatorGroups.size() > 1) {
                int ng = static_cast<int>(state.emulatorGroups.size());
                state.activeEmulatorGroup = rtPressed
                    ? ((state.activeEmulatorGroup + 1) % ng)
                    : ((state.activeEmulatorGroup + ng - 1) % ng);
                RefreshFiltered(state);
            }

            // Secret global screenshot shortcut: hold LB + RB for 1.2s -> notifies PC listener (UDP 47991)
            const WORD kSnapCombo = XINPUT_GAMEPAD_LEFT_SHOULDER | XINPUT_GAMEPAD_RIGHT_SHOULDER;
            DWORD nowSnapTick = GetTickCount();
            if ((pad.Gamepad.wButtons & kSnapCombo) == kSnapCombo) {
                if (snapHoldStart == 0) {
                    snapHoldStart = nowSnapTick;
                } else if (nowSnapTick - snapHoldStart >= 1200 && nowSnapTick >= snapCooldownUntil) {
                    BroadcastScreenshotTrigger();
                    // Wait 30 rendered frames (~500ms) so the PC captures a 100% clean framebuffer (at 180ms)
                    // BEFORE the on-TV border + "Screenshot salvo" confirmation toast appears!
                    state.screenshotFlashDelay  = 30;
                    state.screenshotFlashFrames = 90;
                    snapCooldownUntil = nowSnapTick + 3500;
                    snapHoldStart = 0;
                }
            } else {
                snapHoldStart = 0;
            }

            // Merge Left Analog Stick into virtual D-Pad bits for natural PS5-style navigation
            WORD curButtons = pad.Gamepad.wButtons;
            if (pad.Gamepad.sThumbLX > 15000)  curButtons |= XINPUT_GAMEPAD_DPAD_RIGHT;
            if (pad.Gamepad.sThumbLX < -15000) curButtons |= XINPUT_GAMEPAD_DPAD_LEFT;
            if (pad.Gamepad.sThumbLY > 15000)  curButtons |= XINPUT_GAMEPAD_DPAD_UP;
            if (pad.Gamepad.sThumbLY < -15000) curButtons |= XINPUT_GAMEPAD_DPAD_DOWN;

            // Suppress LB/RB edge actions whenever both bumpers are held for the screenshot combo
            if ((curButtons & kSnapCombo) == kSnapCombo) {
                curButtons &= ~kSnapCombo;
            }
            WORD pressed = curButtons & ~prevButtons;
            WORD dirMask = XINPUT_GAMEPAD_DPAD_UP | XINPUT_GAMEPAD_DPAD_DOWN |
                           XINPUT_GAMEPAD_DPAD_LEFT | XINPUT_GAMEPAD_DPAD_RIGHT;
            WORD curDir = curButtons & dirMask;
            DWORD nowInputTick = GetTickCount();
            if (curDir != heldDir) {
                heldDir = curDir;
                nextRepeatTick = nowInputTick + 260;
            } else if (curDir != 0 && nowInputTick >= nextRepeatTick) {
                pressed |= curDir;
                nextRepeatTick = nowInputTick + 100;
            }
            prevButtons = curButtons;

            if (state.updateModal.open) {
                if (!state.updateModal.installing && (pressed & XINPUT_GAMEPAD_B)) {
                    state.updateModal.open = false;
                } else if (!state.updateModal.installing && (pressed & XINPUT_GAMEPAD_A)) {
                    state.updateModal.installing = true;
                    state.updateModal.progress = 0.0f;
                    state.updateModal.statusMessage = "Downloading F3NIX " + state.updateModal.info.version + "...";
                    UpdateCheckTask* instTask = new UpdateCheckTask();
                    instTask->cfg = BuildCloudConfig(state.settings);
                    instTask->modal = &state.updateModal;
                    HANDLE hInst = CreateThread(NULL, 0, UpdateInstallThreadProc, instTask, 0, NULL);
                    if (hInst) CloseHandle(hInst);
                    else {
                        delete instTask;
                        state.updateModal.installing = false;
                        state.updateModal.statusMessage = "Failed to start update thread";
                    }
                }
            } else if (state.fenixPlay.sessionOpen) {
                FenixCloudPlay::SendControllerInput(
                    pad.Gamepad.wButtons,
                    pad.Gamepad.bLeftTrigger,
                    pad.Gamepad.bRightTrigger,
                    pad.Gamepad.sThumbLX,
                    pad.Gamepad.sThumbLY,
                    pad.Gamepad.sThumbRX,
                    pad.Gamepad.sThumbRY
                );
                if (pressed & XINPUT_GAMEPAD_B) {
                    FenixCloudPlay::StopSession();
                    state.fenixPlay.sessionOpen = false;
                }
            } else if (state.fenixPlay.pairOpen) {
                if (pressed & XINPUT_GAMEPAD_B) {
                    state.fenixPlay.pairOpen = false;
                } else if (pressed & XINPUT_GAMEPAD_A) {
                    FenixCloud::CloudConfig playCfg = BuildCloudConfig(state.settings);
                    bool pOk = false;
                    std::string gt, rh;
                    if (FenixCloudPlay::CheckPairingStatus(playCfg, pOk, gt, rh) && pOk) {
                        state.fenixPlay.paired = true;
                        state.fenixPlay.gamertag = gt;
                        state.fenixPlay.relayHost = rh;
                        state.fenixPlay.pairOpen = false;
                        state.fenixPlay.statusMessage = "Conta Microsoft conectada: " + gt;
                    } else {
                        state.fenixPlay.statusMessage = "Aguardando autorização em api.f3nix.cloud/play/pair...";
                    }
                }
            } else if (state.activeScreen == FenixUI::Screen::FileManager) {
                FenixUI::FileManagerState& fm = state.fileManager;
                if (pressed & XINPUT_GAMEPAD_B) {
                    std::string root = DriveRootByIndex(fm.activeDriveIndex);
                    if (fm.currentPath.empty() || fm.currentPath == root) {
                        state.activeScreen = FenixUI::Screen::Home;
                    } else {
                        std::string parent = ParentWinPath(fm.currentPath);
                        fm.currentPath = parent.empty() ? root : parent;
                        RefreshFileManager(fm);
                    }
                } else if (pressed & XINPUT_GAMEPAD_LEFT_SHOULDER) {
                    fm.activeDriveIndex = (fm.activeDriveIndex + 2) % 3;
                    fm.currentPath = DriveRootByIndex(fm.activeDriveIndex);
                    fm.statusMessage.clear();
                    RefreshFileManager(fm);
                } else if (pressed & XINPUT_GAMEPAD_RIGHT_SHOULDER) {
                    fm.activeDriveIndex = (fm.activeDriveIndex + 1) % 3;
                    fm.currentPath = DriveRootByIndex(fm.activeDriveIndex);
                    fm.statusMessage.clear();
                    RefreshFileManager(fm);
                } else if (pressed & XINPUT_GAMEPAD_DPAD_DOWN) {
                    if (!fm.items.empty() && fm.selectedIndex + 1 < static_cast<int>(fm.items.size())) {
                        fm.selectedIndex++;
                        ClampListScroll(fm.selectedIndex, fm.scrollOffset);
                    }
                } else if (pressed & XINPUT_GAMEPAD_DPAD_UP) {
                    if (fm.selectedIndex > 0) {
                        fm.selectedIndex--;
                        ClampListScroll(fm.selectedIndex, fm.scrollOffset);
                    }
                } else if (pressed & XINPUT_GAMEPAD_A) {
                    if (!fm.items.empty()) {
                        const FenixFileManager::FileItem& item = fm.items[fm.selectedIndex];
                        if (item.isDirectory) {
                            fm.currentPath = item.fullPath;
                            RefreshFileManager(fm);
                        } else if (item.name.size() > 4 &&
                                   (item.name.substr(item.name.size() - 4) == ".xex" ||
                                    item.name.substr(item.name.size() - 4) == ".XEX")) {
                            FenixLauncher::LaunchXex(item.fullPath);
                        }
                    }
                } else if (pressed & XINPUT_GAMEPAD_X) {
                    if (!fm.items.empty()) {
                        fm.clipboardPath = fm.items[fm.selectedIndex].fullPath;
                        fm.clipboardName = fm.items[fm.selectedIndex].name;
                        fm.statusMessage = "Copied: " + fm.clipboardName;
                    }
                } else if (pressed & XINPUT_GAMEPAD_Y) {
                    if (!fm.clipboardPath.empty() && !fm.currentPath.empty()) {
                        std::string dst = fm.currentPath;
                        if (f3nix_str_back(dst) != '\\') dst += '\\';
                        dst += fm.clipboardName;
                        if (FenixFileManager::CopyRecursive(fm.clipboardPath, dst)) {
                            fm.statusMessage = "Pasted: " + fm.clipboardName;
                            RefreshFileManager(fm);
                        } else {
                            fm.statusMessage = "Paste failed";
                        }
                    }
                } else if (pressed & XINPUT_GAMEPAD_BACK) {
                    // Safe 2-step delete confirmation (never delete on a single accidental RB press!)
                    static std::string pendingDeletePath;
                    static DWORD pendingDeleteExpire = 0;
                    if (!fm.items.empty() && !fm.currentPath.empty()) {
                        std::string target = fm.items[fm.selectedIndex].fullPath;
                        DWORD nowDel = GetTickCount();
                        if (pendingDeletePath == target && nowDel <= pendingDeleteExpire) {
                            if (FenixFileManager::DeleteEntry(target)) {
                                fm.statusMessage = "Deleted: " + fm.items[fm.selectedIndex].name;
                                RefreshFileManager(fm);
                            } else {
                                fm.statusMessage = "Delete failed";
                            }
                            pendingDeletePath.clear();
                        } else {
                            pendingDeletePath = target;
                            pendingDeleteExpire = nowDel + 4000;
                            fm.statusMessage = "Pressione BACK novamente em 4s para apagar: " + fm.items[fm.selectedIndex].name;
                        }
                    }
                }
            } else if (state.activeScreen == FenixUI::Screen::CloudBrowser) {
                FenixUI::CloudBrowserState& cb = state.cloudBrowser;
                if (cb.needsRescanAfterDownload && !cb.downloading) {
                    cb.needsRescanAfterDownload = false;
                    state.games = FenixScanner::ScanAllDefaultPaths();
                    FenixCache::SaveLibrary(state.games);
                    RefreshFiltered(state);
                }
                if (cb.pairingMode) {
                    static DWORD lastPollTick = 0;
                    DWORD nowTick = GetTickCount();
                    bool shouldPoll = ((pressed & XINPUT_GAMEPAD_A) != 0) || (nowTick - lastPollTick >= 3000);
                    if (pressed & XINPUT_GAMEPAD_B) {
                        cb.pairingMode = false;
                        cb.welcomeMode = false;
                        cb.statusMessage.clear();
                        state.activeScreen = FenixUI::Screen::Home;
                    } else if (pressed & XINPUT_GAMEPAD_X) {
                        cb.pairingMode = false;
                        cb.setupMode = true;
                        cb.setupCursor = 0;
                        cb.statusMessage.clear();
                    } else if (shouldPoll && !cb.pairPollToken.empty()) {
                        lastPollTick = nowTick;
                        FenixCloud::Client client(BuildCloudConfig(state.settings));
                        std::string resp;
                        if (client.FetchText("/api/pair/poll?token=" + cb.pairPollToken, resp) && !resp.empty()) {
                            while (!resp.empty() && (f3nix_str_back(resp) == '\n' || f3nix_str_back(resp) == '\r')) {
                                f3nix_str_pop_back(resp);
                            }
                            if (resp.compare(0, 7, "PAIRED|") == 0) {
                                std::size_t p1 = resp.find('|', 7);
                                std::string userTok = (p1 != std::string::npos) ? resp.substr(7, p1 - 7) : resp.substr(7);
                                state.settings.cloudToken = userTok;
                                state.settings.cloudEnabled = true;
                                state.settings.cloudPaired = true;
                                FenixConfig::Save(state.settings);
                                cb.pairingMode = false;
                                cb.welcomeMode = false;
                                cb.currentPath = "/";
                                RefreshCloudBrowser(cb, state.settings);
                                cb.statusMessage = "Sua nuvem pessoal foi conectada com sucesso!";
                                FenixAchievements::UnlockFenixAchievement("cloud_paired", state.achievementToast);
                                state.profileGamerscore = FenixAchievements::ReadProfileGamerscore() + FenixAchievements::GetFenixBonusGamerscore();
                            } else if (resp == "EXPIRED") {
                                cb.statusMessage = "Codigo expirado. Pressione B e tente novamente.";
                            }
                        }
                    }
                } else if (cb.welcomeMode) {
                    if (pressed & XINPUT_GAMEPAD_B) {
                        state.activeScreen = FenixUI::Screen::Home;
                    } else if (pressed & XINPUT_GAMEPAD_X) {
                        cb.welcomeMode = false;
                        cb.setupMode = true;
                        cb.setupCursor = 0;
                        cb.statusMessage.clear();
                    } else if (pressed & XINPUT_GAMEPAD_A) {
                        StartCloudPairing(cb, state.settings);
                    }
                } else if (cb.setupMode) {
                    if (pressed & XINPUT_GAMEPAD_B) {
                        if (state.settings.cloudPaired && cb.online) {
                            cb.setupMode = false;
                        } else {
                            StartCloudPairing(cb, state.settings);
                        }
                    } else if (pressed & XINPUT_GAMEPAD_DPAD_DOWN) {
                        cb.setupCursor = (cb.setupCursor + 1) % 5;
                    } else if (pressed & XINPUT_GAMEPAD_DPAD_UP) {
                        cb.setupCursor = (cb.setupCursor + 4) % 5;
                    } else if (pressed & XINPUT_GAMEPAD_A) {
                        if (cb.setupCursor == 0) {
                            std::string val;
                            if (PromptVirtualKeyboard(renderer, state, L"F3NIX Cloud", L"Digite o IP ou dominio da sua nuvem:",
                                                      state.settings.cloudHost, val)) {
                                state.settings.cloudHost = val;
                                FenixConfig::Save(state.settings);
                                cb.statusMessage = "Servidor atualizado: " + val;
                            }
                        } else if (cb.setupCursor == 1) {
                            char pbuf[16];
                            F3NIX_SNPRINTF(pbuf, sizeof(pbuf), "%d", state.settings.cloudPort);
                            std::string val;
                            if (PromptVirtualKeyboard(renderer, state, L"F3NIX Cloud", L"Digite a porta (ex: 80 ou 8080):",
                                                      std::string(pbuf), val)) {
                                int p = std::atoi(val.c_str());
                                if (p > 0 && p <= 65535) {
                                    state.settings.cloudPort = p;
                                    FenixConfig::Save(state.settings);
                                    cb.statusMessage = "Porta atualizada: " + val;
                                }
                            }
                        } else if (cb.setupCursor == 2) {
                            std::string val;
                            if (PromptVirtualKeyboard(renderer, state, L"F3NIX Cloud", L"Digite sua chave / token de acesso:",
                                                      state.settings.cloudToken, val)) {
                                state.settings.cloudToken = val;
                                FenixConfig::Save(state.settings);
                                cb.statusMessage = "Token salvo com seguranca.";
                            }
                        } else if (cb.setupCursor == 3) {
                            state.settings.cloudEnabled = true;
                            cb.currentPath = "/";
                            RefreshCloudBrowser(cb, state.settings);
                            if (cb.online) {
                                state.settings.cloudPaired = true;
                                FenixConfig::Save(state.settings);
                                cb.setupMode = false;
                                cb.welcomeMode = false;
                            } else {
                                cb.statusMessage = "Nao foi possivel conectar. Verifique servidor/porta/token.";
                            }
                        } else if (cb.setupCursor == 4) {
                            state.settings.cloudPaired = false;
                            FenixConfig::Save(state.settings);
                            cb.online = false;
                            cb.entries.clear();
                            cb.setupMode = false;
                            cb.welcomeMode = true;
                            cb.statusMessage = "Nuvem desconectada.";
                        }
                    }
                } else if (pressed & XINPUT_GAMEPAD_B) {
                    if (cb.currentPath == "/" || cb.currentPath.empty()) {
                        state.activeScreen = FenixUI::Screen::Home;
                    } else {
                        cb.currentPath = ParentRemotePath(cb.currentPath);
                        RefreshCloudBrowser(cb, state.settings);
                    }
                } else if (pressed & XINPUT_GAMEPAD_X) {
                    cb.setupMode = true;
                    cb.setupCursor = 0;
                    cb.statusMessage.clear();
                } else if (pressed & XINPUT_GAMEPAD_DPAD_DOWN) {
                    if (!cb.entries.empty() && cb.selectedIndex + 1 < static_cast<int>(cb.entries.size())) {
                        cb.selectedIndex++;
                        ClampListScroll(cb.selectedIndex, cb.scrollOffset);
                    }
                } else if (pressed & XINPUT_GAMEPAD_DPAD_UP) {
                    if (cb.selectedIndex > 0) {
                        cb.selectedIndex--;
                        ClampListScroll(cb.selectedIndex, cb.scrollOffset);
                    }
                } else if (pressed & XINPUT_GAMEPAD_Y) {
                    RefreshCloudBrowser(cb, state.settings);
                } else if (pressed & XINPUT_GAMEPAD_A) {
                    if (cb.online && !cb.entries.empty()) {
                        const FenixCloud::RemoteEntry& e = cb.entries[cb.selectedIndex];
                        std::string remoteFull = cb.currentPath;
                        if (remoteFull.empty() || f3nix_str_back(remoteFull) != '/') remoteFull += '/';
                        remoteFull += e.name;
                        if (e.isDirectory) {
                            cb.currentPath = remoteFull;
                            RefreshCloudBrowser(cb, state.settings);
                        } else if (!cb.downloading) {
                            FenixFileManager::CreateFolder("Hdd1:\\F3NIX\\Downloads");
                            CloudDownloadTask* task = new CloudDownloadTask();
                            task->cfg = BuildCloudConfig(state.settings);
                            task->remotePath = remoteFull;
                            task->localPath = "Hdd1:\\F3NIX\\Downloads\\" + e.name;
                            task->fileName = e.name;
                            task->uiState = &cb;
                            cb.downloading = true;
                            cb.downloadProgress = 0.0f;
                            cb.downloadName = e.name;
                            cb.statusMessage = "Downloading: " + e.name;
                            HANDLE hThread = CreateThread(NULL, 0, CloudDownloadThreadProc, task, 0, NULL);
                            if (hThread) {
                                CloseHandle(hThread);
                            } else {
                                delete task;
                                cb.downloading = false;
                                cb.statusMessage = "Download thread failed";
                            }
                        }
                    }
                }
            } else if (state.activeScreen == FenixUI::Screen::StreamPlay) {
                FenixUI::StreamPlayState& sp = state.streamPlay;
                if (sp.connected) {
                    streamClient.SendControllerState(
                        pad.Gamepad.wButtons,
                        pad.Gamepad.bLeftTrigger,
                        pad.Gamepad.bRightTrigger,
                        pad.Gamepad.sThumbLX,
                        pad.Gamepad.sThumbLY,
                        pad.Gamepad.sThumbRX,
                        pad.Gamepad.sThumbRY
                    );
                }
                if (pressed & XINPUT_GAMEPAD_B) {
                    if (sp.connected) {
                        streamClient.Disconnect();
                        sp.connected = false;
                        sp.statusMessage = FenixI18n::Tr(FenixI18n::Key::StreamIdle);
                    } else {
                        state.activeScreen = FenixUI::Screen::Home;
                    }
                } else if (!sp.connected && (pressed & XINPUT_GAMEPAD_DPAD_RIGHT)) {
                    sp.selectedPreset = (sp.selectedPreset + 1) % 4;
                } else if (!sp.connected && (pressed & XINPUT_GAMEPAD_DPAD_LEFT)) {
                    sp.selectedPreset = (sp.selectedPreset + 3) % 4;
                } else if (!sp.connected && (pressed & XINPUT_GAMEPAD_X)) {
                    std::string newIp;
                    if (PromptVirtualKeyboard(renderer, state, L"F3NIX Stream Play", L"Enter PC Host IP (e.g. 192.168.1.10):",
                                              sp.config.hostIp, newIp)) {
                        sp.config.hostIp = newIp;
                        state.settings.cloudHost = newIp;
                        FenixConfig::Save(state.settings);
                        sp.statusMessage = "Host IP updated: " + newIp;
                    }
                } else if (pressed & XINPUT_GAMEPAD_A) {
                    if (sp.connected) {
                        streamClient.Disconnect();
                        sp.connected = false;
                        sp.statusMessage = FenixI18n::Tr(FenixI18n::Key::StreamIdle);
                    } else {
                        if (streamClient.Connect(sp.config)) {
                            sp.connected = true;
                            sp.statusMessage = FenixI18n::Tr(FenixI18n::Key::StreamConnected);
                        } else {
                            sp.statusMessage = "Connection failed: " + sp.config.hostIp;
                        }
                    }
                }
            } else if (state.activeScreen == FenixUI::Screen::Settings) {
                FenixUI::SettingsScreenState& st = state.settingsScreen;
                static const int kCatItemCounts[6] = { 2, 1, 3, 4, 2, 1 };
                int itemCount = kCatItemCounts[st.categoryIndex % 6];
                if (st.taskRunning) {
                    // Gently advance indeterminate progress for scan/cloud tasks
                    if (st.taskProgress < 0.90f && st.taskProgress >= 0.25f && st.categoryIndex != 2) {
                        st.taskProgress += 0.004f;
                    }
                } else if (st.taskDone) {
                    if (pressed & (XINPUT_GAMEPAD_A | XINPUT_GAMEPAD_B)) {
                        RefreshFiltered(state);
                        renderer.InvalidateArtCache();
                        st.taskDone = false;
                    }
                } else if (pressed & XINPUT_GAMEPAD_B) {
                    if (st.focusInItems) {
                        st.focusInItems = false;
                    } else {
                        state.activeScreen = FenixUI::Screen::Home;
                    }
                } else if (pressed & XINPUT_GAMEPAD_LEFT_SHOULDER) {
                    st.categoryIndex = (st.categoryIndex + 5) % 6;
                    st.selectedIndex = 0;
                    st.statusMessage.clear();
                } else if (pressed & XINPUT_GAMEPAD_RIGHT_SHOULDER) {
                    st.categoryIndex = (st.categoryIndex + 1) % 6;
                    st.selectedIndex = 0;
                    st.statusMessage.clear();
                } else if (pressed & XINPUT_GAMEPAD_DPAD_LEFT) {
                    st.focusInItems = false;
                } else if (pressed & XINPUT_GAMEPAD_DPAD_RIGHT) {
                    st.focusInItems = true;
                } else if (pressed & XINPUT_GAMEPAD_DPAD_DOWN) {
                    if (st.focusInItems) {
                        st.selectedIndex = (st.selectedIndex + 1) % itemCount;
                    } else {
                        st.categoryIndex = (st.categoryIndex + 1) % 6;
                        st.selectedIndex = 0;
                        st.statusMessage.clear();
                    }
                } else if (pressed & XINPUT_GAMEPAD_DPAD_UP) {
                    if (st.focusInItems) {
                        st.selectedIndex = (st.selectedIndex + itemCount - 1) % itemCount;
                    } else {
                        st.categoryIndex = (st.categoryIndex + 5) % 6;
                        st.selectedIndex = 0;
                        st.statusMessage.clear();
                    }
                } else if (pressed & XINPUT_GAMEPAD_A) {
                    if (!st.focusInItems) {
                        st.focusInItems = true;
                    } else if (st.categoryIndex == 0 && st.selectedIndex == 0) {
                        FenixI18n::Language::Value nextLang = FenixI18n::CycleLanguage();
                        state.settings.language = FenixI18n::GetLanguageCode(nextLang);
                        FenixConfig::Save(state.settings);
                        st.statusMessage = std::string("Idioma: ") + FenixI18n::GetLanguageLabel(nextLang);
                    } else if (st.categoryIndex == 0 && st.selectedIndex == 1) {
                        state.settings.advancedMode = !state.settings.advancedMode;
                        FenixConfig::Save(state.settings);
                        st.statusMessage = state.settings.advancedMode ? "Modo Avancado ativado" : "Modo Normal ativado";
                    } else if (st.categoryIndex == 1 && st.selectedIndex == 0) {
                        state.settings.fanSpeedPercent = NextFanPreset(state.settings.fanSpeedPercent);
                        FenixSMC::SetFanSpeed(state.settings.fanSpeedPercent);
                        FenixConfig::Save(state.settings);
                        st.statusMessage = "Velocidade do cooler atualizada";
                    } else if (st.categoryIndex == 2 && st.selectedIndex == 0) {
                        st.taskRunning = true;
                        st.taskDone = false;
                        st.taskProgress = 0.05f;
                        st.taskTitle = "Atualizando Capas e Fundos HD...";
                        st.taskDetail = "Conectando ao F3NIX Cloud...";
                        SettingsAsyncTask* t = new SettingsAsyncTask();
                        t->kind = 0;
                        t->cfg = BuildCloudConfig(state.settings);
                        t->state = &state;
                        HANDLE h = CreateThread(NULL, 0, SettingsAsyncThreadProc, t, 0, NULL);
                        if (h) CloseHandle(h);
                        else { delete t; st.taskRunning = false; st.taskDone = true; st.taskSuccess = false; st.taskDetail = "Erro ao iniciar servico."; }
                    } else if (st.categoryIndex == 2 && st.selectedIndex == 1) {
                        st.taskRunning = true;
                        st.taskDone = false;
                        st.taskProgress = 0.12f;
                        st.taskTitle = "Reescaneando Biblioteca...";
                        st.taskDetail = "Procurando jogos e emuladores...";
                        SettingsAsyncTask* t = new SettingsAsyncTask();
                        t->kind = 1;
                        t->cfg = BuildCloudConfig(state.settings);
                        t->state = &state;
                        HANDLE h = CreateThread(NULL, 0, SettingsAsyncThreadProc, t, 0, NULL);
                        if (h) CloseHandle(h);
                        else { delete t; st.taskRunning = false; st.taskDone = true; st.taskSuccess = false; st.taskDetail = "Erro ao iniciar servico."; }
                    } else if (st.categoryIndex == 2 && st.selectedIndex == 2) {
                        state.activeScreen = FenixUI::Screen::Store;
                        StartAsyncStoreFetch(state.storeScreen, state.settings);
                    } else if (st.categoryIndex == 3 && st.selectedIndex == 0) {
                        state.settings.ftpEnabled = !state.settings.ftpEnabled;
                        FenixConfig::Save(state.settings);
                        st.statusMessage = state.settings.ftpEnabled ? "FTP ativado" : "FTP desativado";
                    } else if (st.categoryIndex == 3 && st.selectedIndex == 1) {
                        state.settings.webApiEnabled = !state.settings.webApiEnabled;
                        FenixConfig::Save(state.settings);
                        st.statusMessage = state.settings.webApiEnabled ? "Web API ativada" : "Web API desativada";
                    } else if (st.categoryIndex == 3 && st.selectedIndex == 2) {
                        FenixSystemLink::EnablePingPatch(st.launchCfg);
                        state.systemLink = FenixSystemLink::QueryStatus(st.launchCfg);
                        st.statusMessage = state.systemLink.summary;
                    } else if (st.categoryIndex == 3 && st.selectedIndex == 3) {
                        st.taskRunning = true;
                        st.taskDone = false;
                        st.taskProgress = 0.12f;
                        st.taskTitle = "Backup de Cloud Saves...";
                        st.taskDetail = "Preparando arquivos do perfil...";
                        SettingsAsyncTask* t = new SettingsAsyncTask();
                        t->kind = 2;
                        t->cfg = BuildCloudConfig(state.settings);
                        t->state = &state;
                        HANDLE h = CreateThread(NULL, 0, SettingsAsyncThreadProc, t, 0, NULL);
                        if (h) CloseHandle(h);
                        else { delete t; st.taskRunning = false; st.taskDone = true; st.taskSuccess = false; st.taskDetail = "Erro ao iniciar servico."; }
                    } else if (st.categoryIndex == 4 && st.selectedIndex == 0) {
                        st.launchCfg.liveblock = !st.launchCfg.liveblock;
                        std::string savePath = st.launchCfg.loadedPath.empty() ? "Hdd1:\\launch.ini" : st.launchCfg.loadedPath;
                        FenixDashlaunch::Save(st.launchCfg, savePath);
                        state.liveblockActive = st.launchCfg.liveblock;
                        st.statusMessage = st.launchCfg.liveblock ? "LiveBlock ativado" : "LiveBlock desativado";
                    } else if (st.categoryIndex == 4 && st.selectedIndex == 1) {
                        st.launchCfg.noupdater = !st.launchCfg.noupdater;
                        std::string savePath = st.launchCfg.loadedPath.empty() ? "Hdd1:\\launch.ini" : st.launchCfg.loadedPath;
                        FenixDashlaunch::Save(st.launchCfg, savePath);
                        st.statusMessage = st.launchCfg.noupdater ? "NoUpdater ativado" : "NoUpdater desativado";
                    } else if (st.categoryIndex == 5 && st.selectedIndex == 0) {
                        if (state.updateModal.info.available && !state.updateModal.installing) {
                            state.updateModal.installing = true;
                            state.updateModal.progress = 0.0f;
                            state.updateModal.statusMessage = "Baixando F3NIX " + state.updateModal.info.version + "...";
                            UpdateCheckTask* instTask = new UpdateCheckTask();
                            instTask->cfg = BuildCloudConfig(state.settings);
                            instTask->modal = &state.updateModal;
                            HANDLE hInst = CreateThread(NULL, 0, UpdateInstallThreadProc, instTask, 0, NULL);
                            if (hInst) CloseHandle(hInst);
                            else {
                                delete instTask;
                                state.updateModal.installing = false;
                                state.updateModal.statusMessage = "Falha ao iniciar atualizacao";
                            }
                        } else if (!state.updateModal.installing && !state.updateModal.checking) {
                            state.updateModal.checking = true;
                            state.updateModal.statusMessage = "Verificando servidor F3NIX...";
                            st.statusMessage.clear();
                            UpdateCheckTask* checkTask = new UpdateCheckTask();
                            checkTask->cfg = BuildCloudConfig(state.settings);
                            checkTask->modal = &state.updateModal;
                            checkTask->autoPopup = false;
                            HANDLE hUpd = CreateThread(NULL, 0, UpdateCheckThreadProc, checkTask, 0, NULL);
                            if (hUpd) CloseHandle(hUpd);
                            else {
                                delete checkTask;
                                state.updateModal.checking = false;
                                state.updateModal.statusMessage = "Falha ao iniciar verificacao.";
                            }
                        }
                    }
                }
            } else if (state.activeScreen == FenixUI::Screen::Store) {
                FenixUI::StoreScreenState& ss = state.storeScreen;
                bool hasRows = !ss.rows.empty() && ss.selectedRow < static_cast<int>(ss.rows.size());
                if (ss.installRunning) {
                    // Wait while background install updates progress bar smoothly
                } else if (ss.installDone) {
                    if (pressed & (XINPUT_GAMEPAD_A | XINPUT_GAMEPAD_B)) {
                        if (ss.installSuccess) {
                            FenixAchievements::UnlockFenixAchievement("store_install", state.achievementToast);
                            state.profileGamerscore = FenixAchievements::ReadProfileGamerscore() + FenixAchievements::GetFenixBonusGamerscore();
                            state.games = FenixScanner::ScanAllDefaultPaths();
                            FenixCache::SaveLibrary(state.games);
                            RefreshFiltered(state);
                            BuildStoreRows(ss, state.games);
                            if (state.settings.cloudEnabled && !state.settings.cloudHost.empty()) {
                                CoverScrapeTask* scrapeTask = new CoverScrapeTask();
                                scrapeTask->cfg = BuildCloudConfig(state.settings);
                                scrapeTask->gamesCopy = state.games;
                                HANDLE hScrape = CreateThread(NULL, 0, CoverScrapeThreadProc, scrapeTask, 0, NULL);
                                if (hScrape) CloseHandle(hScrape);
                                else delete scrapeTask;
                            }
                        }
                        ss.installDone = false;
                        ss.detailOpen = false;
                    }
                } else if (ss.detailOpen) {
                    if (pressed & XINPUT_GAMEPAD_B) {
                        ss.detailOpen = false;
                    } else if (pressed & (XINPUT_GAMEPAD_X | XINPUT_GAMEPAD_A)) {
                        if (hasRows) {
                            const FenixUI::StoreRow& row = ss.rows[ss.selectedRow];
                            if (!row.items.empty() && row.selectedCol < static_cast<int>(row.items.size())) {
                                const FenixStore::StorePackage& pkg = row.items[row.selectedCol];
                                if ((pressed & XINPUT_GAMEPAD_A) && IsStorePkgInstalled(pkg)) {
                                    FenixLauncher::LaunchXex(FenixStore::ResolvePackageLaunchXex(pkg));
                                } else {
                                    ss.installRunning = true;
                                    ss.installDone = false;
                                    ss.installProgress = 0.02f;
                                    ss.installName = pkg.name;
                                    ss.installSizeLabel = pkg.sizeLabel;
                                    ss.installStatusDetail = "Iniciando download...";
                                    ss.installResult.clear();
                                    StoreInstallTask* it = new StoreInstallTask();
                                    it->cfg = BuildCloudConfig(state.settings);
                                    it->pkg = pkg;
                                    it->state = &state;
                                    HANDLE h = CreateThread(NULL, 0, StoreInstallThreadProc, it, 0, NULL);
                                    if (h) CloseHandle(h);
                                    else { delete it; ss.installRunning = false; ss.installDone = true; ss.installSuccess = false; ss.installResult = "Erro ao iniciar download."; }
                                }
                            }
                        }
                    }
                } else {
                    if (pressed & XINPUT_GAMEPAD_B) {
                        state.activeScreen = FenixUI::Screen::Home;
                    } else if (pressed & XINPUT_GAMEPAD_DPAD_DOWN) {
                        if (!ss.rows.empty()) {
                            int nr = static_cast<int>(ss.rows.size());
                            if (ss.selectedRow + 1 < nr) ss.selectedRow++;
                            if (ss.selectedRow >= ss.scrollRow + 2) ss.scrollRow = ss.selectedRow - 1;
                        }
                    } else if (pressed & XINPUT_GAMEPAD_DPAD_UP) {
                        if (ss.selectedRow > 0) {
                            ss.selectedRow--;
                            if (ss.selectedRow < ss.scrollRow) ss.scrollRow = ss.selectedRow;
                        }
                    } else if (pressed & XINPUT_GAMEPAD_DPAD_RIGHT) {
                        if (hasRows) {
                            FenixUI::StoreRow& row = ss.rows[ss.selectedRow];
                            int n = static_cast<int>(row.items.size());
                            if (n > 0) {
                                row.selectedCol = (row.selectedCol + 1) % n;
                                if (row.selectedCol < row.scrollCol) row.scrollCol = row.selectedCol;
                                if (row.selectedCol >= row.scrollCol + 3) row.scrollCol = row.selectedCol - 2;
                            }
                        }
                    } else if (pressed & XINPUT_GAMEPAD_DPAD_LEFT) {
                        if (hasRows) {
                            FenixUI::StoreRow& row = ss.rows[ss.selectedRow];
                            int n = static_cast<int>(row.items.size());
                            if (n > 0) {
                                row.selectedCol = (row.selectedCol + n - 1) % n;
                                if (row.selectedCol < row.scrollCol) row.scrollCol = row.selectedCol;
                                if (row.selectedCol >= row.scrollCol + 3) row.scrollCol = row.selectedCol - 2;
                            }
                        }
                    } else if (pressed & XINPUT_GAMEPAD_A) {
                        if (hasRows && !ss.rows[ss.selectedRow].items.empty()) {
                            const FenixUI::StoreRow& row = ss.rows[ss.selectedRow];
                            const FenixStore::StorePackage& pkg = row.items[row.selectedCol];
                            if (IsStorePkgInstalled(pkg)) {
                                FenixLauncher::LaunchXex(FenixStore::ResolvePackageLaunchXex(pkg));
                            } else {
                                ss.detailOpen = true;
                            }
                        }
                    } else if (pressed & XINPUT_GAMEPAD_X) {
                        if (hasRows) {
                            const FenixUI::StoreRow& row = ss.rows[ss.selectedRow];
                            if (!row.items.empty() && row.selectedCol < static_cast<int>(row.items.size())) {
                                const FenixStore::StorePackage& pkg = row.items[row.selectedCol];
                                ss.installRunning = true;
                                ss.installDone = false;
                                ss.installProgress = 0.02f;
                                ss.installName = pkg.name;
                                ss.installSizeLabel = pkg.sizeLabel;
                                ss.installStatusDetail = "Iniciando download...";
                                ss.installResult.clear();
                                StoreInstallTask* it = new StoreInstallTask();
                                it->cfg = BuildCloudConfig(state.settings);
                                it->pkg = pkg;
                                it->state = &state;
                                HANDLE h = CreateThread(NULL, 0, StoreInstallThreadProc, it, 0, NULL);
                                if (h) CloseHandle(h);
                                else { delete it; ss.installRunning = false; ss.installDone = true; ss.installSuccess = false; ss.installResult = "Erro ao iniciar download."; }
                            }
                        }
                    }
                }
            } else if (state.activeScreen == FenixUI::Screen::FenixTV) {
                FenixUI::FenixTVState& tv = state.fenixTV;
                int total = static_cast<int>(tv.filteredIndices.size());
                if (tv.playerOpen) {
                    if (pressed != 0) tv.osdFrames = 240;
                    if (pressed & XINPUT_GAMEPAD_B) {
                        tv.playerOpen = false;
                        tv.playerPaused = false;
                        FenixTvAudio::Stop();
                    } else if (pressed & XINPUT_GAMEPAD_A) {
                        tv.playerPaused = !tv.playerPaused;
                        FenixTvAudio::SetPaused(tv.playerPaused);
                    } else if (pressed & XINPUT_GAMEPAD_Y) {
                        tv.qualityIndex = (tv.qualityIndex + 1) % 3;
                    } else if (pressed & XINPUT_GAMEPAD_X) {
                        tv.subtitlesOn = !tv.subtitlesOn;
                    } else if (pressed & XINPUT_GAMEPAD_START) {
                        tv.audioTrackIndex = (tv.audioTrackIndex + 1) % 2;
                    } else if (pressed & XINPUT_GAMEPAD_DPAD_RIGHT) {
                        tv.speedIndex = (tv.speedIndex + 1) % 3;
                    } else if (pressed & XINPUT_GAMEPAD_DPAD_LEFT) {
                        tv.speedIndex = (tv.speedIndex + 2) % 3;
                    } else if (((pressed & XINPUT_GAMEPAD_RIGHT_SHOULDER) || (pressed & XINPUT_GAMEPAD_DPAD_DOWN)) && total > 0) {
                        tv.selectedIndex = (tv.selectedIndex + 1) % total;
                        const FenixUI::FenixTVChannel& nextCh = tv.allChannels[tv.filteredIndices[tv.selectedIndex]];
                        tv.playingChannelId = nextCh.id;
                        tv.playingChannelName = nextCh.name;
                        tv.osdFrames = 240;
                        tv.frameSeq = 0;
                        FenixTvAudio::SwitchChannel(nextCh.id);
                    } else if (((pressed & XINPUT_GAMEPAD_LEFT_SHOULDER) || (pressed & XINPUT_GAMEPAD_DPAD_UP)) && total > 0) {
                        tv.selectedIndex = (tv.selectedIndex + total - 1) % total;
                        const FenixUI::FenixTVChannel& prevCh = tv.allChannels[tv.filteredIndices[tv.selectedIndex]];
                        tv.playingChannelId = prevCh.id;
                        tv.playingChannelName = prevCh.name;
                        tv.osdFrames = 240;
                        tv.frameSeq = 0;
                        FenixTvAudio::SwitchChannel(prevCh.id);
                    }
                } else if (pressed & XINPUT_GAMEPAD_B) {
                    state.activeScreen = FenixUI::Screen::Home;
                } else if (pressed & XINPUT_GAMEPAD_X) {
                    if (total > 0 && tv.selectedIndex < total) {
                        FenixUI::FenixTVChannel& ch = tv.allChannels[tv.filteredIndices[tv.selectedIndex]];
                        ch.favorite = !ch.favorite;
                        tv.statusMessage = ch.favorite
                            ? ("Adicionado aos favoritos: " + ch.name)
                            : ("Removido dos favoritos: " + ch.name);
                    }
                } else if (pressed & XINPUT_GAMEPAD_DPAD_DOWN) {
                    if (total > 0 && tv.selectedIndex + 1 < total) {
                        tv.selectedIndex++;
                        if (tv.selectedIndex >= tv.scrollOffset + 8) tv.scrollOffset = tv.selectedIndex - 7;
                    }
                } else if (pressed & XINPUT_GAMEPAD_DPAD_UP) {
                    if (tv.selectedIndex > 0) {
                        tv.selectedIndex--;
                        if (tv.selectedIndex < tv.scrollOffset) tv.scrollOffset = tv.selectedIndex;
                    }
                } else if (pressed & XINPUT_GAMEPAD_RIGHT_SHOULDER) {
                    if (!tv.categories.empty()) {
                        tv.activeCategoryIndex = (tv.activeCategoryIndex + 1) % static_cast<int>(tv.categories.size());
                        RefreshFenixTVFilter(tv);
                    }
                } else if (pressed & XINPUT_GAMEPAD_LEFT_SHOULDER) {
                    if (!tv.categories.empty()) {
                        int nc = static_cast<int>(tv.categories.size());
                        tv.activeCategoryIndex = (tv.activeCategoryIndex + nc - 1) % nc;
                        RefreshFenixTVFilter(tv);
                    }
                } else if (pressed & XINPUT_GAMEPAD_Y) {
                    StartAsyncTvFetch(tv, state.settings);
                } else if (pressed & XINPUT_GAMEPAD_A) {
                    if (total > 0 && tv.selectedIndex < total) {
                        LaunchFenixTVChannel(tv, state.settings, tv.allChannels[tv.filteredIndices[tv.selectedIndex]]);
                    }
                }
            } else if (state.activeScreen == FenixUI::Screen::EmulatorHub) {
                FenixUI::EmulatorHubState& eh = state.emulatorHub;
                if (pressed & XINPUT_GAMEPAD_B) {
                    state.activeScreen = FenixUI::Screen::Home;
                } else if (pressed & XINPUT_GAMEPAD_DPAD_DOWN) {
                    if (!eh.emulators.empty() && eh.selectedIndex + 1 < static_cast<int>(eh.emulators.size())) {
                        eh.selectedIndex++;
                        ClampListScroll(eh.selectedIndex, eh.scrollOffset);
                    }
                } else if (pressed & XINPUT_GAMEPAD_DPAD_UP) {
                    if (eh.selectedIndex > 0) {
                        eh.selectedIndex--;
                        ClampListScroll(eh.selectedIndex, eh.scrollOffset);
                    }
                } else if (pressed & XINPUT_GAMEPAD_Y) {
                    eh.emulators = FenixEmulators::ScanInstalledEmulators();
                    eh.selectedIndex = 0;
                    eh.scrollOffset = 0;
                    eh.statusMessage = "Emulators rescanned";
                } else if (pressed & XINPUT_GAMEPAD_A) {
                    if (!eh.emulators.empty()) {
                        const FenixEmulators::EmulatorProfile& emu = eh.emulators[eh.selectedIndex];
                        if (emu.installed) {
                            FenixEmulators::LaunchEmulator(emu);
                        } else {
                            eh.statusMessage = "Not installed: Emuladores\\" + emu.folderName + "\\" + emu.xexName;
                        }
                    }
                }
            } else if (state.deleteInProgress) {
                // Smoothly animate progress bar while delete thread runs
                if (state.deleteProgress < 0.88f) {
                    state.deleteProgress += 0.012f;
                }
            } else if (state.deleteDone) {
                if (pressed & (XINPUT_GAMEPAD_A | XINPUT_GAMEPAD_B)) {
                    if (state.deleteSuccess) {
                        state.games = FenixScanner::ScanAllDefaultPaths();
                        FenixCache::SaveLibrary(state.games);
                        RefreshFiltered(state);
                    }
                    state.deleteDone = false;
                    state.deleteConfirmOpen = false;
                }
            } else if (state.deleteConfirmOpen) {
                if (pressed & XINPUT_GAMEPAD_B) {
                    state.deleteConfirmOpen = false;
                } else if (pressed & XINPUT_GAMEPAD_A) {
                    if (!state.filteredIndices.empty()) {
                        int idx = state.filteredIndices[state.selectedIndex];
                        state.deleteConfirmOpen = false;
                        state.deleteInProgress = true;
                        state.deleteDone = false;
                        state.deleteSuccess = false;
                        state.deleteProgress = 0.12f;
                        state.deleteTargetTitle = state.games[idx].title;
                        DeleteGameTask* dt = new DeleteGameTask();
                        dt->game = state.games[idx];
                        dt->state = &state;
                        HANDLE hDel = CreateThread(NULL, 0, DeleteGameThreadProc, dt, 0, NULL);
                        if (hDel) CloseHandle(hDel);
                        else {
                            delete dt;
                            state.deleteInProgress = false;
                            state.deleteDone = true;
                            state.deleteSuccess = false;
                            state.deleteResultMessage = "Erro ao iniciar thread de desinstalacao.";
                        }
                    } else {
                        state.deleteConfirmOpen = false;
                    }
                }
            } else if (state.achievementsModalOpen) {
                if (pressed & (XINPUT_GAMEPAD_B | XINPUT_GAMEPAD_A)) {
                    state.achievementsModalOpen = false;
                } else if (pressed & XINPUT_GAMEPAD_DPAD_DOWN) {
                    int total = static_cast<int>(state.achievementsModalData.items.size());
                    if (state.achievementsScroll + 6 < total) state.achievementsScroll++;
                } else if (pressed & XINPUT_GAMEPAD_DPAD_UP) {
                    if (state.achievementsScroll > 0) state.achievementsScroll--;
                }
            } else if (state.quickMenuOpen) {
                if (pressed & (XINPUT_GAMEPAD_B | XINPUT_GAMEPAD_START)) {
                    state.quickMenuOpen = false;
                } else if (pressed & XINPUT_GAMEPAD_DPAD_DOWN) {
                    state.quickMenuCursor = (state.quickMenuCursor + 1) % 6;
                } else if (pressed & XINPUT_GAMEPAD_DPAD_UP) {
                    state.quickMenuCursor = (state.quickMenuCursor + 5) % 6;
                } else if (pressed & XINPUT_GAMEPAD_A) {
                    if (state.quickMenuCursor == 0 && !state.filteredIndices.empty()) {
                        // Edit game name via native Xbox 360 Virtual Keyboard
                        int idx = state.filteredIndices[state.selectedIndex];
                        std::string newName;
                        if (PromptVirtualKeyboard(renderer, state, L"Editar Nome do Jogo", L"Digite o nome correto do jogo:", state.games[idx].title, newName) && !newName.empty()) {
                            state.games[idx].title = newName;
                            FenixCache::SaveLibrary(state.games);
                        }
                        state.quickMenuOpen = false;
                    } else if (state.quickMenuCursor == 1 && !state.filteredIndices.empty()) {
                        // Force re-download HD cover & backdrop for this game
                        int idx = state.filteredIndices[state.selectedIndex];
                        FenixScanner::GameEntry& g = state.games[idx];
                        if (!g.titleId.empty()) {
                            DeleteFileA(("game:\\Assets\\Covers\\" + g.titleId + ".jpg").c_str());
                            DeleteFileA(("game:\\Assets\\Backdrops\\" + g.titleId + ".jpg").c_str());
                        }
                        g.coverPath.clear();
                        g.bgPath.clear();
                        CoverScrapeTask* oneTask = new CoverScrapeTask();
                        oneTask->cfg = BuildCloudConfig(state.settings);
                        oneTask->gamesCopy.push_back(g);
                        HANDLE hOne = CreateThread(NULL, 0, CoverScrapeThreadProc, oneTask, 0, NULL);
                        if (hOne) CloseHandle(hOne);
                        else delete oneTask;
                        state.quickMenuOpen = false;
                    } else if (state.quickMenuCursor == 2 && !state.filteredIndices.empty()) {
                        // Hide game/app persistently (game:\hidden.txt)
                        int idx = state.filteredIndices[state.selectedIndex];
                        HideGameForever(state.games[idx]);
                        RefreshFiltered(state);
                        state.quickMenuOpen = false;
                    } else if (state.quickMenuCursor == 3) {
                        // Open System Settings screen
                        state.settingsScreen.launchCfg = FenixDashlaunch::LoadAuto();
                        state.settingsScreen.categoryIndex = 0;
                        state.settingsScreen.selectedIndex = 0;
                        state.settingsScreen.statusMessage.clear();
                        state.quickMenuOpen = false;
                        state.activeScreen = FenixUI::Screen::Settings;
                    } else if (state.quickMenuCursor == 4) {
                        // Open Achievements modal (real offline Xbox 360 profile GPD or F3NIX achievements)
                        state.quickMenuOpen = false;
                        state.achievementsScroll = 0;
                        FenixAchievements::GameAchievementSummary sum;
                        if (!state.filteredIndices.empty()) {
                            const FenixScanner::GameEntry& g = state.games[state.filteredIndices[state.selectedIndex]];
                            state.achievementsModalTitle = g.title;
                            if (!g.titleId.empty()) {
                                sum = FenixAchievements::ReadGameAchievements(g.titleId);
                            }
                        }
                        if (sum.items.empty()) {
                            state.achievementsModalTitle = "F3NIX Dashboard";
                            sum.items = FenixAchievements::GetFenixAchievements();
                            sum.totalCount = static_cast<int>(sum.items.size());
                            for (std::size_t ai = 0; ai < sum.items.size(); ++ai) {
                                sum.totalG += sum.items[ai].gamerscore;
                                if (sum.items[ai].unlocked) {
                                    sum.unlockedCount++;
                                    sum.earnedG += sum.items[ai].gamerscore;
                                }
                            }
                        }
                        state.achievementsModalData = sum;
                        state.achievementsModalOpen = true;
                    } else if (state.quickMenuCursor == 5 && !state.filteredIndices.empty()) {
                        // Uninstall game (confirmation dialog)
                        state.quickMenuOpen = false;
                        state.deleteConfirmOpen = true;
                    }
                }
            } else {
                if (pressed & XINPUT_GAMEPAD_DPAD_DOWN) {
                    state.focusQuickStrip = true;
                } else if (pressed & XINPUT_GAMEPAD_DPAD_UP) {
                    state.focusQuickStrip = false;
                } else if (state.focusQuickStrip) {
                    if (pressed & XINPUT_GAMEPAD_DPAD_RIGHT) {
                        state.quickStripIndex = (state.quickStripIndex + 1) % 6;
                    }
                    if (pressed & XINPUT_GAMEPAD_DPAD_LEFT) {
                        state.quickStripIndex = (state.quickStripIndex + 5) % 6;
                    }
                    if (pressed & XINPUT_GAMEPAD_A) {
                        if (state.quickStripIndex == 0) {
                            state.activeScreen = FenixUI::Screen::Store;
                            StartAsyncStoreFetch(state.storeScreen, state.settings);
                        } else if (state.quickStripIndex == 1) {
                            state.activeScreen = FenixUI::Screen::FenixTV;
                            StartAsyncTvFetch(state.fenixTV, state.settings);
                        } else if (state.quickStripIndex == 2) {
                            FenixOrbita::Launch();
                        } else if (state.quickStripIndex == 3) {
                            state.cloudBrowser.currentPath = "/";
                            state.cloudBrowser.statusMessage.clear();
                            state.cloudBrowser.setupMode = false;
                            state.cloudBrowser.setupCursor = 0;
                            if (state.settings.cloudPaired) {
                                state.cloudBrowser.welcomeMode = false;
                                state.cloudBrowser.pairingMode = false;
                                RefreshCloudBrowser(state.cloudBrowser, state.settings);
                            } else {
                                StartCloudPairing(state.cloudBrowser, state.settings);
                            }
                            state.activeScreen = FenixUI::Screen::CloudBrowser;
                        } else if (state.quickStripIndex == 4) {
                            state.fileManager.activeDriveIndex = 0;
                            state.fileManager.currentPath = "Hdd1:\\";
                            state.fileManager.statusMessage.clear();
                            RefreshFileManager(state.fileManager);
                            state.activeScreen = FenixUI::Screen::FileManager;
                        } else if (state.quickStripIndex == 5) {
                            state.settingsScreen.launchCfg = FenixDashlaunch::LoadAuto();
                            state.settingsScreen.categoryIndex = 0;
                            state.settingsScreen.selectedIndex = 0;
                            state.settingsScreen.statusMessage.clear();
                            state.activeScreen = FenixUI::Screen::Settings;
                        }
                    }
                } else {
                    if ((pressed & XINPUT_GAMEPAD_DPAD_RIGHT) && !state.filteredIndices.empty()) {
                        state.selectedIndex = (state.selectedIndex + 1) % static_cast<int>(state.filteredIndices.size());
                    }
                    if ((pressed & XINPUT_GAMEPAD_DPAD_LEFT) && !state.filteredIndices.empty()) {
                        int n = static_cast<int>(state.filteredIndices.size());
                        state.selectedIndex = (state.selectedIndex + n - 1) % n;
                    }
                    if (pressed & XINPUT_GAMEPAD_RIGHT_SHOULDER) {
                        int next = (static_cast<int>(state.activeCategory) + 1) %
                                   static_cast<int>(FenixScanner::Category::Count);
                        state.activeCategory = static_cast<FenixScanner::Category::Value>(next);
                        state.settings.lastCategory = next;
                        FenixConfig::Save(state.settings);
                        RefreshFiltered(state);
                    }
                    if (pressed & XINPUT_GAMEPAD_LEFT_SHOULDER) {
                        int count = static_cast<int>(FenixScanner::Category::Count);
                        int prev = (static_cast<int>(state.activeCategory) + count - 1) % count;
                        state.activeCategory = static_cast<FenixScanner::Category::Value>(prev);
                        state.settings.lastCategory = prev;
                        FenixConfig::Save(state.settings);
                        RefreshFiltered(state);
                    }
                    if (pressed & XINPUT_GAMEPAD_Y) {
                        if (state.activeCategory == FenixScanner::Category::AppsAndEmus &&
                            state.emulatorGroups.size() > 1) {
                            state.activeEmulatorGroup =
                                (state.activeEmulatorGroup + 1) % static_cast<int>(state.emulatorGroups.size());
                            state.selectedIndex = 0;
                            RefreshFiltered(state);
                        }
                    }
                    if (pressed & XINPUT_GAMEPAD_X) {
                        state.optBtnPressFrames = 8;
                        if (state.activeCategory == FenixScanner::Category::FenixPlay) {
                            FenixCloud::CloudConfig playCfg = BuildCloudConfig(state.settings);
                            FenixCloudPlay::StartPairing(playCfg, state.fenixPlay.pairCode, state.fenixPlay.pairUrl);
                            state.fenixPlay.statusMessage = "Digite o código no celular ou PC e pressione A para verificar.";
                            state.fenixPlay.pairOpen = true;
                        } else {
                            state.quickMenuOpen = true;
                            state.quickMenuCursor = 0;
                        }
                    }
                    if (pressed & XINPUT_GAMEPAD_START) {
                        state.settingsScreen.launchCfg = FenixDashlaunch::LoadAuto();
                        state.settingsScreen.categoryIndex = 0;
                        state.settingsScreen.selectedIndex = 0;
                        state.settingsScreen.statusMessage.clear();
                        state.activeScreen = FenixUI::Screen::Settings;
                    }
                    if (pressed & XINPUT_GAMEPAD_A) {
                        if (!state.filteredIndices.empty()) {
                            state.playBtnPressFrames = 8;
                            int idx = state.filteredIndices[state.selectedIndex];
                            const FenixScanner::GameEntry& g = state.games[idx];
                            if (g.type == FenixScanner::GameType::CloudPlay) {
                                if (g.execPath.compare(0, 9, "orbita://") == 0) {
                                    FenixOrbita::LaunchGame(g.execPath.substr(9));
                                } else {
                                    FenixCloud::CloudConfig playCfg = BuildCloudConfig(state.settings);
                                    if (!state.fenixPlay.paired) {
                                        FenixCloudPlay::StartPairing(playCfg, state.fenixPlay.pairCode, state.fenixPlay.pairUrl);
                                        state.fenixPlay.statusMessage = "Vincule sua conta Microsoft uma única vez para jogar na nuvem.";
                                        state.fenixPlay.pairOpen = true;
                                    } else {
                                        std::string gid = (g.execPath.compare(0, 8, "cloud://") == 0) ? g.execPath.substr(8) : g.titleId;
                                        state.fenixPlay.activeGameId = gid;
                                        state.fenixPlay.activeGameTitle = g.title;
                                        FenixCloudPlay::StartSession(playCfg, gid, state.fenixPlay.relayHost);
                                        state.fenixPlay.sessionOpen = true;
                                    }
                                }
                            } else {
                                state.playtime.RecordLaunch(g.titleId.empty() ? g.title : g.titleId);
                                state.playtime.Save();
                                if (state.settings.cloudEnabled && !g.titleId.empty()) {
                                    FenixCloudSaves::BackupTitleSaves(BuildCloudConfig(state.settings), g.titleId);
                                }
                                FenixLauncher::LaunchXex(g.execPath);
                            }
                        }
                    }
                    if (pressed & XINPUT_GAMEPAD_BACK) {
                        FenixLauncher::ReturnToNXE();
                        running = false;
                    }
                }
            }
        }
#else
        running = false;
#endif

        float targetScroll = state.selectedIndex * (FenixTheme::TILE_IDLE_SIZE + FenixTheme::TILE_GAP);
        if (targetScroll < 0.0f) targetScroll = 0.0f;
        state.scrollOffset += (targetScroll - state.scrollOffset) * 0.18f;

        renderer.RenderFrame(state);
        frameCount++;
    }

    if (streamClient.IsConnected()) {
        streamClient.Disconnect();
    }
    webApi.Stop();
    ftpServer.Stop();
    renderer.Shutdown();
    ShutdownNetworkStack();
    return 0;
}
