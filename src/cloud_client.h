#pragma once

#include "f3nix_compat.h"
#include <string>
#include <vector>

namespace FenixCloud {

struct CloudConfig {
    bool enabled;
    std::string host;
    int port;
    std::string token;

    CloudConfig() : enabled(false), port(8080) {}
};

struct RemoteEntry {
    std::string name;
    bool isDirectory;
    uint64_t sizeBytes;

    RemoteEntry() : isDirectory(false), sizeBytes(0) {}
};

typedef void (*ProgressCallback)(float progress01, uint64_t bytesDone, uint64_t bytesTotal);

class Client {
public:
    explicit Client(const CloudConfig& cfg);
    bool Ping() const;
    bool FetchText(const std::string& endpoint, std::string& outBody) const;
    std::vector<RemoteEntry> ListFolder(const std::string& remotePath) const;
    bool DownloadFile(const std::string& remotePath, const std::string& localPath, ProgressCallback cb = 0) const;
    bool UploadFile(const std::string& localPath, const std::string& remotePath) const;

private:
    CloudConfig m_cfg;
};

} // namespace FenixCloud
