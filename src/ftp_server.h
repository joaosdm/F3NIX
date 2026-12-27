#pragma once

#include <string>

namespace FenixFTP {

struct ServerConfig {
    int port;
    std::string username;
    std::string password;

    ServerConfig() : port(21), username("fenix"), password("fenix") {}
};

class Server {
public:
    Server() : m_running(false) {}
    bool Start(const ServerConfig& cfg);
    void Stop();
    bool IsRunning() const;
    void UpdateCredentials(const std::string& newUser, const std::string& newPassword);
    std::string GetLocalIP() const;

private:
    bool m_running;
    ServerConfig m_config;
};

} // namespace FenixFTP
