#include "cloud_client.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>

#ifdef _XBOX
#include <xtl.h>
#include <winsockx.h>
#endif

namespace FenixCloud {

Client::Client(const CloudConfig& cfg) : m_cfg(cfg) {}

#ifdef _XBOX
static SOCKET ConnectToBridge(const CloudConfig& cfg) {
    if (!cfg.enabled || cfg.host.empty()) return INVALID_SOCKET;

    SOCKET s = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (s == INVALID_SOCKET) return INVALID_SOCKET;

    sockaddr_in addr;
    ZeroMemory(&addr, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_port = htons(static_cast<u_short>(cfg.port));
    addr.sin_addr.s_addr = inet_addr(cfg.host.c_str());

    if (connect(s, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) == SOCKET_ERROR) {
        closesocket(s);
        return INVALID_SOCKET;
    }
    return s;
}

static std::string BuildAuthHeader(const CloudConfig& cfg) {
    if (cfg.token.empty()) return "";
    return "Authorization: Bearer " + cfg.token + "\r\n";
}

// Lê cabeçalho HTTP até "\r\n\r\n" e devolve eventual início do body já recebido
static bool ReadHttpHeaders(SOCKET s, std::string& headersOut, std::vector<char>& leftoverBody) {
    char buf[2048];
    std::string raw;
    while (raw.find("\r\n\r\n") == std::string::npos) {
        int n = recv(s, buf, sizeof(buf), 0);
        if (n <= 0) return false;
        raw.append(buf, static_cast<size_t>(n));
        if (raw.size() > 16384) return false;
    }
    size_t pos = raw.find("\r\n\r\n");
    headersOut = raw.substr(0, pos);
    size_t bodyStart = pos + 4;
    if (bodyStart < raw.size()) {
        leftoverBody.assign(raw.begin() + bodyStart, raw.end());
    }
    return headersOut.find("200 OK") != std::string::npos;
}

static uint64_t ParseContentLength(const std::string& headers) {
    const char* key = "Content-Length:";
    size_t p = headers.find(key);
    if (p == std::string::npos) return 0;
    return static_cast<uint64_t>(std::strtoull(headers.c_str() + p + std::strlen(key), nullptr, 10));
}
#endif

bool Client::Ping() const {
#ifdef _XBOX
    SOCKET s = ConnectToBridge(m_cfg);
    if (s == INVALID_SOCKET) return false;

    std::string req = "GET /api/health HTTP/1.1\r\nHost: " + m_cfg.host + "\r\n" +
                      BuildAuthHeader(m_cfg) + "Connection: close\r\n\r\n";
    send(s, req.c_str(), static_cast<int>(req.size()), 0);

    std::string headers;
    std::vector<char> body;
    bool ok = ReadHttpHeaders(s, headers, body);
    closesocket(s);
    return ok;
#else
    return m_cfg.enabled && !m_cfg.host.empty();
#endif
}

std::vector<RemoteEntry> Client::ListFolder(const std::string& remotePath) const {
    std::vector<RemoteEntry> entries;
#ifdef _XBOX
    SOCKET s = ConnectToBridge(m_cfg);
    if (s == INVALID_SOCKET) return entries;

    std::string req = "GET /api/list?path=" + remotePath + " HTTP/1.1\r\nHost: " + m_cfg.host + "\r\n" +
                      BuildAuthHeader(m_cfg) + "Connection: close\r\n\r\n";
    send(s, req.c_str(), static_cast<int>(req.size()), 0);

    std::string headers;
    std::vector<char> leftover;
    if (!ReadHttpHeaders(s, headers, leftover)) {
        closesocket(s);
        return entries;
    }

    std::string payload(leftover.begin(), leftover.end());
    char buf[4096];
    int n;
    while ((n = recv(s, buf, sizeof(buf), 0)) > 0) {
        payload.append(buf, static_cast<size_t>(n));
    }
    closesocket(s);

    // Formato leve linha-a-linha: "D|0|NomeDaPasta" ou "F|1048576|jogo.sfc"
    size_t start = 0;
    while (start < payload.size()) {
        size_t end = payload.find('\n', start);
        if (end == std::string::npos) end = payload.size();
        std::string line = payload.substr(start, end - start);
        if (!line.empty() && line.back() == '\r') line.pop_back();

        size_t p1 = line.find('|');
        size_t p2 = (p1 != std::string::npos) ? line.find('|', p1 + 1) : std::string::npos;
        if (p1 != std::string::npos && p2 != std::string::npos) {
            RemoteEntry e;
            e.isDirectory = (line[0] == 'D');
            e.sizeBytes = static_cast<uint64_t>(std::strtoull(line.substr(p1 + 1, p2 - p1 - 1).c_str(), nullptr, 10));
            e.name = line.substr(p2 + 1);
            entries.push_back(e);
        }
        start = end + 1;
    }
#else
    (void)remotePath;
#endif
    return entries;
}

bool Client::DownloadFile(const std::string& remotePath, const std::string& localPath, ProgressCallback cb) const {
#ifdef _XBOX
    SOCKET s = ConnectToBridge(m_cfg);
    if (s == INVALID_SOCKET) return false;

    std::string req = "GET /api/download?path=" + remotePath + " HTTP/1.1\r\nHost: " + m_cfg.host + "\r\n" +
                      BuildAuthHeader(m_cfg) + "Connection: close\r\n\r\n";
    send(s, req.c_str(), static_cast<int>(req.size()), 0);

    std::string headers;
    std::vector<char> leftover;
    if (!ReadHttpHeaders(s, headers, leftover)) {
        closesocket(s);
        return false;
    }

    uint64_t total = ParseContentLength(headers);
    FILE* out = std::fopen(localPath.c_str(), "wb");
    if (!out) {
        closesocket(s);
        return false;
    }

    uint64_t done = 0;
    if (!leftover.empty()) {
        std::fwrite(leftover.data(), 1, leftover.size(), out);
        done += leftover.size();
    }

    std::vector<char> chunk(65536); // Streaming em blocos de 64 KB
    int n;
    while ((n = recv(s, chunk.data(), static_cast<int>(chunk.size()), 0)) > 0) {
        std::fwrite(chunk.data(), 1, static_cast<size_t>(n), out);
        done += static_cast<uint64_t>(n);
        if (cb && total > 0) {
            cb(static_cast<float>(done) / static_cast<float>(total), done, total);
        }
    }

    std::fclose(out);
    closesocket(s);
    return true;
#else
    (void)remotePath; (void)localPath; (void)cb;
    return false;
#endif
}

bool Client::UploadFile(const std::string& localPath, const std::string& remotePath) const {
#ifdef _XBOX
    FILE* in = std::fopen(localPath.c_str(), "rb");
    if (!in) return false;
    std::fseek(in, 0, SEEK_END);
    long size = std::ftell(in);
    std::fseek(in, 0, SEEK_SET);
    if (size < 0) { std::fclose(in); return false; }

    SOCKET s = ConnectToBridge(m_cfg);
    if (s == INVALID_SOCKET) { std::fclose(in); return false; }

    char lenBuf[32];
    std::snprintf(lenBuf, sizeof(lenBuf), "%ld", size);
    std::string req = "POST /api/upload?path=" + remotePath + " HTTP/1.1\r\nHost: " + m_cfg.host + "\r\n" +
                      BuildAuthHeader(m_cfg) + "Content-Length: " + lenBuf + "\r\nConnection: close\r\n\r\n";
    send(s, req.c_str(), static_cast<int>(req.size()), 0);

    std::vector<char> chunk(65536);
    size_t r;
    while ((r = std::fread(chunk.data(), 1, chunk.size(), in)) > 0) {
        send(s, chunk.data(), static_cast<int>(r), 0);
    }
    std::fclose(in);

    std::string headers;
    std::vector<char> body;
    bool ok = ReadHttpHeaders(s, headers, body);
    closesocket(s);
    return ok;
#else
    (void)localPath; (void)remotePath;
    return false;
#endif
}

} // namespace FenixCloud
