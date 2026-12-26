#pragma once

#include <stdint.h>
#include <string>
#include <vector>

namespace FenixSTFS {

struct PackageInfo {
    bool valid = false;
    uint32_t titleId = 0;
    uint32_t contentType = 0; // 0x7000 = GOD, 0xD0000 = XBLA
    std::string displayName;
    std::string titleName;
    std::vector<uint8_t> thumbnailPng; // Ícone PNG embutido no pacote
};

// Lê o cabeçalho de um pacote Xbox 360 (CON / LIVE / PIRS) em Big-Endian
PackageInfo ReadPackageHeader(const std::string& filePath);

// Formata Title ID em hexadecimal de 8 dígitos (ex: "4D53085B")
std::string FormatTitleId(uint32_t titleId);

} // namespace FenixSTFS
