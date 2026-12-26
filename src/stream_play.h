#pragma once

#include <stdint.h>
#include <string>

namespace FenixStreamPlay {

struct StreamConfig {
    std::string hostIp;          // IP do PC rodando GeForce NOW / Steam / F3NIX Stream Host
    uint16_t inputPort = 47990;  // Canal UDP baixa latência para XInput -> PC
    uint16_t videoPort = 47991;  // Canal de vídeo 720p 60 FPS (PC -> Xbox 360)
    int targetFps = 60;
};

#pragma pack(push, 1)
struct InputPacket {
    char magic[4];        // "F3IN"
    uint32_t seq;         // Número de sequência crescente
    uint16_t buttons;     // Máscara XINPUT_GAMEPAD_*
    uint8_t leftTrigger;
    uint8_t rightTrigger;
    int16_t thumbLX;
    int16_t thumbLY;
    int16_t thumbRX;
    int16_t thumbRY;
};

struct VideoFrameHeader {
    char magic[4];        // "F3VD"
    uint32_t frameId;
    uint16_t width;
    uint16_t height;
    uint32_t payloadSize;
};
#pragma pack(pop)

class Client {
public:
    bool Connect(const StreamConfig& cfg);
    void Disconnect();
    bool IsConnected() const;

    // Envia o estado atual do controle Xbox 360 (XInput) para o PC Host (GeForce NOW / Steam)
    bool SendControllerState(uint16_t buttons, uint8_t lt, uint8_t rt,
                             int16_t lx, int16_t ly, int16_t rx, int16_t ry);

private:
    bool m_connected = false;
    uint32_t m_seq = 0;
    StreamConfig m_cfg;
};

} // namespace FenixStreamPlay
