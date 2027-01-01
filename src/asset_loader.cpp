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
    static const std::size_t MAX_TEXTURES = 128;
    if (m_cache.size() < MAX_TEXTURES) return;

    std::map<std::string, CacheEntry>::iterator oldest = m_cache.begin();
    for (std::map<std::string, CacheEntry>::iterator it = m_cache.begin(); it != m_cache.end(); ++it) {
        if (it->second.lastUsed < oldest->second.lastUsed) {
            oldest = it;
        }
    }
    if (oldest != m_cache.end()) {
        if (oldest->second.tex) oldest->second.tex->Release();
        m_cache.erase(oldest);
    }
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

    IDirect3DTexture9* tex = NULL;
    // MipLevels = 1 avoids expensive CPU mipmap generation on Xbox 360 PowerPC (~10x faster load!)
    HRESULT hr = D3DXCreateTextureFromFileExA(
        m_device,
        filePath.c_str(),
        D3DX_DEFAULT_NONPOW2,
        D3DX_DEFAULT_NONPOW2,
        1,
        0,
        D3DFMT_UNKNOWN,
        D3DPOOL_DEFAULT,
        D3DX_FILTER_LINEAR,
        D3DX_FILTER_NONE,
        0,
        NULL,
        NULL,
        &tex
    );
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
