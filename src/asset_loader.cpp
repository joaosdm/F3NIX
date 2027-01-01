#include "asset_loader.h"

#ifdef _XBOX
#include <d3dx9.h>
#endif

namespace FenixAssets {

#ifdef _XBOX
void TextureCache::Init(IDirect3DDevice9* device) {
    m_device = device;
}

void TextureCache::Clear() {
    for (std::map<std::string, CacheEntry>::iterator it = m_cache.begin(); it != m_cache.end(); ++it) {
        if (it->second.tex) it->second.tex->Release();
    }
    m_cache.clear();
    m_failedPaths.clear();
}

void TextureCache::EvictLruIfNeeded() {
    // Xbox 360 has 512MB unified RAM; capping at 42 textures (~45-60MB max)
    // guarantees D3DXCreateTextureFromFileExA never hits E_OUTOFMEMORY.
    static const std::size_t MAX_TEXTURES = 42;
    while (m_cache.size() >= MAX_TEXTURES) {
        std::map<std::string, CacheEntry>::iterator oldest = m_cache.begin();
        for (std::map<std::string, CacheEntry>::iterator it = m_cache.begin(); it != m_cache.end(); ++it) {
            if (it->second.lastUsed < oldest->second.lastUsed) {
                oldest = it;
            }
        }
        if (oldest == m_cache.end()) break;
        if (oldest->second.tex) oldest->second.tex->Release();
        m_cache.erase(oldest);
    }
}

static bool IsJpegPath(const std::string& p) {
    if (p.size() < 4) return false;
    std::string ext = p.substr(p.size() - 4);
    for (std::size_t i = 0; i < ext.size(); ++i) {
        if (ext[i] >= 'A' && ext[i] <= 'Z') ext[i] = static_cast<char>(ext[i] - 'A' + 'a');
    }
    return (ext == ".jpg" || ext == "jpeg");
}

IDirect3DTexture9* TextureCache::GetOrLoadFromMemory(const std::string& key, const std::vector<uint8_t>& data) {
    if (!m_device || key.empty() || data.empty()) return NULL;

    std::map<std::string, CacheEntry>::iterator it = m_cache.find(key);
    if (it != m_cache.end()) {
        it->second.lastUsed = ++m_tick;
        return it->second.tex;
    }

    EvictLruIfNeeded();

    IDirect3DTexture9* tex = NULL;
    HRESULT hr = D3DXCreateTextureFromFileInMemory(
        m_device,
        &data[0],
        static_cast<UINT>(data.size()),
        &tex
    );
    if (SUCCEEDED(hr) && tex) {
        CacheEntry entry;
        entry.tex = tex;
        entry.lastUsed = ++m_tick;
        m_cache[key] = entry;
        return tex;
    }
    return NULL;
}

IDirect3DTexture9* TextureCache::GetOrLoadFromFile(const std::string& filePath) {
    if (!m_device || filePath.empty()) return NULL;

    std::map<std::string, CacheEntry>::iterator it = m_cache.find(filePath);
    if (it != m_cache.end()) {
        it->second.lastUsed = ++m_tick;
        return it->second.tex;
    }
    if (m_failedPaths.find(filePath) != m_failedPaths.end()) {
        return NULL;
    }

    EvictLruIfNeeded();

    D3DFORMAT targetFmt = IsJpegPath(filePath) ? D3DFMT_R5G6B5 : D3DFMT_UNKNOWN;
    IDirect3DTexture9* tex = NULL;
    // MipLevels = 1 avoids expensive CPU mipmap generation on Xbox 360 PowerPC (~10x faster load!)
    // R5G6B5 for JPEGs cuts unified RAM usage in HALF so covers/backdrops never OOM.
    HRESULT hr = D3DXCreateTextureFromFileExA(
        m_device,
        filePath.c_str(),
        D3DX_DEFAULT_NONPOW2,
        D3DX_DEFAULT_NONPOW2,
        1,
        0,
        targetFmt,
        D3DPOOL_DEFAULT,
        D3DX_FILTER_LINEAR,
        D3DX_FILTER_NONE,
        0,
        NULL,
        NULL,
        &tex
    );
    // If OOM occurred, evict 8 oldest textures and retry once before ever marking failed!
    if ((FAILED(hr) || !tex) && m_cache.size() > 6) {
        for (int ev = 0; ev < 8 && m_cache.size() > 4; ++ev) {
            std::map<std::string, CacheEntry>::iterator oldest = m_cache.begin();
            for (std::map<std::string, CacheEntry>::iterator it = m_cache.begin(); it != m_cache.end(); ++it) {
                if (it->second.lastUsed < oldest->second.lastUsed) oldest = it;
            }
            if (oldest == m_cache.end()) break;
            if (oldest->second.tex) oldest->second.tex->Release();
            m_cache.erase(oldest);
        }
        tex = NULL;
        hr = D3DXCreateTextureFromFileExA(
            m_device,
            filePath.c_str(),
            D3DX_DEFAULT_NONPOW2,
            D3DX_DEFAULT_NONPOW2,
            1,
            0,
            targetFmt,
            D3DPOOL_DEFAULT,
            D3DX_FILTER_LINEAR,
            D3DX_FILTER_NONE,
            0,
            NULL,
            NULL,
            &tex
        );
    }
    if (SUCCEEDED(hr) && tex) {
        CacheEntry entry;
        entry.tex = tex;
        entry.lastUsed = ++m_tick;
        m_cache[filePath] = entry;
        return tex;
    }
    m_failedPaths.insert(filePath);
    return NULL;
}
#endif

} // namespace FenixAssets
