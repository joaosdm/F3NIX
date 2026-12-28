#include "playtime.h"

#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <sstream>

namespace FenixPlaytime {

bool Tracker::Load(const std::string& dbPath) {
    m_entries.clear();
    std::ifstream in(dbPath.c_str());
    if (!in.is_open()) return false;

    std::string line;
    while (std::getline(in, line)) {
        if (!line.empty() && f3nix_str_back(line) == '\r') f3nix_str_pop_back(line);
        std::size_t p1 = line.find('|');
        if (p1 == std::string::npos) continue;
        std::size_t p2 = line.find('|', p1 + 1);
        if (p2 == std::string::npos) continue;

        std::string key = line.substr(0, p1);
        Entry e;
        e.minutes = static_cast<uint32_t>(std::strtoul(line.substr(p1 + 1, p2 - p1 - 1).c_str(), NULL, 10));
        e.launches = static_cast<uint32_t>(std::strtoul(line.substr(p2 + 1).c_str(), NULL, 10));
        if (!key.empty()) {
            m_entries[key] = e;
        }
    }
    return true;
}

bool Tracker::Save(const std::string& dbPath) const {
    std::string tmpPath = dbPath + ".tmp";
    std::ofstream out(tmpPath.c_str(), std::ios::trunc);
    if (!out.is_open()) return false;

    for (std::map<std::string, Entry>::const_iterator it = m_entries.begin(); it != m_entries.end(); ++it) {
        out << it->first << "|" << it->second.minutes << "|" << it->second.launches << "\n";
    }
    out.close();

#ifdef _XBOX
    DeleteFileA(dbPath.c_str());
    MoveFileA(tmpPath.c_str(), dbPath.c_str());
#else
    std::remove(dbPath.c_str());
    std::rename(tmpPath.c_str(), dbPath.c_str());
#endif
    return true;
}

void Tracker::RecordLaunch(const std::string& gameKey) {
    if (gameKey.empty()) return;
    Entry& e = m_entries[gameKey];
    e.launches++;
    // Minimum session credit (5 min) when launching from dashboard
    if (e.minutes == 0) e.minutes = 5;
}

void Tracker::AddMinutes(const std::string& gameKey, uint32_t minutes) {
    if (gameKey.empty()) return;
    m_entries[gameKey].minutes += minutes;
}

uint32_t Tracker::GetMinutes(const std::string& gameKey) const {
    std::map<std::string, Entry>::const_iterator it = m_entries.find(gameKey);
    return (it != m_entries.end()) ? it->second.minutes : 0;
}

uint32_t Tracker::GetLaunchCount(const std::string& gameKey) const {
    std::map<std::string, Entry>::const_iterator it = m_entries.find(gameKey);
    return (it != m_entries.end()) ? it->second.launches : 0;
}

std::string Tracker::FormatPlaytime(const std::string& gameKey) const {
    uint32_t mins = GetMinutes(gameKey);
    uint32_t launches = GetLaunchCount(gameKey);
    if (mins == 0 && launches == 0) return "Not played yet";

    char buf[64];
    if (mins >= 60) {
        uint32_t hrs = mins / 60;
        uint32_t rem = mins % 60;
        F3NIX_SNPRINTF(buf, sizeof(buf), "%uh %um played (%u launches)", hrs, rem, launches);
    } else {
        F3NIX_SNPRINTF(buf, sizeof(buf), "%um played (%u launches)", mins, launches);
    }
    return buf;
}

} // namespace FenixPlaytime
