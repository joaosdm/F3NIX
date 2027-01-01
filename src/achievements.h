#pragma once

#include "f3nix_compat.h"
#include <string>
#include <vector>

namespace FenixAchievements {

struct AchievementItem {
    std::string id;
    std::string title;
    std::string description;
    int gamerscore;
    bool unlocked;

    AchievementItem() : gamerscore(0), unlocked(false) {}
};

struct GameAchievementSummary {
    int unlockedCount;
    int totalCount;
    int earnedG;
    int totalG;
    std::vector<AchievementItem> items;

    GameAchievementSummary() : unlockedCount(0), totalCount(0), earnedG(0), totalG(0) {}
};

struct ToastPopup {
    bool active;
    std::string title;
    int gamerscore;
    int framesRemaining;
    int totalFrames;

    ToastPopup() : active(false), gamerscore(0), framesRemaining(0), totalFrames(270) {}
};

// Reads total local Gamerscore from the signed-in Xbox 360 profile (100% offline)
int ReadProfileGamerscore();

// Reads real offline achievements for a given Xbox 360 TitleID from local profile GPD
GameAchievementSummary ReadGameAchievements(const std::string& titleIdHex);

// Local F3NIX Dashboard achievements (stored in game:\f3nix_achievements.txt — never touches MS GPD)
void LoadFenixAchievements();
std::vector<AchievementItem> GetFenixAchievements();
int GetFenixBonusGamerscore();

// Unlocks a local F3NIX achievement (no-op if already unlocked) and triggers the classic popup!
bool UnlockFenixAchievement(const std::string& id, ToastPopup& outPopup);

// Advances the classic "Conquista Desbloqueada" popup animation by 1 frame
void TickPopup(ToastPopup& popup);

} // namespace FenixAchievements
