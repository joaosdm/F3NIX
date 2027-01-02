#pragma once

#include "achievements.h"
#include "cloud_client.h"
#include "config.h"
#include "emulator_hub.h"
#include "file_manager.h"
#include "launch_ini.h"
#include "playtime.h"
#include "scanner.h"
#include "smc.h"
#include "store.h"
#include "stream_play.h"
#include "system_link.h"
#include "updater.h"
#include "user_profile.h"
#include <string>
#include <vector>

namespace FenixUI {

struct Screen {
    enum Value {
        Home = 0,
        FileManager,
        CloudBrowser,
        StreamPlay,
        Settings,
        EmulatorHub,
        Store,
        FenixTV
    };
};

struct FenixTVChannel {
    std::string id;
    std::string name;
    std::string category;
    std::string status;
    std::string description;
    std::string streamUrl;
    bool favorite;

    FenixTVChannel() : favorite(false) {}
};

struct FenixTVState {
    std::vector<FenixTVChannel> allChannels;
    std::vector<int> filteredIndices;
    std::vector<std::string> categories;
    int activeCategoryIndex;
    int selectedIndex;
    int scrollOffset;
    bool online;
    std::string statusMessage;

    // Native fullscreen in-app video player state
    bool playerOpen;
    bool playerPaused;
    bool playerThreadRunning;
    int qualityIndex;     // 0=360p, 1=480p, 2=720p
    int speedIndex;       // 0=1.0x, 1=1.5x, 2=2.0x
    bool subtitlesOn;
    int audioTrackIndex;  // 0=PT-BR, 1=Original
    int osdFrames;
    uint32_t frameSeq;
    std::string playingChannelId;
    std::string playingChannelName;

    FenixTVState()
        : activeCategoryIndex(0), selectedIndex(0), scrollOffset(0), online(false),
          playerOpen(false), playerPaused(false), playerThreadRunning(false),
          qualityIndex(0), speedIndex(0), subtitlesOn(true), audioTrackIndex(0),
          osdFrames(0), frameSeq(0) {}
};

struct StoreRow {
    std::string title;
    std::vector<FenixStore::StorePackage> items;
    int selectedCol;
    int scrollCol;

    StoreRow() : selectedCol(0), scrollCol(0) {}
};

struct StoreScreenState {
    std::vector<FenixStore::StorePackage> allPackages;
    std::vector<StoreRow> rows;
    int selectedRow;
    int scrollRow;
    bool detailOpen;
    std::string statusMessage;

    // Async 1-click install progress modal
    bool installRunning;
    bool installDone;
    bool installSuccess;
    float installProgress;
    std::string installName;
    std::string installSizeLabel;
    std::string installStatusDetail;
    std::string installResult;

    StoreScreenState()
        : selectedRow(0), scrollRow(0), detailOpen(false),
          installRunning(false), installDone(false), installSuccess(false), installProgress(0.0f) {}
};

struct EmulatorHubState {
    std::vector<FenixEmulators::EmulatorProfile> emulators;
    int selectedIndex;
    int scrollOffset;
    std::string statusMessage;

    EmulatorHubState() : selectedIndex(0), scrollOffset(0) {}
};

struct SettingsScreenState {
    int categoryIndex; // 0=General, 1=Health, 2=Library, 3=Network&Cloud, 4=Security&About, 5=Updates
    int selectedIndex;
    bool focusInItems; // false = left sidebar categories, true = right pane items
    FenixDashlaunch::LaunchConfig launchCfg;
    std::string statusMessage;

    // Async background service task feedback (zero UI freeze!)
    bool taskRunning;
    bool taskDone;
    bool taskSuccess;
    float taskProgress;
    std::string taskTitle;
    std::string taskDetail;

    SettingsScreenState()
        : categoryIndex(0), selectedIndex(0), focusInItems(false),
          taskRunning(false), taskDone(false), taskSuccess(true), taskProgress(0.0f) {}
};

struct FileManagerState {
    int activeDriveIndex; // 0=Hdd1, 1=Usb0, 2=HddX
    std::string currentPath;
    std::vector<FenixFileManager::FileItem> items;
    int selectedIndex;
    int scrollOffset;
    uint64_t driveFreeBytes;
    uint64_t driveTotalBytes;
    std::string clipboardPath;
    std::string clipboardName;
    std::string statusMessage;

    FileManagerState()
        : activeDriveIndex(0), selectedIndex(0), scrollOffset(0),
          driveFreeBytes(0), driveTotalBytes(0) {}
};

struct CloudBrowserState {
    std::string currentPath;
    std::vector<FenixCloud::RemoteEntry> entries;
    int selectedIndex;
    int scrollOffset;
    bool online;
    bool welcomeMode;
    bool pairingMode;
    bool setupMode;
    int setupCursor; // 0=Host, 1=Port, 2=Token, 3=Connect, 4=Disconnect
    std::string pairCode;
    std::string pairPollToken;
    std::string pairUrl;
    bool downloading;
    bool needsRescanAfterDownload;
    float downloadProgress;
    std::string downloadName;
    std::string statusMessage;

    CloudBrowserState()
        : currentPath("/"), selectedIndex(0), scrollOffset(0),
          online(false), welcomeMode(true), pairingMode(false), setupMode(false), setupCursor(0),
          downloading(false), needsRescanAfterDownload(false), downloadProgress(0.0f) {}
};

struct StreamPlayState {
    FenixStreamPlay::StreamConfig config;
    bool connected;
    int selectedPreset;
    std::string statusMessage;

    StreamPlayState() : connected(false), selectedPreset(0) {}
};

struct UpdateModalState {
    bool open;
    bool checking;
    bool installing;
    float progress;
    FenixUpdater::UpdateInfo info;
    std::string statusMessage;

    UpdateModalState() : open(false), checking(false), installing(false), progress(0.0f) {}
};

struct FenixPlayModalState {
    bool pairOpen;
    bool sessionOpen;
    bool paired;
    std::string gamertag;
    std::string pairCode;
    std::string pairUrl;
    std::string relayHost;
    std::string activeGameId;
    std::string activeGameTitle;
    std::string statusMessage;

    FenixPlayModalState() : pairOpen(false), sessionOpen(false), paired(false) {}
};

struct AppState {
    Screen::Value activeScreen;
    bool focusQuickStrip;
    int quickStripIndex;

    std::vector<FenixScanner::GameEntry> games;
    std::vector<int> filteredIndices;
    std::vector<std::string> emulatorGroups;
    int activeEmulatorGroup;
    FenixScanner::Category::Value activeCategory;
    int selectedIndex;
    float scrollOffset;
    FenixSMC::Temperatures temps;
    FenixProfile::UserInfo activeUser;
    FenixConfig::Settings settings;
    bool quickMenuOpen;
    int quickMenuCursor;
    bool deleteConfirmOpen;
    bool deleteInProgress;
    bool deleteDone;
    bool deleteSuccess;
    float deleteProgress;
    std::string deleteTargetTitle;
    std::string deleteResultMessage;
    bool splashActive;
    bool launchIniFound;
    bool liveblockActive;
    int screenshotFlashDelay;
    int screenshotFlashFrames;
    int playBtnPressFrames;
    int optBtnPressFrames;

    int profileGamerscore;
    bool achievementsModalOpen;
    std::string achievementsModalTitle;
    FenixAchievements::GameAchievementSummary achievementsModalData;
    int achievementsScroll;
    FenixAchievements::ToastPopup achievementToast;

    FileManagerState fileManager;
    CloudBrowserState cloudBrowser;
    StreamPlayState streamPlay;
    SettingsScreenState settingsScreen;
    EmulatorHubState emulatorHub;
    StoreScreenState storeScreen;
    FenixTVState fenixTV;
    FenixPlayModalState fenixPlay;
    UpdateModalState updateModal;
    FenixPlaytime::Tracker playtime;
    FenixSystemLink::Status systemLink;

    AppState()
        : activeScreen(Screen::Home), focusQuickStrip(false), quickStripIndex(0),
          activeEmulatorGroup(0),
          activeCategory(FenixScanner::Category::Games), selectedIndex(0), scrollOffset(0.0f),
          quickMenuOpen(false), quickMenuCursor(0), deleteConfirmOpen(false),
          deleteInProgress(false), deleteDone(false), deleteSuccess(false), deleteProgress(0.0f),
          splashActive(true), launchIniFound(false), liveblockActive(false),
          screenshotFlashDelay(0), screenshotFlashFrames(0),
          playBtnPressFrames(0), optBtnPressFrames(0),
          profileGamerscore(0), achievementsModalOpen(false), achievementsScroll(0) {
        temps.cpu = 0.0f; temps.gpu = 0.0f; temps.edram = 0.0f; temps.chassis = 0.0f;
    }
};

class Renderer {
public:
    bool Init();
    void Shutdown();
    void InvalidateArtCache();
    void RenderFrame(const AppState& state);
    static void PushTvFrameBytes(const uint8_t* data, std::size_t size);
    static void ClearTvFrameBytes();
};

} // namespace FenixUI
