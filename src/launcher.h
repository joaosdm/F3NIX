#pragma once

#include <string>

namespace FenixLauncher {

// Executa um .xex no Xbox 360 (ex: Hdd1:\Emuladores\SNES360\default.xex)
bool LaunchXex(const std::string& xexPath);

// Retorna para a Dashboard original da Microsoft (NXE)
void ReturnToNXE();

} // namespace FenixLauncher
