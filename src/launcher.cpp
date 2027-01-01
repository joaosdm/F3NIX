#include "launcher.h"

#ifdef _XBOX
#include <xtl.h>
#include <cstring>

extern "C" {
    VOID __stdcall XamLoaderLaunchTitleEx(
        LPCSTR szLaunchPath,
        LPCSTR szMountPath,
        LPCSTR szCmdLine,
        DWORD dwFlags
    );
}

static bool EndsWithIgnoreCase(const std::string& s, const char* suffix) {
    std::size_t slen = std::strlen(suffix);
    if (s.size() < slen) return false;
    std::size_t off = s.size() - slen;
    for (std::size_t i = 0; i < slen; ++i) {
        char a = s[off + i];
        char b = suffix[i];
        if (a >= 'A' && a <= 'Z') a = static_cast<char>(a - 'A' + 'a');
        if (b >= 'A' && b <= 'Z') b = static_cast<char>(b - 'A' + 'a');
        if (a != b) return false;
    }
    return true;
}

static std::string ToNtDevicePath(const std::string& dosPath) {
    if (dosPath.size() >= 6 &&
        (dosPath[0] == 'H' || dosPath[0] == 'h') &&
        (dosPath[1] == 'd' || dosPath[1] == 'D') &&
        (dosPath[2] == 'd' || dosPath[2] == 'D') &&
        dosPath[3] == '1' && dosPath[4] == ':') {
        return "\\Device\\Harddisk0\\Partition1" + dosPath.substr(5);
    }
    if (dosPath.size() >= 6 &&
        (dosPath[0] == 'U' || dosPath[0] == 'u') &&
        (dosPath[1] == 's' || dosPath[1] == 'S') &&
        (dosPath[2] == 'b' || dosPath[2] == 'B') &&
        dosPath[3] == '0' && dosPath[4] == ':') {
        return "\\Device\\Mass0" + dosPath.substr(5);
    }
    if (dosPath.size() >= 6 &&
        (dosPath[0] == 'U' || dosPath[0] == 'u') &&
        (dosPath[1] == 's' || dosPath[1] == 'S') &&
        (dosPath[2] == 'b' || dosPath[2] == 'B') &&
        dosPath[3] == '1' && dosPath[4] == ':') {
        return "\\Device\\Mass1" + dosPath.substr(5);
    }
    return dosPath;
}
#endif

namespace FenixLauncher {

bool LaunchXex(const std::string& xexPath) {
    if (xexPath.empty()) return false;
#ifdef _XBOX
    if (EndsWithIgnoreCase(xexPath, ".xbe")) {
        std::string ntExec = ToNtDevicePath(xexPath);
        std::size_t slash = ntExec.find_last_of('\\');
        std::string ntDir = (slash != std::string::npos) ? ntExec.substr(0, slash) : "";
        XamLoaderLaunchTitleEx(ntExec.c_str(), ntDir.c_str(), NULL, 0);
        return true;
    }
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
