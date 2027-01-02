#include "tv_audio.h"
#include "f3nix_compat.h"

#include <cstring>
#include <vector>

#ifdef _XBOX
#include <xtl.h>
#include <winsockx.h>

extern "C" {
    DWORD __stdcall XexGetModuleHandle(LPCSTR moduleName, PHANDLE hand);
    DWORD __stdcall XexGetProcedureAddress(HANDLE hand, DWORD dwOrdinal, PVOID* pvAddress);
}

typedef DWORD (__cdecl *PFN_XAudioRegisterRenderDriverClient)(DWORD* pCallbackAndArg, DWORD* pOutClientHandle);
typedef DWORD (__cdecl *PFN_XAudioUnregisterRenderDriverClient)(DWORD clientHandle);
typedef DWORD (__cdecl *PFN_XAudioSubmitRenderDriverFrame)(DWORD clientHandle, PVOID pSamples);
#endif

namespace FenixTvAudio {

#ifdef _XBOX
// 48 kHz * 2 channels * 2 bytes = 192,000 bytes/sec; 256 KB ring holds ~1.36s of stereo PCM
static const std::size_t RING_CAP = 262144;
static uint8_t g_ring[RING_CAP];
static volatile std::size_t g_ringRead = 0;
static volatile std::size_t g_ringWrite = 0;
static CRITICAL_SECTION g_ringCs;
static bool g_ringCsInit = false;

static volatile bool g_running = false;
static volatile bool g_paused = false;
static volatile bool g_threadActive = false;
static volatile uint32_t g_channelGen = 0;
static uint8_t g_alignTail[4];
static std::size_t g_alignTailLen = 0;
static FenixCloud::CloudConfig g_cfg;
static std::string g_channelId;

static PFN_XAudioRegisterRenderDriverClient   g_pfnRegister = NULL;
static PFN_XAudioUnregisterRenderDriverClient g_pfnUnregister = NULL;
static PFN_XAudioSubmitRenderDriverFrame      g_pfnSubmit = NULL;
static DWORD g_driverHandle = 0;
static bool g_driverRegistered = false;

// 6 planar channels x 256 float32 samples = 6144 bytes, 16-byte aligned for Xbox 360 DMA
__declspec(align(16)) static float g_planarFrame[6 * 256];

static bool ResolveKernelAudio() {
    if (g_pfnRegister && g_pfnUnregister && g_pfnSubmit) return true;
    HANDLE hKrnl = NULL;
    if (XexGetModuleHandle("xboxkrnl.exe", &hKrnl) != 0 || !hKrnl) return false;
    PVOID p1 = NULL, p2 = NULL, p3 = NULL;
    if (XexGetProcedureAddress(hKrnl, 0x1F3, &p1) != 0 || !p1) return false;
    if (XexGetProcedureAddress(hKrnl, 0x1F4, &p2) != 0 || !p2) return false;
    if (XexGetProcedureAddress(hKrnl, 0x1F5, &p3) != 0 || !p3) return false;
    g_pfnRegister   = reinterpret_cast<PFN_XAudioRegisterRenderDriverClient>(p1);
    g_pfnUnregister = reinterpret_cast<PFN_XAudioUnregisterRenderDriverClient>(p2);
    g_pfnSubmit     = reinterpret_cast<PFN_XAudioSubmitRenderDriverFrame>(p3);
    return true;
}

static void RingClear() {
    if (!g_ringCsInit) return;
    EnterCriticalSection(&g_ringCs);
    g_ringRead = 0;
    g_ringWrite = 0;
    g_alignTailLen = 0;
    LeaveCriticalSection(&g_ringCs);
}

static std::size_t RingAvailable() {
    std::size_t w = g_ringWrite;
    std::size_t r = g_ringRead;
    return (w >= r) ? (w - r) : (RING_CAP - r + w);
}

static void RingPushAligned4(const uint8_t* data, std::size_t len) {
    // len MUST be a multiple of 4 (1 stereo 16-bit frame = 4 bytes)
    if (len == 0) return;
    std::size_t freeSpace = (RING_CAP - 4) - RingAvailable();
    if (len > freeSpace) {
        // Round drop UP to a multiple of 4 bytes so stereo 16-bit framing NEVER misaligns!
        std::size_t drop = ((len - freeSpace) + 3u) & ~static_cast<std::size_t>(3u);
        if (drop >= RING_CAP) {
            g_ringRead = 0;
            g_ringWrite = 0;
        } else {
            g_ringRead = (g_ringRead + drop) % RING_CAP;
        }
    }
    std::size_t first = RING_CAP - g_ringWrite;
    if (first > len) first = len;
    std::memcpy(g_ring + g_ringWrite, data, first);
    if (len > first) {
        std::memcpy(g_ring, data + first, len - first);
    }
    g_ringWrite = (g_ringWrite + len) % RING_CAP;
}

static void RingPush(const uint8_t* data, std::size_t len) {
    if (!data || len == 0 || !g_ringCsInit) return;
    EnterCriticalSection(&g_ringCs);

    // Complete any partial 4-byte stereo sample left over from previous TCP recv()
    if (g_alignTailLen > 0) {
        std::size_t need = 4 - g_alignTailLen;
        if (len < need) {
            std::memcpy(g_alignTail + g_alignTailLen, data, len);
            g_alignTailLen += len;
            LeaveCriticalSection(&g_ringCs);
            return;
        }
        std::memcpy(g_alignTail + g_alignTailLen, data, need);
        RingPushAligned4(g_alignTail, 4);
        g_alignTailLen = 0;
        data += need;
        len -= need;
    }

    std::size_t alignedLen = len & ~static_cast<std::size_t>(3u);
    if (alignedLen > 0) {
        RingPushAligned4(data, alignedLen);
    }
    std::size_t rem = len - alignedLen;
    if (rem > 0) {
        std::memcpy(g_alignTail, data + alignedLen, rem);
        g_alignTailLen = rem;
    }
    LeaveCriticalSection(&g_ringCs);
}

static bool RingPop(uint8_t* dst, std::size_t len) {
    if (!g_ringCsInit) return false;
    EnterCriticalSection(&g_ringCs);
    if (RingAvailable() < len) {
        LeaveCriticalSection(&g_ringCs);
        return false;
    }
    std::size_t first = RING_CAP - g_ringRead;
    if (first > len) first = len;
    std::memcpy(dst, g_ring + g_ringRead, first);
    if (len > first) {
        std::memcpy(dst + first, g_ring, len - first);
    }
    g_ringRead = (g_ringRead + len) % RING_CAP;
    LeaveCriticalSection(&g_ringCs);
    return true;
}

static void __cdecl AudioRenderCallback(void* /*ctx*/) {
    if (!g_driverRegistered || !g_pfnSubmit) return;
    std::memset(g_planarFrame, 0, sizeof(g_planarFrame));

    if (g_running && !g_paused) {
        // 256 stereo 16-bit big-endian samples = 1024 bytes
        uint8_t pcm[256 * 4];
        if (RingPop(pcm, sizeof(pcm))) {
            const int16_t* s = reinterpret_cast<const int16_t*>(pcm);
            const float invScale = 1.0f / 32768.0f;
            float* fl = g_planarFrame;
            float* fr = g_planarFrame + 256;
            for (int i = 0; i < 256; ++i) {
                float l = static_cast<float>(s[i * 2 + 0]) * invScale;
                float r = static_cast<float>(s[i * 2 + 1]) * invScale;
                if (l > 0.95f) l = 0.95f; else if (l < -0.95f) l = -0.95f;
                if (r > 0.95f) r = 0.95f; else if (r < -0.95f) r = -0.95f;
                fl[i] = l;
                fr[i] = r;
            }
        }
    }
    g_pfnSubmit(g_driverHandle, g_planarFrame);
}

static bool EnsureDriverStarted() {
    if (g_driverRegistered) return true;
    if (!ResolveKernelAudio()) return false;
    DWORD cbPair[2];
    cbPair[0] = reinterpret_cast<DWORD>(&AudioRenderCallback);
    cbPair[1] = 0;
    DWORD handle = 0;
    if (g_pfnRegister(cbPair, &handle) == 0 && handle != 0) {
        g_driverHandle = handle;
        g_driverRegistered = true;
        return true;
    }
    return false;
}

static void ShutdownDriver() {
    if (g_driverRegistered && g_pfnUnregister) {
        g_pfnUnregister(g_driverHandle);
    }
    g_driverRegistered = false;
    g_driverHandle = 0;
}

struct AudioStreamCtx {
    uint32_t gen;
};

static bool AudioShouldContinue(void* userData) {
    AudioStreamCtx* ctx = static_cast<AudioStreamCtx*>(userData);
    return g_running && ctx && (ctx->gen == g_channelGen);
}

static void AudioOnChunk(const uint8_t* data, std::size_t size, void* userData) {
    AudioStreamCtx* ctx = static_cast<AudioStreamCtx*>(userData);
    if (!g_running || !ctx || ctx->gen != g_channelGen || g_paused) return;
    RingPush(data, size);
}

static DWORD WINAPI AudioNetThreadProc(LPVOID /*param*/) {
    EnsureDriverStarted();
    while (g_running) {
        if (g_paused || g_channelId.empty()) {
            Sleep(60);
            continue;
        }
        AudioStreamCtx ctx;
        ctx.gen = g_channelGen;
        std::string chSnap = g_channelId;
        FenixCloud::Client client(g_cfg);
        std::string url = "/api/tv/audio?id=" + chSnap;
        if (!client.StreamRawBytes(url, AudioShouldContinue, AudioOnChunk, &ctx)) {
            Sleep(400);
        }
    }
    ShutdownDriver();
    RingClear();
    g_threadActive = false;
    return 0;
}
#endif

void Start(const FenixCloud::CloudConfig& cfg, const std::string& channelId) {
#ifdef _XBOX
    if (!g_ringCsInit) {
        InitializeCriticalSection(&g_ringCs);
        g_ringCsInit = true;
    }
    g_cfg = cfg;
    g_channelId = channelId;
    g_paused = false;
    RingClear();
    g_channelGen++;
    g_running = true;
    if (!g_threadActive) {
        g_threadActive = true;
        HANDLE h = CreateThread(NULL, 0, AudioNetThreadProc, NULL, 0, NULL);
        if (h) CloseHandle(h);
        else g_threadActive = false;
    }
#else
    (void)cfg; (void)channelId;
#endif
}

void SwitchChannel(const std::string& channelId) {
#ifdef _XBOX
    g_channelId = channelId;
    RingClear();
    g_channelGen++;
#else
    (void)channelId;
#endif
}

void SetPaused(bool paused) {
#ifdef _XBOX
    g_paused = paused;
    if (paused) RingClear();
#else
    (void)paused;
#endif
}

void Stop() {
#ifdef _XBOX
    g_running = false;
    g_channelGen++;
    RingClear();
#endif
}

} // namespace FenixTvAudio
