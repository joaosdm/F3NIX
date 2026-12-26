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
    for (auto& kv : m_cache) {
        if (kv.second) kv.second->Release();
    }
    m_cache.clear();
}

IDirect3DTexture9* TextureCache::GetOrLoadFromMemory(const std::string& key, const std::vector<uint8_t>& data) {
    if (!m_device || key.empty() || data.empty()) return nullptr;

    auto it = m_cache.find(key);
    if (it != m_cache.end()) return it->second;

    // Limite simples de cache para preservar os 512 MB de RAM do Xbox 360
    if (m_cache.size() >= 48) {
        Clear();
    }

    IDirect3DTexture9* tex = nullptr;
    HRESULT hr = D3DXCreateTextureFromFileInMemory(
        m_device,
        data.data(),
        static_cast<UINT>(data.size()),
        &tex
    );
    if (SUCCEEDED(hr) && tex) {
        m_cache[key] = tex;
        return tex;
    }
    return nullptr;
}

IDirect3DTexture9* TextureCache::GetOrLoadFromFile(const std::string& filePath) {
    if (!m_device || filePath.empty()) return nullptr;

    auto it = m_cache.find(filePath);
    if (it != m_cache.end()) return it->second;

    if (m_cache.size() >= 48) {
        Clear();
    }

    IDirect3DTexture9* tex = nullptr;
    HRESULT hr = D3DXCreateTextureFromFileA(m_device, filePath.c_str(), &tex);
    if (SUCCEEDED(hr) && tex) {
        m_cache[filePath] = tex;
        return tex;
    }
    return nullptr;
}
#endif

} // namespace FenixAssets
