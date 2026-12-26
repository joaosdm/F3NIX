#include "user_profile.h"

#ifdef _XBOX
#include <xtl.h>
#endif

namespace FenixProfile {

UserInfo ReadActiveUser() {
    UserInfo info;
#ifdef _XBOX
    if (XUserGetSigninState(0) != eXUserSigninState_NotSignedIn) {
        char nameBuf[XUSER_NAME_SIZE] = { 0 };
        if (XUserGetName(0, nameBuf, sizeof(nameBuf)) == ERROR_SUCCESS && nameBuf[0] != '\0') {
            info.signedIn = true;
            info.gamertag = nameBuf;
        }
    }
#else
    info.signedIn = true;
    info.gamertag = "Player 1";
#endif
    return info;
}

} // namespace FenixProfile
