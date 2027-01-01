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
typedef bool (*MjpegContinueFn)(void* userData);
typedef void (*MjpegFrameFn)(const uint8_t* data, std::size_t size, void* userData);

class Client {
public:
    explicit Client(const CloudConfig& cfg);
    bool Ping() const;
    bool FetchText(const std::string& endpoint, std::string& outBody) const;
    std::vector<RemoteEntry> ListFolder(const std::string& remotePath) const;
    bool DownloadFile(const std::string& remotePath, const std::string& localPath, ProgressCallback cb = 0) const;
    bool UploadFile(const std::string& localPath, const std::string& remotePath) const;
    bool StreamLengthPrefixedFrames(const std::string& endpoint,
                                    MjpegContinueFn shouldContinue,
                                    MjpegFrameFn onFrame,
                                    void* userData) const;
    bool StreamRawBytes(const std::string& endpoint,
                        MjpegContinueFn shouldContinue,
                        MjpegFrameFn onChunk,
                        void* userData) const;

private:
    CloudConfig m_cfg;
};

} // namespace FenixCloud
