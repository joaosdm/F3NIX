#pragma once

#include <string>

namespace FenixOrbita {

struct OrbitaStatus {
    bool installed = false;
    std::string xexPath;
};

// Detecta automaticamente orbita\default.xex em Hdd1:\Apps\orbita\, Hdd1:\orbita\, Usb0:\Apps\orbita\, etc.
OrbitaStatus Detect();

// Lança o cliente Orbita (xCloud) se instalado
bool Launch();

// Ressalva oficial exibida na UI/documentação (software de terceiros)
const char* GetThirdPartyDisclaimer();

} // namespace FenixOrbita
