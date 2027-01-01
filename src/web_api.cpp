#include "web_api.h"
#ifdef F3NIX_DEV_CAPTURE
#include "dev_capture.h"
#endif
#include "smc.h"
#include "f3nix_compat.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>

#ifdef _XBOX
#include <winsockx.h>
#endif

namespace FenixWebAPI {

static std::string g_pendingNav;

std::string PopRemoteNavRequest() {
    std::string out = g_pendingNav;
    g_pendingNav.clear();
    return out;
}

#ifdef _XBOX
static SOCKET g_httpSock = INVALID_SOCKET;
static HANDLE g_httpThread = NULL;
static volatile bool g_httpStop = false;

static void SendHttpResponse(SOCKET client, const char* status, const char* contentType, const std::string& body) {
    char header[512];
    F3NIX_SNPRINTF(header, sizeof(header),
                   "HTTP/1.1 %s\r\n"
                   "Content-Type: %s\r\n"
                   "Content-Length: %u\r\n"
                   "Access-Control-Allow-Origin: *\r\n"
                   "Connection: close\r\n\r\n",
                   status, contentType, static_cast<unsigned int>(body.size()));
    send(client, header, static_cast<int>(std::strlen(header)), 0);
    if (!body.empty()) {
        send(client, body.c_str(), static_cast<int>(body.size()), 0);
    }
}

static std::string BuildTempsJson() {
    FenixSMC::Temperatures t = FenixSMC::ReadTemperatures();
    char json[256];
    F3NIX_SNPRINTF(json, sizeof(json),
                   "{\"cpu\":%.1f,\"gpu\":%.1f,\"edram\":%.1f,\"chassis\":%.1f}",
                   t.cpu, t.gpu, t.edram, t.chassis);
    return std::string(json);
}

static std::string BuildDashboardHtml() {
    FenixSMC::Temperatures t = FenixSMC::ReadTemperatures();
    char html[1536];
    F3NIX_SNPRINTF(html, sizeof(html),
                   "<!DOCTYPE html><html><head><meta charset='utf-8'>"
                   "<meta name='viewport' content='width=device-width,initial-scale=1'>"
                   "<title>F3NIX Web Control</title>"
                   "<style>body{background:#070a12;color:#f8fafc;font-family:sans-serif;padding:24px;}"
                   ".card{background:rgba(30,41,59,0.65);border:1px solid rgba(255,255,255,0.15);"
                   "border-radius:16px;padding:20px;max-width:440px;margin:auto;}"
                   "h1{color:#ff6b2b;margin-top:0;}button{background:#38bdf8;border:none;color:#070a12;"
                   "padding:10px 14px;border-radius:10px;font-weight:bold;margin:4px;cursor:pointer;}</style>"
                   "</head><body><div class='card'><h1>F3NIX Web Control</h1>"
                   "<p>CPU: <b>%.1f &deg;C</b> | GPU: <b>%.1f &deg;C</b><br>"
                   "eDRAM: <b>%.1f &deg;C</b> | Case: <b>%.1f &deg;C</b></p>"
                   "<div><button onclick=\"fetch('/api/fan/0',{method:'POST'})\">Fan Auto</button>"
                   "<button onclick=\"fetch('/api/fan/60',{method:'POST'})\">60%%</button>"
                   "<button onclick=\"fetch('/api/fan/70',{method:'POST'})\">70%%</button>"
                   "<button onclick=\"fetch('/api/fan/80',{method:'POST'})\">80%%</button></div>"
                   "</div></body></html>",
                   t.cpu, t.gpu, t.edram, t.chassis);
    return std::string(html);
}

static void HandleHttpClient(SOCKET client) {
    char req[1024];
    int n = recv(client, req, sizeof(req) - 1, 0);
    if (n <= 0) {
        closesocket(client);
        return;
    }
    req[n] = '\0';

    if (std::strncmp(req, "GET /api/temps", 14) == 0) {
        SendHttpResponse(client, "200 OK", "application/json", BuildTempsJson());
    } else if (std::strncmp(req, "GET /api/status", 15) == 0) {
        std::string body = "{\"name\":\"F3NIX\",\"version\":\"0.1.0-alpha\",\"temps\":" + BuildTempsJson() + "}";
        SendHttpResponse(client, "200 OK", "application/json", body);
    } else if (std::strncmp(req, "POST /api/fan/", 14) == 0) {
        int pct = std::atoi(req + 14);
        FenixSMC::SetFanSpeed(pct);
        char body[64];
        F3NIX_SNPRINTF(body, sizeof(body), "{\"ok\":true,\"fan_percent\":%d}", pct);
        SendHttpResponse(client, "200 OK", "application/json", body);
    } else if (std::strncmp(req, "GET /api/nav/", 13) == 0) {
        const char* p = req + 13;
        std::string target;
        while (*p && *p != ' ' && *p != '?' && *p != '\r' && *p != '\n' && target.size() < 24) {
            target.push_back(*p++);
        }
        g_pendingNav = target;
        SendHttpResponse(client, "200 OK", "application/json", "{\"nav\":\"" + target + "\"}");
    } else if (std::strncmp(req, "GET / ", 6) == 0) {
        SendHttpResponse(client, "200 OK", "text/html; charset=utf-8", BuildDashboardHtml());
#ifdef F3NIX_DEV_CAPTURE
    } else if (std::strncmp(req, "GET /dev/frame.jpg", 18) == 0) {
        std::vector<uint8_t> jpg;
        if (FenixDevCapture::GetLatestJpeg(jpg)) {
            char hdr[160];
            F3NIX_SNPRINTF(hdr, sizeof(hdr),
                "HTTP/1.1 200 OK\r\nContent-Type: image/jpeg\r\nContent-Length: %u\r\nConnection: close\r\n\r\n",
                static_cast<unsigned int>(jpg.size()));
            send(client, hdr, static_cast<int>(std::strlen(hdr)), 0);
            send(client, reinterpret_cast<const char*>(&jpg[0]), static_cast<int>(jpg.size()), 0);
        } else {
            SendHttpResponse(client, "503 Service Unavailable", "text/plain", "No frame yet");
        }
    } else if (std::strncmp(req, "GET /dev/stream", 15) == 0) {
        const char* mjpegHdr =
            "HTTP/1.1 200 OK\r\n"
            "Content-Type: multipart/x-mixed-replace; boundary=frame\r\n"
            "Cache-Control: no-cache\r\n"
            "Connection: close\r\n\r\n";
        send(client, mjpegHdr, static_cast<int>(std::strlen(mjpegHdr)), 0);
        while (!g_httpStop) {
            std::vector<uint8_t> jpg;
            if (FenixDevCapture::GetLatestJpeg(jpg)) {
                char partHdr[128];
                F3NIX_SNPRINTF(partHdr, sizeof(partHdr),
                    "--frame\r\nContent-Type: image/jpeg\r\nContent-Length: %u\r\n\r\n",
                    static_cast<unsigned int>(jpg.size()));
                if (send(client, partHdr, static_cast<int>(std::strlen(partHdr)), 0) <= 0) break;
                if (send(client, reinterpret_cast<const char*>(&jpg[0]), static_cast<int>(jpg.size()), 0) <= 0) break;
                if (send(client, "\r\n", 2, 0) <= 0) break;
            }
            Sleep(66);
        }
#endif
    } else {
        SendHttpResponse(client, "404 Not Found", "application/json", "{\"error\":\"not_found\"}");
    }

    closesocket(client);
}

static DWORD WINAPI HttpThreadProc(LPVOID) {
    while (!g_httpStop && g_httpSock != INVALID_SOCKET) {
        sockaddr_in ca;
        int len = sizeof(ca);
        SOCKET client = accept(g_httpSock, reinterpret_cast<sockaddr*>(&ca), &len);
        if (client != INVALID_SOCKET) {
            HandleHttpClient(client);
        }
    }
    return 0;
}
#endif

bool Server::Start(int port) {
    if (m_running) return true;
    m_port = port;

#ifdef _XBOX
    g_httpSock = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (g_httpSock == INVALID_SOCKET) return false;

    BOOL insecure = TRUE;
    setsockopt(g_httpSock, SOL_SOCKET, 0x5801, reinterpret_cast<const char*>(&insecure), sizeof(insecure));

    sockaddr_in addr;
    ZeroMemory(&addr, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = INADDR_ANY;
    addr.sin_port = htons(static_cast<u_short>(port));

    if (bind(g_httpSock, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) == SOCKET_ERROR ||
        listen(g_httpSock, 4) == SOCKET_ERROR) {
        closesocket(g_httpSock);
        g_httpSock = INVALID_SOCKET;
        return false;
    }

    g_httpStop = false;
    g_httpThread = CreateThread(NULL, 0, HttpThreadProc, NULL, 0, NULL);
    m_running = (g_httpThread != NULL);
    return m_running;
#else
    m_running = true;
    return true;
#endif
}

void Server::Stop() {
    if (!m_running) return;
#ifdef _XBOX
    g_httpStop = true;
    if (g_httpSock != INVALID_SOCKET) {
        closesocket(g_httpSock);
        g_httpSock = INVALID_SOCKET;
    }
    if (g_httpThread) {
        WaitForSingleObject(g_httpThread, 2000);
        CloseHandle(g_httpThread);
        g_httpThread = NULL;
    }
#endif
    m_running = false;
}

bool Server::IsRunning() const {
    return m_running;
}

} // namespace FenixWebAPI
