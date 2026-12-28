#pragma once

#include "f3nix_compat.h"
#include <map>
#include <string>

namespace FenixPlaytime {

class Tracker {
public:
    bool Load(const std::string& dbPath = "Hdd1:\\F3NIX\\Cache\\playtime.db");
    bool Save(const std::string& dbPath = "Hdd1:\\F3NIX\\Cache\\playtime.db") const;

    void RecordLaunch(const std::string& gameKey);
    void AddMinutes(const std::string& gameKey, uint32_t minutes);
    uint32_t GetMinutes(const std::string& gameKey) const;
    uint32_t GetLaunchCount(const std::string& gameKey) const;
    std::string FormatPlaytime(const std::string& gameKey) const;

private:
    struct Entry {
        uint32_t minutes;
        uint32_t launches;
        Entry() : minutes(0), launches(0) {}
    };
    std::map<std::string, Entry> m_entries;
};

} // namespace FenixPlaytime
