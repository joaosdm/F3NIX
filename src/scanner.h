#pragma once

#include <stdint.h>
#include <string>
#include <vector>

namespace FenixScanner {

enum class GameType {
    Xbox360GOD,
    Xbox360XBLA,
    Xbox360XEX,
    Emulator,
    Homebrew
};

enum class Category {
    Games = 0,     // Fileira superior: Jogos (GOD, XBLA, XEX)
    AppsAndEmus,   // Faixa inferior: Apps e Emuladores
    Count
};

struct GameEntry {
    std::string title;
    std::string execPath;     // Caminho do .xex ou pacote GOD/XBLA
    std::string coverPath;    // Capa em disco (se houver)
    std::string bgPath;       // Arte de fundo em disco (se houver)
    std::string titleId;      // Ex: "4D53085B"
    GameType type = GameType::Xbox360XEX;
    std::vector<uint8_t> embeddedIconPng; // Ícone extraído do pacote STFS
};

// Escaneia todas as pastas padrão do Xbox 360
std::vector<GameEntry> ScanAllDefaultPaths();

// Escaneia pasta de jogos extraídos (.xex)
void ScanXexDirectory(const std::string& rootPath, GameType type, std::vector<GameEntry>& out);

// Escaneia Hdd1:\Content\0000000000000000\ em busca de GOD (00007000) e XBLA (000D0000)
void ScanContentDirectory(const std::string& contentRoot, std::vector<GameEntry>& out);

// Filtra lista por categoria ativa
std::vector<int> FilterByCategory(const std::vector<GameEntry>& games, Category cat);

// Nome amigável da categoria para exibir no HUD
const char* CategoryName(Category cat);

// Badge curto do tipo de jogo
const char* GameTypeBadge(GameType type);

} // namespace FenixScanner
