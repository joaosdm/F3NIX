#pragma once

#include <stdint.h>
#include <string>
#include <unordered_map>
#include <vector>

#ifdef _XBOX
#include <d3d9.h>
#endif

namespace FenixAssets {

class TextureCache {
public:
#ifdef _XBOX
    void Init(IDirect3DDevice9* device);
    void Clear();

    // Carrega textura de um buffer PNG/JPG/DDS em memória (ex: ícone embutido em STFS/GOD)
    IDirect3DTexture9* GetOrLoadFromMemory(const std::string& key, const std::vector<uint8_t>& data);

    // Carrega textura de um arquivo no HD/USB (ex: Hdd1:\Fenix\Cache\4D53085B_bg.jpg)
    IDirect3DTexture9* GetOrLoadFromFile(const std::string& filePath);
#else
    void Clear() {}
#endif

private:
#ifdef _XBOX
    IDirect3DDevice9* m_device = nullptr;
    std::unordered_map<std::string, IDirect3DTexture9*> m_cache;
#endif
};

} // namespace FenixAssets
