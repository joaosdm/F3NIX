#include "app_manager.h"
#include "f3nix_compat.h"

#include <cctype>
#include <string>

namespace FenixAppManager {

static std::string ToLower(std::string s) {
    for (size_t i = 0; i < s.size(); ++i) {
        s[i] = static_cast<char>(std::tolower(static_cast<unsigned char>(s[i])));
    }
    return s;
}

static bool IsProtectedPath(const std::string& path) {
    std::string low = ToLower(path);
    while (!low.empty() && f3nix_str_back(low) == '\\') f3nix_str_pop_back(low);

    if (low.size() <= 6) return true;
    if (low == "hdd1:\\games" || low == "hdd1:\\emuladores" ||
        low == "hdd1:\\content" || low == "hdd1:\\content\\0000000000000000" ||
        low == "hdd1:\\fenix" || low == "hdd1:\\f3nix" || low == "usb0:\\games") {
        return true;
    }
    if (low.find("\\fenix") != std::string::npos || low.find("\\f3nix") != std::string::npos) return true;
    return false;
}

static std::string ParentDirectory(const std::string& path) {
    size_t pos = path.find_last_of('\\');
    if (pos == std::string::npos) return "";
    return path.substr(0, pos);
}

#ifdef _XBOX
static bool DeleteDirectoryRecursive(const std::string& dirPath) {
    if (IsProtectedPath(dirPath)) return false;

    WIN32_FIND_DATAA fd;
    HANDLE hFind = FindFirstFileA((dirPath + "\\*").c_str(), &fd);
    if (hFind != INVALID_HANDLE_VALUE) {
        do {
            if (fd.cFileName[0] == '.' &&
                (fd.cFileName[1] == '\0' || (fd.cFileName[1] == '.' && fd.cFileName[2] == '\0'))) {
                continue;
            }
            std::string child = dirPath + "\\" + fd.cFileName;
            if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
                DeleteDirectoryRecursive(child);
            } else {
                SetFileAttributesA(child.c_str(), FILE_ATTRIBUTE_NORMAL);
                DeleteFileA(child.c_str());
            }
        } while (FindNextFileA(hFind, &fd));
        FindClose(hFind);
    }

    return RemoveDirectoryA(dirPath.c_str()) != FALSE;
}
#endif

bool DeleteGame(const FenixScanner::GameEntry& entry) {
    if (entry.execPath.empty()) return false;

#ifdef _XBOX
    if (entry.type == FenixScanner::GameType::Xbox360GOD ||
        entry.type == FenixScanner::GameType::Xbox360XBLA) {
        if (IsProtectedPath(entry.execPath)) return false;
        SetFileAttributesA(entry.execPath.c_str(), FILE_ATTRIBUTE_NORMAL);
        bool ok = (DeleteFileA(entry.execPath.c_str()) != FALSE);

        std::string dataDir = entry.execPath + ".data";
        DWORD attr = GetFileAttributesA(dataDir.c_str());
        if (attr != INVALID_FILE_ATTRIBUTES && (attr & FILE_ATTRIBUTE_DIRECTORY)) {
            DeleteDirectoryRecursive(dataDir);
        }
        return ok;
    }

    std::string appFolder = ParentDirectory(entry.execPath);
    if (appFolder.empty() || IsProtectedPath(appFolder)) return false;
    return DeleteDirectoryRecursive(appFolder);
#else
    std::string appFolder = ParentDirectory(entry.execPath);
    return !IsProtectedPath(entry.execPath) && !IsProtectedPath(appFolder);
#endif
}

} // namespace FenixAppManager
