#pragma once

#include <string>

namespace FenixProfile {

struct UserInfo {
    bool signedIn;
    std::string gamertag;

    UserInfo() : signedIn(false), gamertag("Offline Player") {}
};

UserInfo ReadActiveUser();

} // namespace FenixProfile
