#pragma once

#include <string>

namespace FenixWebAPI {

class Server {
public:
    Server() : m_running(false), m_port(9999) {}
    bool Start(int port = 9999);
    void Stop();
    bool IsRunning() const;

private:
    bool m_running;
    int m_port;
};

// Pops a pending remote screen navigation request (empty string if none)
std::string PopRemoteNavRequest();

} // namespace FenixWebAPI
