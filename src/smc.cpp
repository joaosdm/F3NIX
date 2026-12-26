#include "smc.h"
#include <cstring>

#ifdef _XBOX
#include <xtl.h>

extern "C" {
    void __stdcall HalSendSMCMessage(void* input, void* output);
}
#endif

namespace FenixSMC {

Temperatures ReadTemperatures() {
    Temperatures t = { 0.0f, 0.0f, 0.0f, 0.0f };

#ifdef _XBOX
    unsigned char msg[16];
    unsigned char resp[16];
    std::memset(msg, 0, sizeof(msg));
    std::memset(resp, 0, sizeof(resp));

    // Comando SMC 0x07: leitura dos 4 sensores térmicos
    msg[0] = 0x07;
    HalSendSMCMessage(msg, resp);

    // Cada sensor vem em 16 bits little-endian, escala 1/256 °C
    auto decode = [](unsigned char lo, unsigned char hi) -> float {
        return static_cast<float>(lo | (hi << 8)) / 256.0f;
    };

    t.cpu     = decode(resp[1], resp[2]);
    t.gpu     = decode(resp[3], resp[4]);
    t.edram   = decode(resp[5], resp[6]);
    t.chassis = decode(resp[7], resp[8]);
#else
    // Valores simulados para compilação/teste fora do Xbox 360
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
    msg[0] = 0x89; // SMC Set Fan Speed (CPU/GPU)
    if (percent <= 0) {
        msg[1] = 0x7F; // Modo automático
    } else {
        if (percent < 40) percent = 40;
        if (percent > 100) percent = 100;
        msg[1] = static_cast<unsigned char>(percent | 0x80);
    }
    HalSendSMCMessage(msg, nullptr);
    return true;
#else
    (void)percent;
    return false;
#endif
}

} // namespace FenixSMC
