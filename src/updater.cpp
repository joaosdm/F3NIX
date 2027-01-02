#include "updater.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <sstream>

#ifdef _XBOX
#include <winsockx.h>
#endif

namespace FenixUpdater {

#ifdef _XBOX
static bool ResolveHostAddress(const std::string& host, in_addr& outAddr) {
    unsigned long ip = inet_addr(host.c_str());
    if (ip != INADDR_NONE) {
        outAddr.s_addr = ip;
        return true;
    }
    XNDNS* pDns = NULL;
    if (XNetDnsLookup(host.c_str(), NULL, &pDns) != 0 || !pDns) {
        return false;
    }
    for (int i = 0; i < 60 && pDns->iStatus == WSAEINPROGRESS; ++i) {
        Sleep(50);
    }
    bool ok = (pDns->iStatus == 0 && pDns->cina > 0);
    if (ok) {
        outAddr = pDns->aina[0];
    }
    XNetDnsRelease(pDns);
    return ok;
}

static SOCKET ConnectHost(const FenixCloud::CloudConfig& cfg) {
    if (cfg.host.empty() || cfg.port <= 0) return INVALID_SOCKET;
    in_addr resolved;
    if (!ResolveHostAddress(cfg.host, resolved)) return INVALID_SOCKET;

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

static std::string BuildAuthHeader(const FenixCloud::CloudConfig& cfg) {
    if (cfg.token.empty()) return "";
    return "Authorization: Bearer " + cfg.token + "\r\n";
}

static bool ReadHttpHeader(SOCKET s, int& statusCode, uint64_t& contentLength, std::string& extraBody) {
    std::string raw;
    char buf[1024];
    std::size_t hdrEnd = std::string::npos;

    while (hdrEnd == std::string::npos && raw.size() < 8192) {
        int n = recv(s, buf, sizeof(buf), 0);
        if (n <= 0) return false;
        raw.append(buf, n);
        hdrEnd = raw.find("\r\n\r\n");
    }
    if (hdrEnd == std::string::npos) return false;

    std::string hdr = raw.substr(0, hdrEnd);
    extraBody = raw.substr(hdrEnd + 4);
    statusCode = 0;
    contentLength = 0;

    std::size_t sp = hdr.find(' ');
    if (sp != std::string::npos) {
        statusCode = std::atoi(hdr.c_str() + sp + 1);
    }
    std::size_t clPos = hdr.find("Content-Length:");
    if (clPos == std::string::npos) clPos = hdr.find("content-length:");
    if (clPos != std::string::npos) {
        contentLength = F3NIX_STRTOULL(hdr.c_str() + clPos + 15, NULL, 10);
    }
    return true;
}

static uint32_t ComputeFileCrc32(FILE* f) {
    static uint32_t table[256];
    static bool tableInit = false;
    if (!tableInit) {
        for (uint32_t i = 0; i < 256; ++i) {
            uint32_t c = i;
            for (int b = 0; b < 8; ++b) {
                c = (c & 1u) ? ((c >> 1) ^ 0xEDB88320u) : (c >> 1);
            }
            table[i] = c;
        }
        tableInit = true;
    }
    uint32_t crc = 0xFFFFFFFFu;
    unsigned char buf[65536];
    std::fseek(f, 0, SEEK_SET);
    std::size_t n;
    while ((n = std::fread(buf, 1, sizeof(buf), f)) > 0) {
        for (std::size_t i = 0; i < n; ++i) {
            crc = table[(crc ^ buf[i]) & 0xFFu] ^ (crc >> 8);
        }
    }
    return ~crc;
}

static bool VerifyXex2Magic(const std::string& path, uint64_t expectedSize, const std::string& expectedCrc32) {
    FILE* f = std::fopen(path.c_str(), "rb");
    if (!f) return false;
    char magic[4] = {0, 0, 0, 0};
    std::size_t r = std::fread(magic, 1, 4, f);
    std::fseek(f, 0, SEEK_END);
    long fileSize = std::ftell(f);

    if (r != 4 || std::memcmp(magic, "XEX2", 4) != 0) {
        std::fclose(f);
        return false;
    }
    if (expectedSize > 0 && static_cast<uint64_t>(fileSize) != expectedSize) {
        std::fclose(f);
        return false;
    }
    if (!expectedCrc32.empty()) {
        uint32_t actualCrc = ComputeFileCrc32(f);
        char hexBuf[16];
        F3NIX_SNPRINTF(hexBuf, sizeof(hexBuf), "%08X", static_cast<unsigned int>(actualCrc));
        std::string expectedUpper = expectedCrc32;
        for (std::size_t i = 0; i < expectedUpper.size(); ++i) {
            if (expectedUpper[i] >= 'a' && expectedUpper[i] <= 'f') {
                expectedUpper[i] = static_cast<char>(expectedUpper[i] - 'a' + 'A');
            }
        }
        if (expectedUpper != hexBuf) {
            std::fclose(f);
            return false;
        }
    }
    std::fclose(f);
    return true;
}
static std::string ToUpperAscii(const std::string& s) {
    std::string r = s;
    for (std::size_t i = 0; i < r.size(); ++i) {
        if (r[i] >= 'a' && r[i] <= 'f') r[i] = static_cast<char>(r[i] - 'a' + 'A');
    }
    return r;
}

static std::string ComputePathCrc32Hex(const std::string& path) {
    FILE* f = std::fopen(path.c_str(), "rb");
    if (!f) return "";
    uint32_t actualCrc = ComputeFileCrc32(f);
    std::fclose(f);
    char hexBuf[16];
    F3NIX_SNPRINTF(hexBuf, sizeof(hexBuf), "%08X", static_cast<unsigned int>(actualCrc));
    return std::string(hexBuf);
}
#endif

std::string GetInstalledXexPath() {
#ifdef _XBOX
    const char* candidates[3] = {
        "game:\\F3NIX.xex",
        "Usb0:\\F3NIX\\F3NIX.xex",
        "Hdd1:\\F3NIX\\F3NIX.xex"
    };
    for (int i = 0; i < 3; ++i) {
        DWORD attr = GetFileAttributesA(candidates[i]);
        if (attr != INVALID_FILE_ATTRIBUTES && !(attr & FILE_ATTRIBUTE_DIRECTORY)) {
            return candidates[i];
        }
    }
    return "Usb0:\\F3NIX\\F3NIX.xex";
#else
    return "build/F3NIX.xex";
#endif
}

bool CheckForUpdate(const FenixCloud::CloudConfig& cfg, UpdateInfo& outInfo) {
    outInfo = UpdateInfo();
#ifdef _XBOX
    if (!cfg.enabled || cfg.host.empty()) return false;
    SOCKET s = ConnectHost(cfg);
    if (s == INVALID_SOCKET) return false;

    std::string req =
        "GET /api/update/check HTTP/1.1\r\n"
        "Host: " + cfg.host + "\r\n" +
        BuildAuthHeader(cfg) +
        "Connection: close\r\n\r\n";
    send(s, req.c_str(), static_cast<int>(req.size()), 0);

    int status = 0;
    uint64_t contentLen = 0;
    std::string body;
    if (!ReadHttpHeader(s, status, contentLen, body) || status != 200) {
        closesocket(s);
        return false;
    }

    char buf[1024];
    int n = 0;
    while ((n = recv(s, buf, sizeof(buf), 0)) > 0 && body.size() < 8192) {
        body.append(buf, n);
    }
    closesocket(s);

    std::istringstream iss(body);
    std::string line;
    while (std::getline(iss, line)) {
        if (!line.empty() && f3nix_str_back(line) == '\r') f3nix_str_pop_back(line);
        std::size_t eq = line.find('=');
        if (eq == std::string::npos) continue;
        std::string key = line.substr(0, eq);
        std::string val = line.substr(eq + 1);
        if (key == "version") outInfo.version = val;
        else if (key == "size") outInfo.sizeBytes = F3NIX_STRTOULL(val.c_str(), NULL, 10);
        else if (key == "crc32") outInfo.crc32 = val;
        else if (key == "notes") outInfo.notes = val;
    }

    std::string localCrc = ComputePathCrc32Hex(GetInstalledXexPath());
    if (!outInfo.crc32.empty() && !localCrc.empty()) {
        outInfo.available = (localCrc != ToUpperAscii(outInfo.crc32));
    } else {
        outInfo.available = (!outInfo.version.empty() && outInfo.version != CURRENT_VERSION);
    }
    return true;
#else
    (void)cfg;
    return false;
#endif
}

bool DownloadAndInstall(const FenixCloud::CloudConfig& cfg, const UpdateInfo& info, ProgressCallback cb) {
#ifdef _XBOX
    if (!cfg.enabled || cfg.host.empty()) return false;
    SOCKET s = ConnectHost(cfg);
    if (s == INVALID_SOCKET) return false;

    std::string req =
        "GET /api/update/download HTTP/1.1\r\n"
        "Host: " + cfg.host + "\r\n" +
        BuildAuthHeader(cfg) +
        "Connection: close\r\n\r\n";
    send(s, req.c_str(), static_cast<int>(req.size()), 0);

    int status = 0;
    uint64_t contentLen = 0;
    std::string extra;
    if (!ReadHttpHeader(s, status, contentLen, extra) || status != 200) {
        closesocket(s);
        return false;
    }

    const std::string xexCur = GetInstalledXexPath();
    const std::string xexNew = xexCur + ".new";
    const std::string xexBak = xexCur + ".bak";

    FILE* out = std::fopen(xexNew.c_str(), "wb");
    if (!out) {
        closesocket(s);
        return false;
    }

    uint64_t totalExpected = contentLen > 0 ? contentLen : info.sizeBytes;
    uint64_t written = 0;
    if (!extra.empty()) {
        std::fwrite(extra.data(), 1, extra.size(), out);
        written += extra.size();
    }

    char buf[65536];
    int n = 0;
    while ((n = recv(s, buf, sizeof(buf), 0)) > 0) {
        std::fwrite(buf, 1, n, out);
        written += static_cast<uint64_t>(n);
        if (cb && totalExpected > 0) {
            cb(static_cast<float>(written) / static_cast<float>(totalExpected));
        }
    }
    std::fclose(out);
    closesocket(s);

    if (!VerifyXex2Magic(xexNew, info.sizeBytes, info.crc32)) {
        DeleteFileA(xexNew.c_str());
        return false;
    }

    DeleteFileA(xexBak.c_str());
    MoveFileA(xexCur.c_str(), xexBak.c_str());
    if (!MoveFileA(xexNew.c_str(), xexCur.c_str())) {
        MoveFileA(xexBak.c_str(), xexCur.c_str());
        return false;
    }
    return true;
#else
    (void)cfg; (void)info; (void)cb;
    return false;
#endif
}

} // namespace FenixUpdater
