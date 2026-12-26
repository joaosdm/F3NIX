#pragma once

#include "scanner.h"

namespace FenixAppManager {

// Exclui um jogo/app (XEX, Emulador, GOD ou XBLA + pasta .data) com proteções de segurança.
// Retorna true se a exclusão foi concluída com sucesso.
bool DeleteGame(const FenixScanner::GameEntry& entry);

} // namespace FenixAppManager
