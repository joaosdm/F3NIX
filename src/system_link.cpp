#include "system_link.h"
#include "f3nix_compat.h"

#ifdef _XBOX
#include <winsockx.h>
#endif

namespace FenixSystemLink {

static std::string GetLocalLanIp() {
#ifdef _XBOX
    XNADDR xnaddr;
    ZeroMemory(&xnaddr, sizeof(xnaddr));
    DWORD state = XNetGetTitleXnAddr(&xnaddr);
    if (state != XNET_GET_XNADDR_PENDING && state != XNET_GET_XNADDR_NONE) {
        char buf[32];
        const unsigned char* b = reinterpret_cast<const unsigned char*>(&xnaddr.ina.s_addr);
        F3NIX_SNPRINTF(buf, sizeof(buf), "%u.%u.%u.%u", b[0], b[1], b[2], b[3]);
        return buf;
    }
#endif
    return "127.0.0.1";
}

Status QueryStatus(const FenixDashlaunch::LaunchConfig& launchCfg) {
    Status st;
    st.pingPatchEnabled = launchCfg.fileFound && launchCfg.pingpatch;
    st.localIp = GetLocalLanIp();
    st.networkReady = (st.localIp != "0.0.0.0" && st.localIp != "127.0.0.1");

    if (st.pingPatchEnabled) {
        st.summary = "System Link / XLink Kai READY  (IP: " + st.localIp + ", pingpatch=ON)";
    } else {
        st.summary = "System Link: Enable pingpatch in Settings for XLink Kai / LiNK";
    }
    return st;
}

bool EnablePingPatch(FenixDashlaunch::LaunchConfig& launchCfg) {
    launchCfg.pingpatch = true;
    std::string path = launchCfg.loadedPath.empty() ? "Hdd1:\\launch.ini" : launchCfg.loadedPath;
    return FenixDashlaunch::Save(launchCfg, path);
}

} // namespace FenixSystemLink
