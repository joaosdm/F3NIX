#include "achievements.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <set>

#ifdef _XBOX
#include <xtl.h>
#include <xonline.h>
#endif

namespace FenixAchievements {

static std::set<std::string> g_unlockedIds;
static bool g_loaded = false;

static std::string WideToUtf8Simple(const wchar_t* ws) {
    if (!ws) return "";
    std::string out;
    for (std::size_t i = 0; ws[i] != 0 && i < 256; ++i) {
        unsigned int ch = static_cast<unsigned int>(ws[i]);
        if (ch < 0x80) {
            out.push_back(static_cast<char>(ch));
        } else if (ch < 0x100) {
            // Map common Latin-1 accented chars cleanly for bitmap font compatibility
            out.push_back(static_cast<char>(ch));
        } else {
            out.push_back('?');
        }
    }
    return out;
}

static uint32_t ParseHexTitleId(const std::string& hex) {
    uint32_t val = 0;
    for (std::size_t i = 0; i < hex.size(); ++i) {
        char c = hex[i];
        uint32_t nib = 0;
        if (c >= '0' && c <= '9') nib = static_cast<uint32_t>(c - '0');
        else if (c >= 'A' && c <= 'F') nib = static_cast<uint32_t>(c - 'A' + 10);
        else if (c >= 'a' && c <= 'f') nib = static_cast<uint32_t>(c - 'a' + 10);
        else continue;
        val = (val << 4) | nib;
    }
    return val;
}

int ReadProfileGamerscore() {
#ifdef _XBOX
    if (XUserGetSigninState(0) == eXUserSigninState_NotSignedIn) return 0;
    DWORD settingId = XPROFILE_GAMERCARD_CRED;
    DWORD bufSize = 0;
    DWORD res = XUserReadProfileSettings(0, 0, 1, &settingId, &bufSize, NULL, NULL);
    if (res != ERROR_INSUFFICIENT_BUFFER || bufSize == 0 || bufSize > 16384) return 0;

    std::vector<unsigned char> buf(bufSize, 0);
    XUSER_READ_PROFILE_SETTING_RESULT* result =
        reinterpret_cast<XUSER_READ_PROFILE_SETTING_RESULT*>(&buf[0]);
    res = XUserReadProfileSettings(0, 0, 1, &settingId, &bufSize, result, NULL);
    if (res == ERROR_SUCCESS && result->dwSettingsLen >= 1 &&
        result->pSettings[0].source != XSOURCE_NO_VALUE) {
        return static_cast<int>(result->pSettings[0].data.nData);
    }
#endif
    return 0;
}

GameAchievementSummary ReadGameAchievements(const std::string& titleIdHex) {
    GameAchievementSummary sum;
#ifdef _XBOX
    uint32_t tid = ParseHexTitleId(titleIdHex);
    if (tid == 0 || XUserGetSigninState(0) == eXUserSigninState_NotSignedIn) return sum;

    HANDLE hEnum = NULL;
    DWORD cbBuffer = 0;
    DWORD flags = XACHIEVEMENT_DETAILS_LABEL | XACHIEVEMENT_DETAILS_DESCRIPTION | XACHIEVEMENT_DETAILS_UNACHIEVED;
    DWORD rc = XUserCreateAchievementEnumerator(tid, 0, INVALID_XUID, flags, 0, 64, &cbBuffer, &hEnum);
    if (rc != ERROR_SUCCESS || !hEnum || cbBuffer == 0 || cbBuffer > 512 * 1024) {
        if (hEnum) CloseHandle(hEnum);
        return sum;
    }

    std::vector<unsigned char> buf(cbBuffer, 0);
    DWORD count = 0;
    if (XEnumerate(hEnum, &buf[0], cbBuffer, &count, NULL) == ERROR_SUCCESS) {
        XACHIEVEMENT_DETAILS* arr = reinterpret_cast<XACHIEVEMENT_DETAILS*>(&buf[0]);
        for (DWORD i = 0; i < count; ++i) {
            AchievementItem it;
            char idBuf[24];
            F3NIX_SNPRINTF(idBuf, sizeof(idBuf), "%u", static_cast<unsigned>(arr[i].dwId));
            it.id = idBuf;
            it.title = WideToUtf8Simple(arr[i].pwszLabel);
            bool isUnlocked = ((arr[i].dwFlags & 0x00020000u) != 0);
            it.description = isUnlocked
                ? WideToUtf8Simple(arr[i].pwszDescription)
                : WideToUtf8Simple(arr[i].pwszUnachieved);
            if (it.description.empty()) it.description = WideToUtf8Simple(arr[i].pwszDescription);
            it.gamerscore = static_cast<int>(arr[i].dwCred);
            it.unlocked = isUnlocked;

            sum.totalCount++;
            sum.totalG += it.gamerscore;
            if (isUnlocked) {
                sum.unlockedCount++;
                sum.earnedG += it.gamerscore;
            }
            sum.items.push_back(it);
        }
    }
    CloseHandle(hEnum);
#else
    (void)titleIdHex;
    (void)WideToUtf8Simple;
    (void)ParseHexTitleId;
#endif
    return sum;
}

static std::vector<AchievementItem> BuildCatalog() {
    std::vector<AchievementItem> list;
    struct Def { const char* id; const char* title; const char* desc; int g; };
    static const Def kDefs[] = {
        { "first_boot",    "Renascido das Cinzas",  "Iniciou o F3NIX Dashboard no Xbox 360.",                  20 },
        { "collector_10",  "Colecionador 360",      "Possui 10 ou mais jogos instalados na biblioteca.",       50 },
        { "retro_fan",     "Nostalgia Pura",        "Possui emuladores ou ROMs na aba Emuladores.",            30 },
        { "store_install", "Explorador da Store",   "Instalou um app, homebrew ou mod pela F3NIX Store.",      25 },
        { "cloud_paired",  "Nuvem Pessoal Ativa",   "Conectou sua propria nuvem no F3NIX Cloud.",              50 },
        { "mod_master",    "Mestre dos Mods",       "Instalou uma traducao PT-BR ou Mod em seus jogos.",       40 }
    };
    const std::size_t n = sizeof(kDefs) / sizeof(kDefs[0]);
    for (std::size_t i = 0; i < n; ++i) {
        AchievementItem it;
        it.id = kDefs[i].id;
        it.title = kDefs[i].title;
        it.description = kDefs[i].desc;
        it.gamerscore = kDefs[i].g;
        it.unlocked = (g_unlockedIds.find(it.id) != g_unlockedIds.end());
        list.push_back(it);
    }
    return list;
}

void LoadFenixAchievements() {
    if (g_loaded) return;
    g_loaded = true;
    g_unlockedIds.clear();
    FILE* f = std::fopen("game:\\f3nix_achievements.txt", "r");
    if (!f) return;
    char line[128];
    while (std::fgets(line, sizeof(line), f)) {
        std::string s(line);
        while (!s.empty() && (f3nix_str_back(s) == '\n' || f3nix_str_back(s) == '\r')) f3nix_str_pop_back(s);
        if (!s.empty()) g_unlockedIds.insert(s);
    }
    std::fclose(f);
}

static void SaveFenixAchievements() {
    FILE* f = std::fopen("game:\\f3nix_achievements.txt", "w");
    if (!f) return;
    for (std::set<std::string>::const_iterator it = g_unlockedIds.begin(); it != g_unlockedIds.end(); ++it) {
        std::fprintf(f, "%s\n", it->c_str());
    }
    std::fclose(f);
}

std::vector<AchievementItem> GetFenixAchievements() {
    LoadFenixAchievements();
    return BuildCatalog();
}

int GetFenixBonusGamerscore() {
    std::vector<AchievementItem> all = GetFenixAchievements();
    int total = 0;
    for (std::size_t i = 0; i < all.size(); ++i) {
        if (all[i].unlocked) total += all[i].gamerscore;
    }
    return total;
}

#ifdef _XBOX
extern "C" {
    DWORD __stdcall XexGetModuleHandle(LPCSTR moduleName, PHANDLE hand);
    DWORD __stdcall XexGetProcedureAddress(HANDLE hand, DWORD dwOrdinal, PVOID* pvAddress);
}

typedef VOID (__cdecl *XNotifyQueueUI_t)(DWORD dwType, DWORD dwUserIndex, ULONGLONG qwAreas, LPCWSTR displayText, PVOID contextData);

// Triggers the authentic native Xbox 360 system achievement bloop sound via xam.xex ordinal 656
static void PlayAchievementChimeSound(const std::string& title, int gamerscore) {
    HANDLE hXam = NULL;
    if (XexGetModuleHandle("xam.xex", &hXam) != 0 || !hXam) return;
    PVOID proc = NULL;
    if (XexGetProcedureAddress(hXam, 656, &proc) != 0 || !proc) return;

    char utf8[128];
    F3NIX_SNPRINTF(utf8, sizeof(utf8), "%dG - %s", gamerscore, title.c_str());
    wchar_t wbuf[128];
    std::size_t i = 0;
    for (; utf8[i] != '\0' && i < 127; ++i) {
        wbuf[i] = static_cast<wchar_t>(static_cast<unsigned char>(utf8[i]));
    }
    wbuf[i] = 0;

    XNotifyQueueUI_t fnNotify = reinterpret_cast<XNotifyQueueUI_t>(proc);
    fnNotify(14, 0, 2, wbuf, NULL); // 14 = XNOTIFYUI_TYPE_ACHIEVEMENTUNLOCKED (plays native bloop!)
}
#endif

bool UnlockFenixAchievement(const std::string& id, ToastPopup& outPopup) {
    LoadFenixAchievements();
    if (g_unlockedIds.find(id) != g_unlockedIds.end()) return false;

    std::vector<AchievementItem> all = BuildCatalog();
    for (std::size_t i = 0; i < all.size(); ++i) {
        if (all[i].id == id) {
            g_unlockedIds.insert(id);
            SaveFenixAchievements();
            outPopup.active = true;
            outPopup.title = all[i].title;
            outPopup.gamerscore = all[i].gamerscore;
            outPopup.totalFrames = 270; // ~4.5s at 60fps
            outPopup.framesRemaining = 270;
#ifdef _XBOX
            PlayAchievementChimeSound(all[i].title, all[i].gamerscore);
#endif
            return true;
        }
    }
    return false;
}

void TickPopup(ToastPopup& popup) {
    if (!popup.active) return;
    if (popup.framesRemaining > 0) {
        popup.framesRemaining--;
    }
    if (popup.framesRemaining <= 0) {
        popup.active = false;
    }
}

} // namespace FenixAchievements
