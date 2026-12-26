#pragma once

#include <string>
#include <vector>

namespace FenixEmulators {

struct EmulatorProfile {
    std::string id;          // ex: "snes360"
    std::string name;        // ex: "SNES360 Enhanced"
    std::string system;      // ex: "Super Nintendo"
    std::string folderName;  // ex: "SNES360"
    std::string xexName;     // ex: "default.xex"
    std::string romsSubdir;  // ex: "Roms"
    std::vector<std::string> extensions; // ex: {".smc", ".sfc", ".zip"}

    // Preenchido em tempo de execução ao escanear Hdd1:/Emuladores e Usb0:/Emuladores
    bool installed = false;
    std::string resolvedXexPath;
    std::string resolvedRomsDir;
    int romCount = 0;
};

// Retorna o catálogo completo de emuladores suportados nativamente pelo F3NIX
std::vector<EmulatorProfile> GetSupportedCatalog();

// Escaneia Hdd1:\Emuladores\ e Usb0:\Emuladores\ marcando quais estão instalados e contando ROMs
std::vector<EmulatorProfile> ScanInstalledEmulators();

// Lista os arquivos de ROM encontrados para um emulador específico
std::vector<std::string> ListRoms(const EmulatorProfile& emu);

// Inicia o emulador diretamente pelo F3NIX
bool LaunchEmulator(const EmulatorProfile& emu);

} // namespace FenixEmulators
