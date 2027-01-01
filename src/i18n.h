#pragma once

#include <string>

namespace FenixI18n {

struct Language {
    enum Value {
        EN = 0,
        PT_BR,
        ES,
        FR,
        Count
    };
};

struct Key {
    enum Value {
        TabGames = 0,
        TabEmulators,
        BtnPlay,
        BtnFan,
        BtnOptions,
        BtnSettings,
        BtnBack,
        BtnConfirm,
        BtnCancel,
        SecQuickAccess,
        SecCloud,
        DeletePrompt,
        SplashUnlockOn,
        SplashUnlockOff,
        OrbitaLaunch,
        OrbitaDisclaimer,
        ScreenFileManager,
        ScreenCloudBrowser,
        ScreenStreamPlay,
        FmCopy,
        FmPaste,
        FmDelete,
        FmOpen,
        CloudDownload,
        CloudRefresh,
        CloudOffline,
        StreamConnect,
        StreamDisconnect,
        StreamConnected,
        StreamIdle,
        // Extended UI keys (Redesign v2)
        HomeContinuePlaying,
        HomeReadyToPlay,
        HomeAppsAndServices,
        HomeEmptyTitle,
        HomeEmptyHint,
        DriveInternal,
        DriveUsb0,
        DriveCompat,
        FmEmptyFolder,
        FmSelected,
        FmTypeFolder,
        FmTypeGame,
        FmTypeFile,
        FmFreeSpace,
        FmSwitchDrive,
        FmLaunchXex,
        SetCatGeneral,
        SetCatHealth,
        SetCatLibrary,
        SetCatNetwork,
        SetCatSecurity,
        SetAdvancedMode,
        SetConsoleHealth,
        SetRescanLibrary,
        SetUpdateCovers,
        SetOpenStore,
        SetOnline,
        SetOffline,
        StoreDetails,
        StoreInstall,
        StoreInstalled,
        StoreAvailable,
        StoreEmpty,
        StoreCatAll,
        StoreCatEmulators,
        StoreCatUtilities,
        StoreCatMods,
        StoreCatTranslations,
        CloudEmpty,
        CloudPersonalDrive,
        CloudDestLabel,
        SnapSaved,
        OptEditName,
        OptRefreshArt,
        OptHideGame,
        OptSystemSettings,
        OptUninstall,
        BtnSelect,
        BtnClose,
        Count
    };
};

void SetLanguage(Language::Value lang);
void SetLanguageByCode(const std::string& code);
Language::Value GetLanguage();
const char* GetLanguageCode(Language::Value lang);
const char* GetLanguageLabel(Language::Value lang);
Language::Value CycleLanguage();
const char* Tr(Key::Value key);

} // namespace FenixI18n
