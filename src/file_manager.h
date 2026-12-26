#pragma once

#include <stdint.h>
#include <string>
#include <vector>

namespace FenixFileManager {

struct FileItem {
    std::string name;
    std::string fullPath;
    bool isDirectory = false;
    uint64_t sizeBytes = 0;
};

using ProgressCallback = void(*)(float progress01, const std::string& currentFile);

// Lista unidades raiz disponíveis ("Hdd1:\\", "Usb0:\\", "HddX:\\")
std::vector<FileItem> ListRootDrives();

// Lista arquivos e pastas de um diretório (pastas primeiro, depois arquivos)
std::vector<FileItem> ListDirectory(const std::string& dirPath);

// Copia um arquivo em blocos de 64 KB com callback de progresso opcional
bool CopyFileChunked(const std::string& srcPath, const std::string& dstPath, ProgressCallback cb = nullptr);

// Copia arquivo ou pasta recursivamente (ex: Usb0:\Games\Halo -> Hdd1:\Games\Halo)
bool CopyRecursive(const std::string& srcPath, const std::string& dstPath, ProgressCallback cb = nullptr);

// Move/renomeia (entre mesma unidade ou entre Usb0: e Hdd1:)
bool MoveEntry(const std::string& srcPath, const std::string& dstPath, ProgressCallback cb = nullptr);

// Cria pasta e apaga arquivo/pasta com proteção contra raízes
bool CreateFolder(const std::string& dirPath);
bool DeleteEntry(const std::string& path);

} // namespace FenixFileManager
