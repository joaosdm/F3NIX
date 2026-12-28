#include "download_queue.h"
#include "f3nix_compat.h"
#include "file_manager.h"

#include <cstdio>
#include <deque>

#ifdef _XBOX
#include <xtl.h>
#endif

namespace FenixDownloadQueue {

struct DownloadJob {
    FenixCloud::CloudConfig cfg;
    std::string remotePath;
    std::string localPath;
    std::string label;
};

static std::deque<DownloadJob> g_queue;
static std::string g_status;
static bool g_running = false;
static bool g_busy = false;

#ifdef _XBOX
static CRITICAL_SECTION g_lock;
static bool g_lockReady = false;
static HANDLE g_thread = NULL;

static std::string ParentDirOf(const std::string& path) {
    std::size_t pos = path.find_last_of("\\/");
    if (pos == std::string::npos) return "";
    return path.substr(0, pos);
}

static DWORD WINAPI WorkerThreadProc(LPVOID) {
    while (g_running) {
        DownloadJob job;
        bool hasJob = false;

        EnterCriticalSection(&g_lock);
        if (!g_queue.empty()) {
            job = g_queue.front();
            g_queue.pop_front();
            g_busy = true;
            char buf[160];
            F3NIX_SNPRINTF(buf, sizeof(buf), "Downloading: %s (%d queued)",
                           job.label.c_str(), static_cast<int>(g_queue.size()));
            g_status = buf;
            hasJob = true;
        } else {
            g_busy = false;
        }
        LeaveCriticalSection(&g_lock);

        if (!hasJob) {
            Sleep(100);
            continue;
        }

        std::string parent = ParentDirOf(job.localPath);
        if (!parent.empty()) {
            FenixFileManager::CreateFolder(parent);
        }

        // Preserve original file once (.f3nix.bak) before overwriting with a Mod/Translation
        DWORD attr = GetFileAttributesA(job.localPath.c_str());
        if (attr != INVALID_FILE_ATTRIBUTES && !(attr & FILE_ATTRIBUTE_DIRECTORY)) {
            std::string bakPath = job.localPath + ".f3nix.bak";
            if (GetFileAttributesA(bakPath.c_str()) == INVALID_FILE_ATTRIBUTES) {
                CopyFileA(job.localPath.c_str(), bakPath.c_str(), TRUE);
            }
        }

        FenixCloud::Client client(job.cfg);
        bool ok = client.DownloadFile(job.remotePath, job.localPath);

        EnterCriticalSection(&g_lock);
        char doneBuf[160];
        F3NIX_SNPRINTF(doneBuf, sizeof(doneBuf), "%s: %s",
                       ok ? "Downloaded" : "Download failed", job.label.c_str());
        g_status = doneBuf;
        g_busy = false;
        LeaveCriticalSection(&g_lock);
    }
    return 0;
}
#endif

void Init() {
#ifdef _XBOX
    if (g_running) return;
    if (!g_lockReady) {
        InitializeCriticalSection(&g_lock);
        g_lockReady = true;
    }
    g_running = true;
    g_thread = CreateThread(NULL, 65536, WorkerThreadProc, NULL, 0, NULL);
#endif
}

void Shutdown() {
#ifdef _XBOX
    if (!g_running) return;
    g_running = false;
    if (g_thread) {
        WaitForSingleObject(g_thread, 1500);
        CloseHandle(g_thread);
        g_thread = NULL;
    }
    if (g_lockReady) {
        DeleteCriticalSection(&g_lock);
        g_lockReady = false;
    }
#endif
}

void Enqueue(const FenixCloud::CloudConfig& cfg,
             const std::string& remotePath,
             const std::string& localPath,
             const std::string& label) {
    if (!cfg.enabled || cfg.host.empty() || remotePath.empty() || localPath.empty()) return;
    DownloadJob job;
    job.cfg = cfg;
    job.remotePath = remotePath;
    job.localPath = localPath;
    job.label = label.empty() ? remotePath : label;

#ifdef _XBOX
    if (!g_running) Init();
    EnterCriticalSection(&g_lock);
    g_queue.push_back(job);
    char buf[160];
    F3NIX_SNPRINTF(buf, sizeof(buf), "Queued: %s (%d pending)",
                   job.label.c_str(), static_cast<int>(g_queue.size()));
    g_status = buf;
    LeaveCriticalSection(&g_lock);
#else
    g_queue.push_back(job);
    g_status = "Queued: " + job.label;
#endif
}

int GetPendingCount() {
#ifdef _XBOX
    if (!g_lockReady) return 0;
    EnterCriticalSection(&g_lock);
    int n = static_cast<int>(g_queue.size()) + (g_busy ? 1 : 0);
    LeaveCriticalSection(&g_lock);
    return n;
#else
    return static_cast<int>(g_queue.size());
#endif
}

std::string GetStatusText() {
#ifdef _XBOX
    if (!g_lockReady) return "";
    EnterCriticalSection(&g_lock);
    std::string s = g_status;
    LeaveCriticalSection(&g_lock);
    return s;
#else
    return g_status;
#endif
}

} // namespace FenixDownloadQueue
