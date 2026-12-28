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
