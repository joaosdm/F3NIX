#include "orbita_integration.h"
#include "launcher.h"

#ifdef _XBOX
#include <xtl.h>
#endif

namespace FenixOrbita {

OrbitaStatus Detect() {
    OrbitaStatus st;
#ifdef _XBOX
    const char* candidates[] = {
        "Hdd1:\\Apps\\orbita\\default.xex",
        "Hdd1:\\orbita\\default.xex",
        "Hdd1:\\Emuladores\\orbita\\default.xex",
        "Usb0:\\Apps\\orbita\\default.xex",
        "Usb0:\\orbita\\default.xex"
    };
    for (const char* path : candidates) {
        DWORD attr = GetFileAttributesA(path);
        if (attr != INVALID_FILE_ATTRIBUTES && !(attr & FILE_ATTRIBUTE_DIRECTORY)) {
            st.installed = true;
            st.xexPath = path;
            break;
        }
    }
#endif
    return st;
}

bool Launch() {
    OrbitaStatus st = Detect();
    if (!st.installed || st.xexPath.empty()) return false;
    return FenixLauncher::LaunchXex(st.xexPath);
}

const char* GetThirdPartyDisclaimer() {
    return "Orbita is third-party software (x360.pistatrack.com). "
           "F3NIX supports the project and provides a shortcut to launch it, "
           "but is not affiliated with it and assumes no responsibility for any failures or service issues.";
}

} // namespace FenixOrbita
