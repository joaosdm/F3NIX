#include "file_manager.h"
#include "f3nix_compat.h"

#include <algorithm>
#include <cstdio>
#include <vector>

namespace FenixFileManager {

static bool IsRootOrUnsafe(const std::string& path) {
    return path.size() <= 6;
}

static bool CompareFileItems(const FileItem& a, const FileItem& b) {
    if (a.isDirectory != b.isDirectory) return a.isDirectory > b.isDirectory;
    return a.name < b.name;
}

std::vector<FileItem> ListRootDrives() {
    std::vector<FileItem> drives;
    const char* roots[3] = { "Hdd1:\\", "Usb0:\\", "HddX:\\" };
    const char* names[3] = { "Hdd1 (Internal HDD)", "Usb0 (USB Drive)", "HddX (Compatibility)" };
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
    if (!base.empty() && f3nix_str_back(base) != '\\') base.push_back('\\');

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

    std::sort(items.begin(), items.end(), CompareFileItems);
    return items;
}

bool GetDriveSpace(const std::string& rootPath, uint64_t& outFreeBytes, uint64_t& outTotalBytes) {
    outFreeBytes = 0;
    outTotalBytes = 0;
#ifdef _XBOX
    ULARGE_INTEGER avail, total, freeB;
    avail.QuadPart = 0;
    total.QuadPart = 0;
    freeB.QuadPart = 0;
    std::string root = rootPath;
    if (!root.empty() && f3nix_str_back(root) != '\\') root.push_back('\\');
    if (GetDiskFreeSpaceExA(root.c_str(), &avail, &total, &freeB) != FALSE) {
        outFreeBytes = static_cast<uint64_t>(avail.QuadPart);
        outTotalBytes = static_cast<uint64_t>(total.QuadPart);
        return true;
    }
#else
    (void)rootPath;
#endif
    return false;
}

std::string FormatByteSize(uint64_t bytes) {
    char buf[32];
    const double kb = 1024.0;
    const double mb = kb * 1024.0;
    const double gb = mb * 1024.0;
    if (bytes >= static_cast<uint64_t>(gb)) {
        F3NIX_SNPRINTF(buf, sizeof(buf), "%.1f GB", static_cast<double>(bytes) / gb);
    } else if (bytes >= static_cast<uint64_t>(mb)) {
        F3NIX_SNPRINTF(buf, sizeof(buf), "%.1f MB", static_cast<double>(bytes) / mb);
    } else if (bytes >= static_cast<uint64_t>(kb)) {
        F3NIX_SNPRINTF(buf, sizeof(buf), "%.0f KB", static_cast<double>(bytes) / kb);
    } else {
        F3NIX_SNPRINTF(buf, sizeof(buf), "%u B", static_cast<unsigned int>(bytes));
    }
    return std::string(buf);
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

    std::vector<char> buf(65536);
    long copied = 0;
    size_t n = 0;
    bool ok = true;

    while ((n = std::fread(&buf[0], 1, buf.size(), in)) > 0) {
        if (std::fwrite(&buf[0], 1, n, out) != n) {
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
    return CreateDirectoryA(dirPath.c_str(), NULL) != FALSE;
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
        std::vector<FileItem> children = ListDirectory(path);
        for (size_t i = 0; i < children.size(); ++i) {
            DeleteEntry(children[i].fullPath);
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
        CreateDirectoryA(dstPath.c_str(), NULL);
        std::vector<FileItem> children = ListDirectory(srcPath);
        for (size_t i = 0; i < children.size(); ++i) {
            std::string childDst = dstPath + "\\" + children[i].name;
            if (!CopyRecursive(children[i].fullPath, childDst, cb)) return false;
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
