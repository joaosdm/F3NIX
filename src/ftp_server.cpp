#include "ftp_server.h"

#include <cstdio>
#include <cstring>
#include <vector>

#ifdef _XBOX
#include <xtl.h>
#include <winsockx.h>
#endif

namespace FenixFTP {

#ifdef _XBOX
static SOCKET g_listenSock = INVALID_SOCKET;
static HANDLE g_threadHandle = nullptr;
static volatile bool g_stopFlag = false;
static ServerConfig g_activeCfg;

static void SendLine(SOCKET s, const char* msg) {
    send(s, msg, static_cast<int>(std::strlen(msg)), 0);
}

static bool IsSafePath(const std::string& path) {
    return path.find("..") == std::string::npos;
}

// Converte caminho FTP ("/Hdd1/Games") para caminho Xbox 360 ("Hdd1:\Games")
static std::string ToXboxPath(const std::string& cwd, const std::string& arg) {
    std::string full;
    if (!arg.empty() && arg[0] == '/') {
        full = arg;
    } else if (arg.empty()) {
        full = cwd;
    } else {
        full = (cwd == "/") ? ("/" + arg) : (cwd + "/" + arg);
    }

    if (full == "/" || full.empty()) return "";
    if (full[0] == '/') full.erase(0, 1);

    size_t slash = full.find('/');
    if (slash == std::string::npos) {
        return full + ":\\";
    }
    std::string drive = full.substr(0, slash);
    std::string rest = full.substr(slash + 1);
    for (char& c : rest) {
        if (c == '/') c = '\\';
    }
    return drive + ":\\" + rest;
}

static SOCKET OpenPasvListener(unsigned short& outPort) {
    SOCKET s = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (s == INVALID_SOCKET) return INVALID_SOCKET;

    sockaddr_in addr;
    ZeroMemory(&addr, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = INADDR_ANY;
    addr.sin_port = 0; // Porta efêmera escolhida pelo sistema

    if (bind(s, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) == SOCKET_ERROR ||
        listen(s, 1) == SOCKET_ERROR) {
        closesocket(s);
        return INVALID_SOCKET;
    }

    int len = sizeof(addr);
    getsockname(s, reinterpret_cast<sockaddr*>(&addr), &len);
    outPort = ntohs(addr.sin_port);
    return s;
}

static SOCKET AcceptDataSocket(SOCKET& pasvSock) {
    if (pasvSock == INVALID_SOCKET) return INVALID_SOCKET;
    sockaddr_in da;
    int len = sizeof(da);
    SOCKET data = accept(pasvSock, reinterpret_cast<sockaddr*>(&da), &len);
    closesocket(pasvSock);
    pasvSock = INVALID_SOCKET;
    return data;
}

static void HandleClient(SOCKET client) {
    SendLine(client, "220 Fenix FTP Server Ready (Auth Required)\r\n");

    char buf[512];
    std::string pendingUser;
    bool authenticated = false;
    std::string cwd = "/";
    SOCKET pasvSock = INVALID_SOCKET;

    while (!g_stopFlag) {
        int n = recv(client, buf, sizeof(buf) - 1, 0);
        if (n <= 0) break;
        buf[n] = '\0';

        while (n > 0 && (buf[n - 1] == '\r' || buf[n - 1] == '\n')) {
            buf[--n] = '\0';
        }

        if (std::strncmp(buf, "USER ", 5) == 0) {
            pendingUser = buf + 5;
            SendLine(client, "331 Password required\r\n");
        } else if (std::strncmp(buf, "PASS ", 5) == 0) {
            std::string pass = buf + 5;
            if (!g_activeCfg.password.empty() &&
                pendingUser == g_activeCfg.username &&
                pass == g_activeCfg.password) {
                authenticated = true;
                SendLine(client, "230 User logged in\r\n");
            } else {
                authenticated = false;
                SendLine(client, "530 Login incorrect\r\n");
            }
        } else if (std::strcmp(buf, "QUIT") == 0) {
            SendLine(client, "221 Goodbye\r\n");
            break;
        } else if (!authenticated) {
            SendLine(client, "530 Please login with USER and PASS\r\n");
        } else if (std::strcmp(buf, "SYST") == 0) {
            SendLine(client, "215 UNIX Type: L8 (Fenix Xbox 360)\r\n");
        } else if (std::strcmp(buf, "PWD") == 0) {
            char resp[300];
            std::snprintf(resp, sizeof(resp), "257 \"%s\" is current directory\r\n", cwd.c_str());
            SendLine(client, resp);
        } else if (std::strncmp(buf, "CWD ", 4) == 0) {
            std::string target = buf + 4;
            if (!IsSafePath(target)) {
                SendLine(client, "550 Invalid path\r\n");
            } else {
                cwd = (target[0] == '/') ? target : ((cwd == "/") ? ("/" + target) : (cwd + "/" + target));
                SendLine(client, "250 Directory changed\r\n");
            }
        } else if (std::strncmp(buf, "TYPE ", 5) == 0) {
            SendLine(client, "200 Type set\r\n");
        } else if (std::strcmp(buf, "PASV") == 0) {
            if (pasvSock != INVALID_SOCKET) { closesocket(pasvSock); pasvSock = INVALID_SOCKET; }
            unsigned short port = 0;
            pasvSock = OpenPasvListener(port);
            XNADDR xna;
            if (pasvSock != INVALID_SOCKET && XNetGetTitleXnAddr(&xna) != XNET_GET_XNADDR_NONE) {
                char resp[128];
                std::snprintf(resp, sizeof(resp),
                              "227 Entering Passive Mode (%u,%u,%u,%u,%u,%u)\r\n",
                              xna.ina.S_un.S_un_b.s_b1, xna.ina.S_un.S_un_b.s_b2,
                              xna.ina.S_un.S_un_b.s_b3, xna.ina.S_un.S_un_b.s_b4,
                              (port >> 8) & 0xFF, port & 0xFF);
                SendLine(client, resp);
            } else {
                SendLine(client, "425 Cannot open passive connection\r\n");
            }
        } else if (std::strncmp(buf, "LIST", 4) == 0) {
            SOCKET data = AcceptDataSocket(pasvSock);
            if (data == INVALID_SOCKET) {
                SendLine(client, "425 Use PASV first\r\n");
                continue;
            }
            SendLine(client, "150 Opening ASCII mode data connection\r\n");
            if (cwd == "/") {
                SendLine(data, "drwxr-xr-x 1 fenix fenix 0 Jan 01 00:00 Hdd1\r\n");
                SendLine(data, "drwxr-xr-x 1 fenix fenix 0 Jan 01 00:00 Usb0\r\n");
            } else {
                std::string xPath = ToXboxPath(cwd, "");
                WIN32_FIND_DATAA fd;
                HANDLE hFind = FindFirstFileA((xPath + "\\*").c_str(), &fd);
                if (hFind != INVALID_HANDLE_VALUE) {
                    do {
                        if (fd.cFileName[0] == '.') continue;
                        bool isDir = (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
                        char line[512];
                        std::snprintf(line, sizeof(line), "%s 1 fenix fenix %lu Jan 01 00:00 %s\r\n",
                                      isDir ? "drwxr-xr-x" : "-rw-r--r--",
                                      static_cast<unsigned long>(fd.nFileSizeLow),
                                      fd.cFileName);
                        SendLine(data, line);
                    } while (FindNextFileA(hFind, &fd));
                    FindClose(hFind);
                }
            }
            closesocket(data);
            SendLine(client, "226 Transfer complete\r\n");
        } else if (std::strncmp(buf, "RETR ", 5) == 0) {
            std::string arg = buf + 5;
            if (!IsSafePath(arg)) { SendLine(client, "550 Invalid path\r\n"); continue; }
            FILE* f = std::fopen(ToXboxPath(cwd, arg).c_str(), "rb");
            if (!f) { SendLine(client, "550 File not found\r\n"); continue; }
            SOCKET data = AcceptDataSocket(pasvSock);
            if (data == INVALID_SOCKET) { std::fclose(f); SendLine(client, "425 Use PASV first\r\n"); continue; }

            SendLine(client, "150 Opening BINARY data connection\r\n");
            std::vector<char> chunk(32768);
            size_t r;
            while ((r = std::fread(chunk.data(), 1, chunk.size(), f)) > 0) {
                send(data, chunk.data(), static_cast<int>(r), 0);
            }
            std::fclose(f);
            closesocket(data);
            SendLine(client, "226 Transfer complete\r\n");
        } else if (std::strncmp(buf, "STOR ", 5) == 0) {
            std::string arg = buf + 5;
            if (!IsSafePath(arg)) { SendLine(client, "550 Invalid path\r\n"); continue; }
            FILE* f = std::fopen(ToXboxPath(cwd, arg).c_str(), "wb");
            if (!f) { SendLine(client, "550 Cannot create file\r\n"); continue; }
            SOCKET data = AcceptDataSocket(pasvSock);
            if (data == INVALID_SOCKET) { std::fclose(f); SendLine(client, "425 Use PASV first\r\n"); continue; }

            SendLine(client, "150 Ready to receive file\r\n");
            std::vector<char> chunk(32768);
            int r;
            while ((r = recv(data, chunk.data(), static_cast<int>(chunk.size()), 0)) > 0) {
                std::fwrite(chunk.data(), 1, static_cast<size_t>(r), f);
            }
            std::fclose(f);
            closesocket(data);
            SendLine(client, "226 Transfer complete\r\n");
        } else if (std::strncmp(buf, "MKD ", 4) == 0) {
            std::string arg = buf + 4;
            if (IsSafePath(arg) && CreateDirectoryA(ToXboxPath(cwd, arg).c_str(), nullptr)) {
                SendLine(client, "257 Directory created\r\n");
            } else {
                SendLine(client, "550 Cannot create directory\r\n");
            }
        } else if (std::strncmp(buf, "DELE ", 5) == 0) {
            std::string arg = buf + 5;
            if (IsSafePath(arg) && DeleteFileA(ToXboxPath(cwd, arg).c_str())) {
                SendLine(client, "250 File deleted\r\n");
            } else {
                SendLine(client, "550 Cannot delete file\r\n");
            }
        } else if (std::strncmp(buf, "RMD ", 4) == 0) {
            std::string arg = buf + 4;
            if (IsSafePath(arg) && RemoveDirectoryA(ToXboxPath(cwd, arg).c_str())) {
                SendLine(client, "250 Directory removed\r\n");
            } else {
                SendLine(client, "550 Cannot remove directory\r\n");
            }
        } else {
            SendLine(client, "502 Command not implemented\r\n");
        }
    }

    if (pasvSock != INVALID_SOCKET) closesocket(pasvSock);
    closesocket(client);
}

static DWORD WINAPI FtpThreadProc(LPVOID) {
    while (!g_stopFlag && g_listenSock != INVALID_SOCKET) {
        sockaddr_in clientAddr;
        int addrLen = sizeof(clientAddr);
        SOCKET client = accept(g_listenSock, reinterpret_cast<sockaddr*>(&clientAddr), &addrLen);
        if (client != INVALID_SOCKET) {
            HandleClient(client);
        }
    }
    return 0;
}
#endif

bool Server::Start(const ServerConfig& cfg) {
    if (m_running) return true;
    m_config = cfg;

#ifdef _XBOX
    XNetStartupParams xnsp;
    ZeroMemory(&xnsp, sizeof(xnsp));
    xnsp.cfgSizeOfStruct = sizeof(XNetStartupParams);
    xnsp.cfgFlags = XNET_STARTUP_BYPASS_SECURITY;
    XNetStartup(&xnsp);

    WSADATA wsa;
    if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0) return false;

    g_listenSock = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (g_listenSock == INVALID_SOCKET) return false;

    sockaddr_in addr;
    ZeroMemory(&addr, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = INADDR_ANY;
    addr.sin_port = htons(static_cast<u_short>(cfg.port));

    if (bind(g_listenSock, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) == SOCKET_ERROR ||
        listen(g_listenSock, 4) == SOCKET_ERROR) {
        closesocket(g_listenSock);
        g_listenSock = INVALID_SOCKET;
        return false;
    }

    g_activeCfg = cfg;
    g_stopFlag = false;
    g_threadHandle = CreateThread(nullptr, 0, FtpThreadProc, nullptr, 0, nullptr);
    m_running = (g_threadHandle != nullptr);
    return m_running;
#else
    m_running = true;
    return true;
#endif
}

void Server::Stop() {
    if (!m_running) return;
#ifdef _XBOX
    g_stopFlag = true;
    if (g_listenSock != INVALID_SOCKET) {
        closesocket(g_listenSock);
        g_listenSock = INVALID_SOCKET;
    }
    if (g_threadHandle) {
        WaitForSingleObject(g_threadHandle, 2000);
        CloseHandle(g_threadHandle);
        g_threadHandle = nullptr;
    }
#endif
    m_running = false;
}

bool Server::IsRunning() const {
    return m_running;
}

void Server::UpdateCredentials(const std::string& newUser, const std::string& newPassword) {
    if (!newUser.empty()) m_config.username = newUser;
    if (!newPassword.empty()) m_config.password = newPassword;
#ifdef _XBOX
    g_activeCfg = m_config;
#endif
}

std::string Server::GetLocalIP() const {
#ifdef _XBOX
    XNADDR xna;
    if (XNetGetTitleXnAddr(&xna) != XNET_GET_XNADDR_NONE) {
        char ip[32];
        std::snprintf(ip, sizeof(ip), "%u.%u.%u.%u",
                      xna.ina.S_un.S_un_b.s_b1,
                      xna.ina.S_un.S_un_b.s_b2,
                      xna.ina.S_un.S_un_b.s_b3,
                      xna.ina.S_un.S_un_b.s_b4);
        return std::string(ip);
    }
#endif
    return "0.0.0.0";
}

} // namespace FenixFTP
