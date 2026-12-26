#include "stream_play.h"

#include <cstring>

#ifdef _XBOX
#include <xtl.h>
#include <winsockx.h>
#endif

namespace FenixStreamPlay {

#ifdef _XBOX
static SOCKET g_inputSock = INVALID_SOCKET;
static sockaddr_in g_hostAddr;
#endif

bool Client::Connect(const StreamConfig& cfg) {
    if (cfg.hostIp.empty()) return false;
    m_cfg = cfg;
    m_seq = 0;

#ifdef _XBOX
    g_inputSock = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (g_inputSock == INVALID_SOCKET) return false;

    ZeroMemory(&g_hostAddr, sizeof(g_hostAddr));
    g_hostAddr.sin_family = AF_INET;
    g_hostAddr.sin_port = htons(cfg.inputPort);
    g_hostAddr.sin_addr.s_addr = inet_addr(cfg.hostIp.c_str());

    m_connected = true;
    return true;
#else
    m_connected = true;
    return true;
#endif
}

void Client::Disconnect() {
    if (!m_connected) return;
#ifdef _XBOX
    if (g_inputSock != INVALID_SOCKET) {
        closesocket(g_inputSock);
        g_inputSock = INVALID_SOCKET;
    }
#endif
    m_connected = false;
}

bool Client::IsConnected() const {
    return m_connected;
}

bool Client::SendControllerState(uint16_t buttons, uint8_t lt, uint8_t rt,
                                 int16_t lx, int16_t ly, int16_t rx, int16_t ry) {
    if (!m_connected) return false;

    InputPacket pkt;
    std::memcpy(pkt.magic, "F3IN", 4);
    pkt.seq = ++m_seq;
    pkt.buttons = buttons;
    pkt.leftTrigger = lt;
    pkt.rightTrigger = rt;
    pkt.thumbLX = lx;
    pkt.thumbLY = ly;
    pkt.thumbRX = rx;
    pkt.thumbRY = ry;

#ifdef _XBOX
    int sent = sendto(
        g_inputSock,
        reinterpret_cast<const char*>(&pkt),
        static_cast<int>(sizeof(pkt)),
        0,
        reinterpret_cast<const sockaddr*>(&g_hostAddr),
        sizeof(g_hostAddr)
    );
    return sent == static_cast<int>(sizeof(pkt));
#else
    (void)pkt;
    return true;
#endif
}

} // namespace FenixStreamPlay
