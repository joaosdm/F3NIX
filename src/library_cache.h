#pragma once

#include "scanner.h"
#include <string>
#include <vector>

namespace FenixCache {

// Carrega biblioteca salva em Hdd1:\F3NIX\Cache\library.db para boot instantâneo (< 1s)
std::vector<FenixScanner::GameEntry> LoadLibrary(const std::string& path = "Hdd1:\\F3NIX\\Cache\\library.db");

// Salva a biblioteca atualizada após re-scan em segundo plano
bool SaveLibrary(const std::vector<FenixScanner::GameEntry>& games,
                 const std::string& path = "Hdd1:\\F3NIX\\Cache\\library.db");

} // namespace FenixCache
