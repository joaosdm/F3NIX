#pragma once

#include "f3nix_compat.h"
#include <string>
#include <vector>

namespace FenixFileManager {

struct FileItem {
    std::string name;
    std::string fullPath;
    bool isDirectory;
    uint64_t sizeBytes;

    FileItem() : isDirectory(false), sizeBytes(0) {}
};

typedef void (*ProgressCallback)(float progress01, const std::string& currentFile);

std::vector<FileItem> ListRootDrives();
std::vector<FileItem> ListDirectory(const std::string& dirPath);
bool GetDriveSpace(const std::string& rootPath, uint64_t& outFreeBytes, uint64_t& outTotalBytes);
std::string FormatByteSize(uint64_t bytes);
bool CopyFileChunked(const std::string& srcPath, const std::string& dstPath, ProgressCallback cb = 0);
bool CopyRecursive(const std::string& srcPath, const std::string& dstPath, ProgressCallback cb = 0);
bool MoveEntry(const std::string& srcPath, const std::string& dstPath, ProgressCallback cb = 0);
bool CreateFolder(const std::string& dirPath);
bool DeleteEntry(const std::string& path);

} // namespace FenixFileManager
