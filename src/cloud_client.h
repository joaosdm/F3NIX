#pragma once

#include <stdint.h>
#include <string>
#include <vector>

namespace FenixCloud {

struct CloudConfig {
    bool enabled = false;
    std::string host;           // Ex: IP local do PC ou domínio da VPS
    int port = 8080;
    std::string token;          // Bearer token obrigatório para segurança
};

struct RemoteEntry {
    std::string name;
    bool isDirectory = false;
    uint64_t sizeBytes = 0;
};

using ProgressCallback = void(*)(float progress01, uint64_t bytesDone, uint64_t bytesTotal);

class Client {
public:
    explicit Client(const CloudConfig& cfg);

    // Verifica se o F3NIX Cloud Bridge está acessível
    bool Ping() const;

    // Lista arquivos e pastas remotos (GET /api/list?path=...)
    std::vector<RemoteEntry> ListFolder(const std::string& remotePath) const;

    // Baixa arquivo remoto em streaming (blocos de 64 KB) direto para Hdd1:\ ou Usb0:\ (seguro para 512 MB RAM)
    bool DownloadFile(const std::string& remotePath, const std::string& localPath, ProgressCallback cb = nullptr) const;

    // Envia backup de save/arquivo do console para a nuvem (POST /api/upload?path=...)
    bool UploadFile(const std::string& localPath, const std::string& remotePath) const;

private:
    CloudConfig m_cfg;
};

} // namespace FenixCloud
