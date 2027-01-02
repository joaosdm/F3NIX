#include "cloud_play.h"
#include "f3nix_compat.h"

#include <cstring>

#ifdef _XBOX
#include <xtl.h>
#include <winsockx.h>
#endif

namespace FenixCloudPlay {

static std::string ExtractJsonString(const std::string& json, const char* key) {
    std::string pat = std::string("\"") + key + "\"";
    std::size_t p = json.find(pat);
    if (p == std::string::npos) return "";
    p = json.find(':', p + pat.size());
    if (p == std::string::npos) return "";
    p = json.find('"', p + 1);
    if (p == std::string::npos) return "";
    std::size_t e = json.find('"', p + 1);
    if (e == std::string::npos) return "";
    return json.substr(p + 1, e - p - 1);
}

static bool ExtractJsonBool(const std::string& json, const char* key) {
    std::string pat = std::string("\"") + key + "\"";
    std::size_t p = json.find(pat);
    if (p == std::string::npos) return false;
    p = json.find(':', p + pat.size());
    if (p == std::string::npos) return false;
    std::size_t t = json.find("true", p);
    std::size_t c = json.find_first_of(",}", p);
    return (t != std::string::npos && (c == std::string::npos || t < c));
}

static void AppendCloudEntry(std::vector<FenixScanner::GameEntry>& games,
                             const std::string& id, const std::string& title,
                             const std::string& tier, const std::string& genre,
                             const std::string& desc) {
    FenixScanner::GameEntry e;
    e.type      = FenixScanner::GameType::CloudPlay;
    e.titleId   = "PLAY_" + id;
    e.title     = title;
    e.subtitle  = tier + "  •  " + genre;
    e.synopsis  = desc;
    e.execPath  = "cloud://" + id;
    e.coverPath = "game:\\Assets\\play\\cov_" + id + ".jpg";
    e.bgPath    = "game:\\Assets\\play\\bg_" + id + ".jpg";
    games.push_back(e);
}

void LoadCloudCatalog(const FenixCloud::CloudConfig& cfg, std::vector<FenixScanner::GameEntry>& games) {
    // Remove any previous CloudPlay entries so reloading never duplicates
    std::vector<FenixScanner::GameEntry> kept;
    kept.reserve(games.size() + 16);
    for (std::size_t i = 0; i < games.size(); ++i) {
        if (games[i].type != FenixScanner::GameType::CloudPlay) {
            kept.push_back(games[i]);
        }
    }
    games.swap(kept);

    bool fetched = false;
    if (cfg.enabled && !cfg.host.empty()) {
        FenixCloud::Client client(cfg);
        std::string body;
        if (client.FetchText("/api/play/catalog", body) && !body.empty()) {
            std::size_t start = 0;
            while (start < body.size()) {
                std::size_t end = body.find('\n', start);
                if (end == std::string::npos) end = body.size();
                std::string line = body.substr(start, end - start);
                if (!line.empty() && f3nix_str_back(line) == '\r') f3nix_str_pop_back(line);
                if (!line.empty()) {
                    std::vector<std::string> parts;
                    std::size_t pos = 0;
                    while (pos <= line.size()) {
                        std::size_t bar = line.find('|', pos);
                        if (bar == std::string::npos) { parts.push_back(line.substr(pos)); break; }
                        parts.push_back(line.substr(pos, bar - pos));
                        pos = bar + 1;
                    }
                    if (parts.size() >= 5 && !parts[0].empty()) {
                        AppendCloudEntry(games, parts[0], parts[1], parts[2], parts[3], parts[4]);
                        fetched = true;
                    }
                }
                start = end + 1;
            }
        }
    }

    if (!fetched) {
        // Built-in offline fallback so F3NIX Play tab is always populated cleanly
        AppendCloudEntry(games, "fortnite",      "Fortnite",                  "Grátis no xCloud",   "Battle Royale",       "Jogue Fortnite gratuitamente na nuvem da Microsoft (sem precisar de Game Pass).");
        AppendCloudEntry(games, "forzahorizon5", "Forza Horizon 5",           "Game Pass Ultimate", "Corrida",             "Explore o México em mundo aberto com centenas de carros em 60 FPS na nuvem.");
        AppendCloudEntry(games, "gtav",          "Grand Theft Auto V",        "Game Pass Ultimate", "Ação / Mundo Aberto", "A edição aprimorada de GTA V e GTA Online rodando via Xbox Cloud Gaming.");
        AppendCloudEntry(games, "codbo6",        "Call of Duty: Black Ops 6", "Game Pass Ultimate", "FPS",                 "Campanha cinematográfica, Multiplayer e Zombies rodando direto na nuvem.");
        AppendCloudEntry(games, "eafc25",        "EA Sports FC 25",           "Game Pass Ultimate", "Esportes",            "Futebol de nova geração com modo Rush 5v5, Carreira e Ultimate Team na nuvem.");
        AppendCloudEntry(games, "haloinfinite",  "Halo Infinite",             "Game Pass Ultimate", "FPS / Sci-Fi",        "A campanha de Master Chief em Zeta Halo e o multiplayer clássico na nuvem.");
        AppendCloudEntry(games, "palworld",      "Palworld",                  "Game Pass Ultimate", "Sobrevivência / RPG", "Capture Pals, construa bases e explore um mundo aberto vibrante via nuvem.");
        AppendCloudEntry(games, "starfield",     "Starfield",                 "Game Pass Ultimate", "RPG Espacial",        "RPG espacial de nova geração da Bethesda rodando no seu Xbox 360 via nuvem.");
        AppendCloudEntry(games, "seaofthieves",  "Sea of Thieves",            "Game Pass Ultimate", "Aventura Pirata",     "Navegue, procure tesouros e enfrente batalhas navais cooperativas na nuvem.");
        AppendCloudEntry(games, "hifirush",      "Hi-Fi RUSH",                "Game Pass Ultimate", "Ação / Ritmo",        "Combate rítmico eletrizante em estilo anime rodando com fluidez na nuvem.");
        AppendCloudEntry(games, "hollowknight",  "Hollow Knight",             "Game Pass Ultimate", "Metroidvania",        "Explore as profundezas de Hallownest neste clássico aclamado via nuvem.");
        AppendCloudEntry(games, "deadcells",     "Dead Cells",                "Game Pass Ultimate", "Roguelike",           "Ação roguelike rápida e viciante com visual pixel art nítido na nuvem.");
    }
}

bool CheckPairingStatus(const FenixCloud::CloudConfig& cfg, bool& outPaired,
                        std::string& outGamertag, std::string& outRelayHost) {
    if (!cfg.enabled || cfg.host.empty()) return false;
    FenixCloud::Client client(cfg);
    std::string body;
    if (!client.FetchText("/api/play/status", body) || body.empty()) return false;
    outPaired = ExtractJsonBool(body, "paired");
    outGamertag = ExtractJsonString(body, "gamertag");
    outRelayHost = ExtractJsonString(body, "relay_host");
    return true;
}

bool StartPairing(const FenixCloud::CloudConfig& cfg, std::string& outCode, std::string& outUrl) {
    if (!cfg.enabled || cfg.host.empty()) return false;
    FenixCloud::Client client(cfg);
    std::string body;
    if (!client.FetchText("/api/play/pair/start", body) || body.empty()) return false;
    outCode = ExtractJsonString(body, "code");
    outUrl  = ExtractJsonString(body, "url");
    return !outCode.empty();
}

#ifdef _XBOX
static SOCKET g_udpSock = INVALID_SOCKET;
static sockaddr_in g_udpDst;
static bool g_udpReady = false;
#endif

bool StartSession(const FenixCloud::CloudConfig& cfg, const std::string& gameId, const std::string& relayHost) {
    if (cfg.enabled && !cfg.host.empty()) {
        FenixCloud::Client client(cfg);
        std::string body;
        client.FetchText("/api/play/start?id=" + gameId, body);
    }
#ifdef _XBOX
    StopSession();
    std::string targetIp = !relayHost.empty() ? relayHost : "189.73.131.192";
    unsigned long ip = inet_addr(targetIp.c_str());
    if (ip == INADDR_NONE) return true;

    SOCKET s = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (s == INVALID_SOCKET) return true;
    BOOL insecure = TRUE;
    setsockopt(s, SOL_SOCKET, 0x5801, reinterpret_cast<const char*>(&insecure), sizeof(insecure));

    ZeroMemory(&g_udpDst, sizeof(g_udpDst));
    g_udpDst.sin_family = AF_INET;
    g_udpDst.sin_port = htons(47992);
    g_udpDst.sin_addr.s_addr = ip;
    g_udpSock = s;
    g_udpReady = true;
#else
    (void)relayHost;
#endif
    return true;
}

void SendControllerInput(uint16_t buttons, uint8_t lt, uint8_t rt,
                         int16_t lx, int16_t ly, int16_t rx, int16_t ry) {
#ifdef _XBOX
    if (!g_udpReady || g_udpSock == INVALID_SOCKET) return;
    uint8_t pkt[16];
    pkt[0] = 'F'; pkt[1] = 'P'; pkt[2] = 'L'; pkt[3] = 'Y';
    pkt[4] = static_cast<uint8_t>((buttons >> 8) & 0xFF);
    pkt[5] = static_cast<uint8_t>(buttons & 0xFF);
    pkt[6] = lt;
    pkt[7] = rt;
    pkt[8]  = static_cast<uint8_t>((static_cast<uint16_t>(lx) >> 8) & 0xFF);
    pkt[9]  = static_cast<uint8_t>(static_cast<uint16_t>(lx) & 0xFF);
    pkt[10] = static_cast<uint8_t>((static_cast<uint16_t>(ly) >> 8) & 0xFF);
    pkt[11] = static_cast<uint8_t>(static_cast<uint16_t>(ly) & 0xFF);
    pkt[12] = static_cast<uint8_t>((static_cast<uint16_t>(rx) >> 8) & 0xFF);
    pkt[13] = static_cast<uint8_t>(static_cast<uint16_t>(rx) & 0xFF);
    pkt[14] = static_cast<uint8_t>((static_cast<uint16_t>(ry) >> 8) & 0xFF);
    pkt[15] = static_cast<uint8_t>(static_cast<uint16_t>(ry) & 0xFF);
    sendto(g_udpSock, reinterpret_cast<const char*>(pkt), 16, 0,
           reinterpret_cast<sockaddr*>(&g_udpDst), sizeof(g_udpDst));
#else
    (void)buttons; (void)lt; (void)rt; (void)lx; (void)ly; (void)rx; (void)ry;
#endif
}

void StopSession() {
#ifdef _XBOX
    if (g_udpSock != INVALID_SOCKET) {
        closesocket(g_udpSock);
        g_udpSock = INVALID_SOCKET;
    }
    g_udpReady = false;
#endif
}

} // namespace FenixCloudPlay
