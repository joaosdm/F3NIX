#include "launcher.h"

#ifdef _XBOX
#include <xtl.h>
#endif

namespace FenixLauncher {

bool LaunchXex(const std::string& xexPath) {
    if (xexPath.empty()) return false;
#ifdef _XBOX
    XLaunchNewImage(xexPath.c_str(), 0);
    return true;
#else
    return false;
#endif
}

void ReturnToNXE() {
#ifdef _XBOX
    XLaunchNewImage(XLAUNCH_KEYWORD_DEFAULT_APP, 0);
#endif
}

} // namespace FenixLauncher
