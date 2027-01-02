#include "cloud_client.h"
#include "f3nix_compat.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>

#ifdef _XBOX
#include <winsockx.h>
#endif

namespace FenixCloud {

Client::Client(const CloudConfig& cfg) : m_cfg(cfg) {}

#ifdef _XBOX
static bool UdpDnsQuery(const std::string& host, const char* dnsServerIp, in_addr& outAddr) {
    SOCKET s = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (s == INVALID_SOCKET) return false;

    BOOL insecure = TRUE;
    setsockopt(s, SOL_SOCKET, 0x5801, reinterpret_cast<const char*>(&insecure), sizeof(insecure));

    DWORD timeoutMs = 2500;
    setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, reinterpret_cast<const char*>(&timeoutMs), sizeof(timeoutMs));

    // Build minimal DNS A-record query packet
    unsigned char pkt[512];
    ZeroMemory(pkt, sizeof(pkt));
    pkt[0] = 0xF3; pkt[1] = 0x39; // Transaction ID
    pkt[2] = 0x01; pkt[3] = 0x00; // Standard query, recursion desired
    pkt[4] = 0x00; pkt[5] = 0x01; // QDCOUNT = 1

    size_t pos = 12;
    size_t start = 0;
    while (start < host.size() && pos < 480) {
        size_t dot = host.find('.', start);
        if (dot == std::string::npos) dot = host.size();
        size_t len = dot - start;
        if (len == 0 || len > 63 || pos + 1 + len >= 480) { closesocket(s); return false; }
        pkt[pos++] = static_cast<unsigned char>(len);
        std::memcpy(pkt + pos, host.data() + start, len);
        pos += len;
        start = (dot < host.size()) ? (dot + 1) : host.size();
    }
    pkt[pos++] = 0x00; // End of QNAME
    pkt[pos++] = 0x00; pkt[pos++] = 0x01; // QTYPE = A
    pkt[pos++] = 0x00; pkt[pos++] = 0x01; // QCLASS = IN

    sockaddr_in dst;
    ZeroMemory(&dst, sizeof(dst));
    dst.sin_family = AF_INET;
    dst.sin_port = htons(53);
    dst.sin_addr.s_addr = inet_addr(dnsServerIp);

    if (sendto(s, reinterpret_cast<const char*>(pkt), static_cast<int>(pos), 0,
               reinterpret_cast<sockaddr*>(&dst), sizeof(dst)) <= 0) {
        closesocket(s);
        return false;
    }

    unsigned char resp[512];
    int rlen = recv(s, reinterpret_cast<char*>(resp), sizeof(resp), 0);
    closesocket(s);
    if (rlen < 16 || resp[0] != 0xF3 || resp[1] != 0x39) return false;

    int ancount = (resp[6] << 8) | resp[7];
    if (ancount <= 0) return false;

    // Skip question section
    size_t off = pos;
    for (int i = 0; i < ancount && off + 12 <= static_cast<size_t>(rlen); ++i) {
        // Name (either pointer 0xC0xx or labels)
        if ((resp[off] & 0xC0) == 0xC0) {
            off += 2;
        } else {
            while (off < static_cast<size_t>(rlen) && resp[off] != 0) off += 1 + resp[off];
            off++;
        }
        if (off + 10 > static_cast<size_t>(rlen)) break;
        int rtype = (resp[off] << 8) | resp[off + 1];
        int rdlen = (resp[off + 8] << 8) | resp[off + 9];
        off += 10;
        if (rtype == 1 && rdlen == 4 && off + 4 <= static_cast<size_t>(rlen)) {
            std::memcpy(&outAddr.s_addr, resp + off, 4);
            return true;
        }
        off += static_cast<size_t>(rdlen);
    }
    return false;
}

static std::string g_cachedDnsHost;
static in_addr g_cachedDnsAddr;
static bool g_hasCachedDns = false;

static bool ResolveBridgeAddr(const std::string& host, in_addr& outAddr) {
    unsigned long ip = inet_addr(host.c_str());
    if (ip != INADDR_NONE) {
        outAddr.s_addr = ip;
        return true;
    }
    if (g_hasCachedDns && g_cachedDnsHost == host) {
        outAddr = g_cachedDnsAddr;
        return true;
    }

    // Wait briefly if Xbox 360 DHCP is still initializing
    XNADDR xnaddr;
    for (int w = 0; w < 20; ++w) {
        DWORD st = XNetGetTitleXnAddr(&xnaddr);
        if (st != XNET_GET_XNADDR_PENDING) break;
        Sleep(150);
    }

    XNDNS* pDns = NULL;
    if (XNetDnsLookup(host.c_str(), NULL, &pDns) == 0 && pDns) {
        for (int i = 0; i < 40 && pDns->iStatus == WSAEINPROGRESS; ++i) {
            Sleep(50);
        }
        bool ok = (pDns->iStatus == 0 && pDns->cina > 0);
        if (ok) {
            outAddr = pDns->aina[0];
        }
        XNetDnsRelease(pDns);
        if (ok) {
            g_cachedDnsHost = host;
            g_cachedDnsAddr = outAddr;
            g_hasCachedDns = true;
            return true;
        }
    }

    // Fallback: direct UDP DNS query (bypasses liveblock / XNetDnsLookup failures)
    if (UdpDnsQuery(host, "1.1.1.1", outAddr) || UdpDnsQuery(host, "8.8.8.8", outAddr)) {
        g_cachedDnsHost = host;
        g_cachedDnsAddr = outAddr;
        g_hasCachedDns = true;
        return true;
    }
    return false;
}

static SOCKET ConnectToBridge(const CloudConfig& cfg) {
    if (!cfg.enabled || cfg.host.empty()) return INVALID_SOCKET;
    in_addr resolved;
    if (!ResolveBridgeAddr(cfg.host, resolved)) return INVALID_SOCKET;

    SOCKET s = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (s == INVALID_SOCKET) return INVALID_SOCKET;

    BOOL insecure = TRUE;
    setsockopt(s, SOL_SOCKET, 0x5801, reinterpret_cast<const char*>(&insecure), sizeof(insecure));
    DWORD timeoutMs = 8000;
    setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, reinterpret_cast<const char*>(&timeoutMs), sizeof(timeoutMs));
    setsockopt(s, SOL_SOCKET, SO_SNDTIMEO, reinterpret_cast<const char*>(&timeoutMs), sizeof(timeoutMs));

    sockaddr_in addr;
    ZeroMemory(&addr, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_port = htons(static_cast<u_short>(cfg.port));
    addr.sin_addr = resolved;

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
    return static_cast<uint64_t>(F3NIX_STRTOULL(headers.c_str() + p + std::strlen(key), NULL, 10));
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

bool Client::FetchText(const std::string& endpoint, std::string& outBody) const {
    outBody.clear();
#ifdef _XBOX
    SOCKET s = ConnectToBridge(m_cfg);
    if (s == INVALID_SOCKET) return false;

    std::string req = "GET " + endpoint + " HTTP/1.1\r\nHost: " + m_cfg.host + "\r\n" +
                      BuildAuthHeader(m_cfg) + "Connection: close\r\n\r\n";
    send(s, req.c_str(), static_cast<int>(req.size()), 0);

    std::string headers;
    std::vector<char> leftover;
    if (!ReadHttpHeaders(s, headers, leftover)) {
        closesocket(s);
        return false;
    }

    outBody.assign(leftover.begin(), leftover.end());
    char buf[4096];
    int n;
    while ((n = recv(s, buf, sizeof(buf), 0)) > 0) {
        outBody.append(buf, static_cast<size_t>(n));
        if (outBody.size() > 262144) break;
    }
    closesocket(s);
    return true;
#else
    (void)endpoint;
    return false;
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

    size_t start = 0;
    while (start < payload.size()) {
        size_t end = payload.find('\n', start);
        if (end == std::string::npos) end = payload.size();
        std::string line = payload.substr(start, end - start);
        if (!line.empty() && f3nix_str_back(line) == '\r') f3nix_str_pop_back(line);

        size_t p1 = line.find('|');
        size_t p2 = (p1 != std::string::npos) ? line.find('|', p1 + 1) : std::string::npos;
        if (p1 != std::string::npos && p2 != std::string::npos) {
            RemoteEntry e;
            e.isDirectory = (line[0] == 'D');
            e.sizeBytes = static_cast<uint64_t>(F3NIX_STRTOULL(line.substr(p1 + 1, p2 - p1 - 1).c_str(), NULL, 10));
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
    std::string urlPath = (remotePath.compare(0, 5, "/api/") == 0)
        ? remotePath
        : ("/api/download?path=" + remotePath);

    for (int attempt = 0; attempt < 3; ++attempt) {
        if (attempt > 0) Sleep(700);
        SOCKET s = ConnectToBridge(m_cfg);
        if (s == INVALID_SOCKET) continue;

        // Larger receive timeout (35s) for big Store packages over Wi-Fi / USB 2.0
        DWORD dlTimeoutMs = 35000;
        setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, reinterpret_cast<const char*>(&dlTimeoutMs), sizeof(dlTimeoutMs));

        std::string req = "GET " + urlPath + " HTTP/1.1\r\nHost: " + m_cfg.host + "\r\n" +
                          BuildAuthHeader(m_cfg) + "Connection: close\r\n\r\n";
        if (send(s, req.c_str(), static_cast<int>(req.size()), 0) == SOCKET_ERROR) {
            closesocket(s);
            continue;
        }

        std::string headers;
        std::vector<char> leftover;
        if (!ReadHttpHeaders(s, headers, leftover)) {
            closesocket(s);
            continue;
        }

        uint64_t total = ParseContentLength(headers);
        FILE* out = std::fopen(localPath.c_str(), "wb");
        if (!out) {
            closesocket(s);
            return false;
        }

        uint64_t done = 0;
        if (!leftover.empty()) {
            std::fwrite(&leftover[0], 1, leftover.size(), out);
            done += leftover.size();
        }

        std::vector<char> chunk(65536);
        int n;
        while ((n = recv(s, &chunk[0], static_cast<int>(chunk.size()), 0)) > 0) {
            std::fwrite(&chunk[0], 1, static_cast<size_t>(n), out);
            done += static_cast<uint64_t>(n);
            if (cb && total > 0) {
                cb(static_cast<float>(done) / static_cast<float>(total), done, total);
            }
        }

        std::fclose(out);
        closesocket(s);

        if (total == 0 || done >= total) {
            return true;
        }
    }
    return false;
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
    F3NIX_SNPRINTF(lenBuf, sizeof(lenBuf), "%ld", size);
    std::string req = "POST /api/upload?path=" + remotePath + " HTTP/1.1\r\nHost: " + m_cfg.host + "\r\n" +
                      BuildAuthHeader(m_cfg) + "Content-Length: " + lenBuf + "\r\nConnection: close\r\n\r\n";
    send(s, req.c_str(), static_cast<int>(req.size()), 0);

    std::vector<char> chunk(65536);
    size_t r;
    while ((r = std::fread(&chunk[0], 1, chunk.size(), in)) > 0) {
        send(s, &chunk[0], static_cast<int>(r), 0);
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

#ifdef _XBOX
static bool RecvExact(SOCKET s, std::vector<char>& leftover, std::size_t& leftoverOff, uint8_t* dst, std::size_t need) {
    std::size_t got = 0;
    if (leftoverOff < leftover.size()) {
        std::size_t avail = leftover.size() - leftoverOff;
        std::size_t take = (avail < need) ? avail : need;
        std::memcpy(dst, &leftover[leftoverOff], take);
        leftoverOff += take;
        got += take;
        if (leftoverOff >= leftover.size()) {
            leftover.clear();
            leftoverOff = 0;
        }
    }
    while (got < need) {
        int n = recv(s, reinterpret_cast<char*>(dst + got), static_cast<int>(need - got), 0);
        if (n <= 0) return false;
        got += static_cast<std::size_t>(n);
    }
    return true;
}
#endif

bool Client::StreamLengthPrefixedFrames(const std::string& endpoint,
                                        MjpegContinueFn shouldContinue,
                                        MjpegFrameFn onFrame,
                                        void* userData) const {
#ifdef _XBOX
    SOCKET s = ConnectToBridge(m_cfg);
    if (s == INVALID_SOCKET) return false;

    DWORD rcvTimeout = 15000;
    setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, reinterpret_cast<const char*>(&rcvTimeout), sizeof(rcvTimeout));

    // HTTP/1.0 forbids Transfer-Encoding: chunked from reverse proxies (Caddy/nginx),
    // ensuring raw unchunked [uint32_be len][JPEG] frames stream straight into RAM!
    std::string req = "GET " + endpoint + " HTTP/1.0\r\nHost: " + m_cfg.host + "\r\n" +
                      BuildAuthHeader(m_cfg) + "Connection: close\r\n\r\n";
    if (send(s, req.c_str(), static_cast<int>(req.size()), 0) <= 0) {
        closesocket(s);
        return false;
    }

    std::string headers;
    std::vector<char> leftover;
    if (!ReadHttpHeaders(s, headers, leftover)) {
        closesocket(s);
        return false;
    }

    std::size_t leftoverOff = 0;
    std::vector<uint8_t> frameBuf;
    frameBuf.reserve(65536);

    while (!shouldContinue || shouldContinue(userData)) {
        uint8_t hdr[4];
        if (!RecvExact(s, leftover, leftoverOff, hdr, 4)) break;
        uint32_t frameLen = (static_cast<uint32_t>(hdr[0]) << 24) |
                            (static_cast<uint32_t>(hdr[1]) << 16) |
                            (static_cast<uint32_t>(hdr[2]) << 8)  |
                             static_cast<uint32_t>(hdr[3]);
        if (frameLen < 512 || frameLen > 524288) break;
        frameBuf.resize(frameLen);
        if (!RecvExact(s, leftover, leftoverOff, &frameBuf[0], frameLen)) break;
        if (onFrame) onFrame(&frameBuf[0], frameLen, userData);
    }

    closesocket(s);
    return true;
#else
    (void)endpoint; (void)shouldContinue; (void)onFrame; (void)userData;
    return false;
#endif
}

bool Client::StreamRawBytes(const std::string& endpoint,
                            MjpegContinueFn shouldContinue,
                            MjpegFrameFn onChunk,
                            void* userData) const {
#ifdef _XBOX
    SOCKET s = ConnectToBridge(m_cfg);
    if (s == INVALID_SOCKET) return false;

    DWORD rcvTimeout = 15000;
    setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, reinterpret_cast<const char*>(&rcvTimeout), sizeof(rcvTimeout));

    std::string req = "GET " + endpoint + " HTTP/1.0\r\nHost: " + m_cfg.host + "\r\n" +
                      BuildAuthHeader(m_cfg) + "Connection: close\r\n\r\n";
    if (send(s, req.c_str(), static_cast<int>(req.size()), 0) <= 0) {
        closesocket(s);
        return false;
    }

    std::string headers;
    std::vector<char> leftover;
    if (!ReadHttpHeaders(s, headers, leftover)) {
        closesocket(s);
        return false;
    }
    if (!leftover.empty() && onChunk) {
        onChunk(reinterpret_cast<const uint8_t*>(&leftover[0]), leftover.size(), userData);
    }

    uint8_t buf[8192];
    while (!shouldContinue || shouldContinue(userData)) {
        int n = recv(s, reinterpret_cast<char*>(buf), sizeof(buf), 0);
        if (n <= 0) break;
        if (onChunk) onChunk(buf, static_cast<std::size_t>(n), userData);
    }

    closesocket(s);
    return true;
#else
    (void)endpoint; (void)shouldContinue; (void)onChunk; (void)userData;
    return false;
#endif
}

} // namespace FenixCloud
