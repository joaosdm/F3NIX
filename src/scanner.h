#pragma once

#include "f3nix_compat.h"
#include <string>
#include <vector>

namespace FenixScanner {

struct GameType {
    enum Value {
        Xbox360GOD = 0,
        Xbox360XBLA,
        Xbox360XEX,
        Emulator,
        Homebrew,
        XboxClassic,
        CloudPlay
    };
};

struct Category {
    enum Value {
        Games = 0,
        FenixPlay,
        AppsAndEmus,
        Count
    };
};

struct GameEntry {
    std::string title;
    std::string subtitle;
    std::string execPath;
    std::string coverPath;
    std::string bgPath;
    std::string titleId;
    std::string synopsis;
    GameType::Value type;
    bool isRomEntry;
    std::vector<uint8_t> embeddedIconPng;

    GameEntry() : type(GameType::Xbox360XEX), isRomEntry(false) {}
};

std::vector<GameEntry> ScanAllDefaultPaths();
void ScanXexDirectory(const std::string& rootPath, GameType::Value type, std::vector<GameEntry>& out);
void ScanContentDirectory(const std::string& contentRoot, std::vector<GameEntry>& out);
std::vector<int> FilterByCategory(const std::vector<GameEntry>& games, Category::Value cat);
const char* CategoryName(Category::Value cat);
const char* GameTypeBadge(GameType::Value type);

} // namespace FenixScanner
