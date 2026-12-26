#pragma once

#include <string>

namespace FenixWebAPI {

class Server {
public:
    bool Start(int port = 9999);
    void Stop();
    bool IsRunning() const;

private:
    bool m_running = false;
    int m_port = 9999;
};

} // namespace FenixWebAPI
