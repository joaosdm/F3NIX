#include "smc.h"
#include "f3nix_compat.h"
#include <cstring>

#ifdef _XBOX
extern "C" {
    void __stdcall HalSendSMCMessage(void* input, void* output);
}
#endif

namespace FenixSMC {

static float DecodeTemp(unsigned char lo, unsigned char hi) {
    return static_cast<float>(lo | (hi << 8)) / 256.0f;
}

Temperatures ReadTemperatures() {
    Temperatures t = { 0.0f, 0.0f, 0.0f, 0.0f };

#ifdef _XBOX
    unsigned char msg[16];
    unsigned char resp[16];
    std::memset(msg, 0, sizeof(msg));
    std::memset(resp, 0, sizeof(resp));

    msg[0] = 0x07;
    HalSendSMCMessage(msg, resp);

    t.cpu     = DecodeTemp(resp[1], resp[2]);
    t.gpu     = DecodeTemp(resp[3], resp[4]);
    t.edram   = DecodeTemp(resp[5], resp[6]);
    t.chassis = DecodeTemp(resp[7], resp[8]);
#else
    t.cpu = 68.5f;
    t.gpu = 61.2f;
    t.edram = 66.0f;
    t.chassis = 38.4f;
#endif

    return t;
}

bool SetFanSpeed(int percent) {
#ifdef _XBOX
    unsigned char msg[16];
    std::memset(msg, 0, sizeof(msg));
    msg[0] = 0x89;
    if (percent <= 0) {
        msg[1] = 0x7F;
    } else {
        if (percent < 40) percent = 40;
        if (percent > 100) percent = 100;
        msg[1] = static_cast<unsigned char>(percent | 0x80);
    }
    HalSendSMCMessage(msg, NULL);
    return true;
#else
    (void)percent;
    return false;
#endif
}

} // namespace FenixSMC
