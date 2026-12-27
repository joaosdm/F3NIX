#pragma once

#include "f3nix_compat.h"
#include <map>
#include <string>
#include <vector>

#ifdef _XBOX
#include <d3d9.h>
#endif

namespace FenixAssets {

class TextureCache {
public:
    TextureCache()
#ifdef _XBOX
        : m_device(NULL)
#endif
    {}

#ifdef _XBOX
    void Init(IDirect3DDevice9* device);
    void Clear();
    IDirect3DTexture9* GetOrLoadFromMemory(const std::string& key, const std::vector<uint8_t>& data);
    IDirect3DTexture9* GetOrLoadFromFile(const std::string& filePath);
#else
    void Clear() {}
#endif

private:
#ifdef _XBOX
    IDirect3DDevice9* m_device;
    std::map<std::string, IDirect3DTexture9*> m_cache;
#endif
};

} // namespace FenixAssets
