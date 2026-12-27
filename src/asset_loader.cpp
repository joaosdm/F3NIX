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
    for (std::map<std::string, IDirect3DTexture9*>::iterator it = m_cache.begin(); it != m_cache.end(); ++it) {
        if (it->second) it->second->Release();
    }
    m_cache.clear();
}

IDirect3DTexture9* TextureCache::GetOrLoadFromMemory(const std::string& key, const std::vector<uint8_t>& data) {
    if (!m_device || key.empty() || data.empty()) return NULL;

    std::map<std::string, IDirect3DTexture9*>::iterator it = m_cache.find(key);
    if (it != m_cache.end()) return it->second;

    if (m_cache.size() >= 48) {
        Clear();
    }

    IDirect3DTexture9* tex = NULL;
    HRESULT hr = D3DXCreateTextureFromFileInMemory(
        m_device,
        &data[0],
        static_cast<UINT>(data.size()),
        &tex
    );
    if (SUCCEEDED(hr) && tex) {
        m_cache[key] = tex;
        return tex;
    }
    return NULL;
}

IDirect3DTexture9* TextureCache::GetOrLoadFromFile(const std::string& filePath) {
    if (!m_device || filePath.empty()) return NULL;

    std::map<std::string, IDirect3DTexture9*>::iterator it = m_cache.find(filePath);
    if (it != m_cache.end()) return it->second;

    if (m_cache.size() >= 48) {
        Clear();
    }

    IDirect3DTexture9* tex = NULL;
    HRESULT hr = D3DXCreateTextureFromFileA(m_device, filePath.c_str(), &tex);
    if (SUCCEEDED(hr) && tex) {
        m_cache[filePath] = tex;
        return tex;
    }
    return NULL;
}
#endif

} // namespace FenixAssets
