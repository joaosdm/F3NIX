#include "file_manager.h"

#include <algorithm>
#include <cstdio>
#include <vector>

#ifdef _XBOX
#include <xtl.h>
#endif

namespace FenixFileManager {

static bool IsRootOrUnsafe(const std::string& path) {
    if (path.size() <= 6) return true; // ex: "Hdd1:\" ou "Usb0:\"
    return false;
}

std::vector<FileItem> ListRootDrives() {
    std::vector<FileItem> drives;
    const char* roots[] = { "Hdd1:\\", "Usb0:\\", "HddX:\\" };
    const char* names[] = { "Hdd1 (Internal HDD)", "Usb0 (USB Drive)", "HddX (Compatibility)" };
    for (int i = 0; i < 3; ++i) {
        FileItem item;
        item.name = names[i];
        item.fullPath = roots[i];
        item.isDirectory = true;
        drives.push_back(item);
    }
    return drives;
}

std::vector<FileItem> ListDirectory(const std::string& dirPath) {
    std::vector<FileItem> items;
    if (dirPath.empty() || dirPath == "/") {
        return ListRootDrives();
    }

#ifdef _XBOX
    std::string base = dirPath;
    if (!base.empty() && base.back() != '\\') base.push_back('\\');

    WIN32_FIND_DATAA fd;
    HANDLE hFind = FindFirstFileA((base + "*").c_str(), &fd);
    if (hFind == INVALID_HANDLE_VALUE) return items;

    do {
        if (fd.cFileName[0] == '.' &&
            (fd.cFileName[1] == '\0' || (fd.cFileName[1] == '.' && fd.cFileName[2] == '\0'))) {
            continue;
        }
        FileItem entry;
        entry.name = fd.cFileName;
        entry.fullPath = base + fd.cFileName;
        entry.isDirectory = (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
        entry.sizeBytes = (static_cast<uint64_t>(fd.nFileSizeHigh) << 32) | fd.nFileSizeLow;
        items.push_back(entry);
    } while (FindNextFileA(hFind, &fd));

    FindClose(hFind);
#else
    (void)dirPath;
#endif

    std::sort(items.begin(), items.end(), [](const FileItem& a, const FileItem& b) {
        if (a.isDirectory != b.isDirectory) return a.isDirectory > b.isDirectory;
        return a.name < b.name;
    });
    return items;
}

bool CopyFileChunked(const std::string& srcPath, const std::string& dstPath, ProgressCallback cb) {
    FILE* in = std::fopen(srcPath.c_str(), "rb");
    if (!in) return false;

    std::fseek(in, 0, SEEK_END);
    long totalSize = std::ftell(in);
    std::fseek(in, 0, SEEK_SET);

    FILE* out = std::fopen(dstPath.c_str(), "wb");
    if (!out) {
        std::fclose(in);
        return false;
    }

    std::vector<char> buf(65536); // Blocos de 64 KB
    long copied = 0;
    size_t n = 0;
    bool ok = true;

    while ((n = std::fread(buf.data(), 1, buf.size(), in)) > 0) {
        if (std::fwrite(buf.data(), 1, n, out) != n) {
            ok = false;
            break;
        }
        copied += static_cast<long>(n);
        if (cb && totalSize > 0) {
            cb(static_cast<float>(copied) / static_cast<float>(totalSize), srcPath);
        }
    }

    std::fclose(out);
    std::fclose(in);
    return ok;
}

bool CreateFolder(const std::string& dirPath) {
    if (dirPath.empty()) return false;
#ifdef _XBOX
    return CreateDirectoryA(dirPath.c_str(), nullptr) != FALSE;
#else
    return false;
#endif
}

bool DeleteEntry(const std::string& path) {
    if (IsRootOrUnsafe(path)) return false;
#ifdef _XBOX
    DWORD attr = GetFileAttributesA(path.c_str());
    if (attr == INVALID_FILE_ATTRIBUTES) return false;

    if (attr & FILE_ATTRIBUTE_DIRECTORY) {
        auto children = ListDirectory(path);
        for (const auto& c : children) {
            DeleteEntry(c.fullPath);
        }
        return RemoveDirectoryA(path.c_str()) != FALSE;
    }
    SetFileAttributesA(path.c_str(), FILE_ATTRIBUTE_NORMAL);
    return DeleteFileA(path.c_str()) != FALSE;
#else
    return false;
#endif
}

bool CopyRecursive(const std::string& srcPath, const std::string& dstPath, ProgressCallback cb) {
#ifdef _XBOX
    DWORD attr = GetFileAttributesA(srcPath.c_str());
    if (attr == INVALID_FILE_ATTRIBUTES) return false;

    if (attr & FILE_ATTRIBUTE_DIRECTORY) {
        CreateDirectoryA(dstPath.c_str(), nullptr);
        auto children = ListDirectory(srcPath);
        for (const auto& c : children) {
            std::string childDst = dstPath + "\\" + c.name;
            if (!CopyRecursive(c.fullPath, childDst, cb)) return false;
        }
        return true;
    }
    return CopyFileChunked(srcPath, dstPath, cb);
#else
    return CopyFileChunked(srcPath, dstPath, cb);
#endif
}

bool MoveEntry(const std::string& srcPath, const std::string& dstPath, ProgressCallback cb) {
    if (IsRootOrUnsafe(srcPath)) return false;
#ifdef _XBOX
    if (MoveFileA(srcPath.c_str(), dstPath.c_str()) != FALSE) {
        return true;
    }
#endif
    if (CopyRecursive(srcPath, dstPath, cb)) {
        return DeleteEntry(srcPath);
    }
    return false;
}

} // namespace FenixFileManager
