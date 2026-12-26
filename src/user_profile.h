#pragma once

#include <string>

namespace FenixProfile {

struct UserInfo {
    bool signedIn = false;
    std::string gamertag = "Offline Player";
};

// Lê o perfil local conectado no controle 1 (XUserGetSigninState / XUserGetName)
UserInfo ReadActiveUser();

} // namespace FenixProfile
