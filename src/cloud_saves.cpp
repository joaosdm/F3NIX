#include "cloud_saves.h"
#include "file_manager.h"

namespace FenixCloudSaves {

static void UploadDirRecursive(const FenixCloud::Client& client, const std::string& localDir,
                               const std::string& remoteDir, SyncReport& report, int depth) {
    if (depth > 3) return;
    std::vector<FenixFileManager::FileItem> items = FenixFileManager::ListDirectory(localDir);
    for (std::size_t i = 0; i < items.size(); ++i) {
        const FenixFileManager::FileItem& item = items[i];
        // Skip 0000000000000000 (shared GOD games, not personal saves)
        if (depth == 0 && item.name == "0000000000000000") continue;

        std::string remotePath = remoteDir + "/" + item.name;
        if (item.isDirectory) {
            UploadDirRecursive(client, item.fullPath, remotePath, report, depth + 1);
        } else {
            if (client.UploadFile(item.fullPath, remotePath)) {
                report.uploaded++;
            } else {
                report.failed++;
            }
        }
    }
}

SyncReport BackupProfileSaves(const FenixCloud::CloudConfig& cfg, const std::string& profileDir) {
    SyncReport report;
    if (!cfg.enabled || cfg.host.empty()) return report;
    FenixCloud::Client client(cfg);
    if (!client.Ping()) return report;
    UploadDirRecursive(client, profileDir, "/Saves", report, 0);
    return report;
}

SyncReport RestoreCloudSaves(const FenixCloud::CloudConfig& cfg, const std::string& localDest) {
    SyncReport report;
    if (!cfg.enabled || cfg.host.empty()) return report;
    FenixCloud::Client client(cfg);
    if (!client.Ping()) return report;

    FenixFileManager::CreateFolder(localDest);
    std::vector<FenixCloud::RemoteEntry> entries = client.ListFolder("/Saves");
    for (std::size_t i = 0; i < entries.size(); ++i) {
        if (entries[i].isDirectory) continue;
        std::string remotePath = "/Saves/" + entries[i].name;
        std::string localPath = localDest + "\\" + entries[i].name;
        if (client.DownloadFile(remotePath, localPath)) {
            report.downloaded++;
        } else {
            report.failed++;
        }
    }
    return report;
}

} // namespace FenixCloudSaves
