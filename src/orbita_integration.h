#pragma once

#include <string>

namespace FenixOrbita {

struct OrbitaStatus {
    bool installed;
    std::string xexPath;

    OrbitaStatus() : installed(false) {}
};

OrbitaStatus Detect();
bool Launch();
const char* GetThirdPartyDisclaimer();

} // namespace FenixOrbita
