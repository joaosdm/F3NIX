#pragma once

#include "cloud_client.h"
#include <string>

namespace FenixDownloadQueue {

void Init();
void Shutdown();

// Queues a remote file download to run asynchronously in the background worker thread
void Enqueue(const FenixCloud::CloudConfig& cfg,
             const std::string& remotePath,
             const std::string& localPath,
             const std::string& label);

int GetPendingCount();
std::string GetStatusText();

} // namespace FenixDownloadQueue
