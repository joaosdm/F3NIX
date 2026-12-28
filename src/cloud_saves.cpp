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

SyncReport BackupTitleSaves(const FenixCloud::CloudConfig& cfg, const std::string& titleId,
                            const std::string& profileDir) {
    SyncReport report;
    if (!cfg.enabled || cfg.host.empty() || titleId.empty()) return report;
    FenixCloud::Client client(cfg);
    if (!client.Ping()) return report;

    std::vector<FenixFileManager::FileItem> profiles = FenixFileManager::ListDirectory(profileDir);
    for (std::size_t i = 0; i < profiles.size(); ++i) {
        if (!profiles[i].isDirectory || profiles[i].name == "0000000000000000") continue;
        std::string saveDir = profiles[i].fullPath + "\\" + titleId + "\\00000001";
        std::string remoteDir = "/Saves/" + profiles[i].name + "/" + titleId + "/00000001";
        UploadDirRecursive(client, saveDir, remoteDir, report, 1);
    }
    return report;
}

static void RestoreDirRecursive(const FenixCloud::Client& client, const std::string& remoteDir,
                                const std::string& localDir, SyncReport& report, int depth) {
    if (depth > 4) return;
    FenixFileManager::CreateFolder(localDir);
    std::vector<FenixCloud::RemoteEntry> entries = client.ListFolder(remoteDir);
    for (std::size_t i = 0; i < entries.size(); ++i) {
        std::string remotePath = remoteDir + "/" + entries[i].name;
        std::string localPath = localDir + "\\" + entries[i].name;
        if (entries[i].isDirectory) {
            RestoreDirRecursive(client, remotePath, localPath, report, depth + 1);
        } else {
            if (client.DownloadFile(remotePath, localPath)) {
                report.downloaded++;
            } else {
                report.failed++;
            }
        }
    }
}

SyncReport RestoreCloudSaves(const FenixCloud::CloudConfig& cfg, const std::string& localDest) {
    SyncReport report;
    if (!cfg.enabled || cfg.host.empty()) return report;
    FenixCloud::Client client(cfg);
    if (!client.Ping()) return report;

    RestoreDirRecursive(client, "/Saves", localDest, report, 0);
    return report;
}

} // namespace FenixCloudSaves
