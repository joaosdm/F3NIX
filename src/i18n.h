#pragma once

#include <string>

namespace FenixI18n {

enum class Language {
    EN = 0,    // English
    PT_BR,     // Português (Brasil)
    ES,        // Español
    FR,        // Français
    Count
};

enum class Key {
    TabGames,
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
    Count
};

void SetLanguage(Language lang);
void SetLanguageByCode(const std::string& code);
Language GetLanguage();
const char* GetLanguageCode(Language lang);
const char* GetLanguageLabel(Language lang);
Language CycleLanguage();

// Retorna a string traduzida no idioma ativo
const char* Tr(Key key);

} // namespace FenixI18n
