#pragma once

#include "f3nix_compat.h"
#include <map>
#include <set>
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
        : m_device(NULL), m_tick(0)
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
    struct CacheEntry {
        IDirect3DTexture9* tex;
        unsigned int lastUsed;
        CacheEntry() : tex(NULL), lastUsed(0) {}
    };

    void EvictLruIfNeeded();

    IDirect3DDevice9* m_device;
    unsigned int m_tick;
    std::map<std::string, CacheEntry> m_cache;
    std::set<std::string> m_failedPaths;
#endif
};

} // namespace FenixAssets
