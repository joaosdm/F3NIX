#pragma once

#include "f3nix_compat.h"
#include <string>

namespace FenixStreamPlay {

struct StreamConfig {
    std::string hostIp;
    uint16_t inputPort;
    uint16_t videoPort;
    int targetFps;

    StreamConfig() : inputPort(47990), videoPort(47991), targetFps(60) {}
};

#pragma pack(push, 1)
struct InputPacket {
    char magic[4];
    uint32_t seq;
    uint16_t buttons;
    uint8_t leftTrigger;
    uint8_t rightTrigger;
    int16_t thumbLX;
    int16_t thumbLY;
    int16_t thumbRX;
    int16_t thumbRY;
};

struct VideoFrameHeader {
    char magic[4];
    uint32_t frameId;
    uint16_t width;
    uint16_t height;
    uint32_t payloadSize;
};
#pragma pack(pop)

class Client {
public:
    Client() : m_connected(false), m_seq(0) {}
    bool Connect(const StreamConfig& cfg);
    void Disconnect();
    bool IsConnected() const;
    bool SendControllerState(uint16_t buttons, uint8_t lt, uint8_t rt,
                             int16_t lx, int16_t ly, int16_t rx, int16_t ry);

private:
    bool m_connected;
    uint32_t m_seq;
    StreamConfig m_cfg;
};

} // namespace FenixStreamPlay
