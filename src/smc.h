#pragma once

namespace FenixSMC {

struct Temperatures {
    float cpu;
    float gpu;
    float edram;
    float chassis;
};

// Lê temperaturas reais via HalSendSMCMessage no Xbox 360
Temperatures ReadTemperatures();

// Define velocidade manual do cooler (40..100%) ou 0 para automático
bool SetFanSpeed(int percent);

} // namespace FenixSMC
