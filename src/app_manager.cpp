#include "app_manager.h"

#include <algorithm>
#include <cctype>
#include <string>

#ifdef _XBOX
#include <xtl.h>
#endif

namespace FenixAppManager {

static std::string ToLower(std::string s) {
    for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

static bool IsProtectedPath(const std::string& path) {
    std::string low = ToLower(path);
    while (!low.empty() && low.back() == '\\') low.pop_back();

    // Nunca permitir apagar raízes, pasta Content, pasta Games/Emuladores inteira ou a própria Fenix
    if (low.size() <= 6) return true; // ex: "hdd1:" ou "usb0:"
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
        // Apaga o arquivo de cabeçalho STFS/GOD e a pasta ".data" (se existir)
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

    // Para jogos XEX extraídos e Emuladores: apaga a pasta do app (pai do default.xex)
    std::string appFolder = ParentDirectory(entry.execPath);
    if (appFolder.empty() || IsProtectedPath(appFolder)) return false;
    return DeleteDirectoryRecursive(appFolder);
#else
    // Valida proteções mesmo fora do Xbox
    std::string appFolder = ParentDirectory(entry.execPath);
    return !IsProtectedPath(entry.execPath) && !IsProtectedPath(appFolder);
#endif
}

} // namespace FenixAppManager
