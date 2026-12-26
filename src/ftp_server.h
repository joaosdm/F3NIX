#pragma once

#include <string>

namespace FenixFTP {

struct ServerConfig {
    int port = 21;
    std::string username = "fenix";
    std::string password = "fenix"; // Senha obrigatória por padrão
};

class Server {
public:
    bool Start(const ServerConfig& cfg);
    void Stop();
    bool IsRunning() const;

    // Permite alterar usuário/senha em tempo de execução (ex: tela de Configurações)
    void UpdateCredentials(const std::string& newUser, const std::string& newPassword);

    // Retorna o IP local do console para exibir no HUD/Configurações
    std::string GetLocalIP() const;

private:
    bool m_running = false;
    ServerConfig m_config;
};

} // namespace FenixFTP
