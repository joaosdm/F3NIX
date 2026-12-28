#include "dev_capture.h"

#if defined(_XBOX) && defined(F3NIX_DEV_CAPTURE)
#include <d3dx9.h>
#include <cstring>

namespace FenixDevCapture {

static CRITICAL_SECTION g_lock;
static bool g_lockInit = false;
static std::vector<uint8_t> g_latestJpeg;
static DWORD g_lastCaptureTick = 0;

static void EnsureLock() {
    if (!g_lockInit) {
        InitializeCriticalSection(&g_lock);
        g_lockInit = true;
    }
}

void CaptureFrame(IDirect3DDevice9* device) {
    if (!device) return;
    EnsureLock();

    // Throttle to ~15 FPS (every 66 ms) so dashboard stays smooth at 60 FPS
    DWORD now = GetTickCount();
    if (now - g_lastCaptureTick < 66) return;
    g_lastCaptureTick = now;

    IDirect3DSurface9* backBuf = NULL;
    if (FAILED(device->GetBackBuffer(0, 0, D3DBACKBUFFER_TYPE_MONO, &backBuf)) || !backBuf) {
        return;
    }

    ID3DXBuffer* jpgBuf = NULL;
    HRESULT hr = D3DXSaveSurfaceToFileInMemory(&jpgBuf, D3DXIFF_JPG, backBuf, NULL, NULL);
    backBuf->Release();

    if (SUCCEEDED(hr) && jpgBuf) {
        const uint8_t* ptr = static_cast<const uint8_t*>(jpgBuf->GetBufferPointer());
        DWORD sz = jpgBuf->GetBufferSize();
        EnterCriticalSection(&g_lock);
        g_latestJpeg.assign(ptr, ptr + sz);
        LeaveCriticalSection(&g_lock);
        jpgBuf->Release();
    }
}

bool GetLatestJpeg(std::vector<uint8_t>& outJpeg) {
    EnsureLock();
    EnterCriticalSection(&g_lock);
    bool hasData = !g_latestJpeg.empty();
    if (hasData) {
        outJpeg = g_latestJpeg;
    }
    LeaveCriticalSection(&g_lock);
    return hasData;
}

} // namespace FenixDevCapture

#else

namespace FenixDevCapture {

#ifdef _XBOX
void CaptureFrame(IDirect3DDevice9*) {}
#endif

bool GetLatestJpeg(std::vector<uint8_t>&) {
    return false;
}

} // namespace FenixDevCapture

#endif
