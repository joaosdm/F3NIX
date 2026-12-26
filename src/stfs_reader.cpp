#include "stfs_reader.h"

#include <cstdio>
#include <cstring>

namespace FenixSTFS {

static uint32_t ReadBE32(const uint8_t* p) {
    return (static_cast<uint32_t>(p[0]) << 24) |
           (static_cast<uint32_t>(p[1]) << 16) |
           (static_cast<uint32_t>(p[2]) << 8)  |
           static_cast<uint32_t>(p[3]);
}

static std::string ReadUTF16BE(const uint8_t* p, size_t maxBytes) {
    std::string out;
    for (size_t i = 0; i + 1 < maxBytes; i += 2) {
        uint16_t ch = static_cast<uint16_t>((p[i] << 8) | p[i + 1]);
        if (ch == 0) break;
        if (ch < 0x80) {
            out.push_back(static_cast<char>(ch));
        } else if (ch < 0x800) {
            out.push_back(static_cast<char>(0xC0 | (ch >> 6)));
            out.push_back(static_cast<char>(0x80 | (ch & 0x3F)));
        } else {
            out.push_back(static_cast<char>(0xE0 | (ch >> 12)));
            out.push_back(static_cast<char>(0x80 | ((ch >> 6) & 0x3F)));
            out.push_back(static_cast<char>(0x80 | (ch & 0x3F)));
        }
    }
    return out;
}

PackageInfo ReadPackageHeader(const std::string& filePath) {
    PackageInfo info;
    FILE* f = std::fopen(filePath.c_str(), "rb");
    if (!f) return info;

    // Cabeçalho STFS padrão tem os metadados até ~0x971A
    std::vector<uint8_t> buf(0x5800, 0);
    size_t n = std::fread(buf.data(), 1, buf.size(), f);
    std::fclose(f);

    if (n < 0x1720) return info;

    // Magic: "CON ", "LIVE" ou "PIRS"
    bool magicOk = (std::memcmp(buf.data(), "CON ", 4) == 0) ||
                   (std::memcmp(buf.data(), "LIVE", 4) == 0) ||
                   (std::memcmp(buf.data(), "PIRS", 4) == 0);
    if (!magicOk) return info;

    info.contentType = ReadBE32(&buf[0x344]);
    info.titleId     = ReadBE32(&buf[0x360]);
    info.displayName = ReadUTF16BE(&buf[0x411], 0x100);
    info.titleName   = ReadUTF16BE(&buf[0x1691], 0x80);

    // Thumbnail PNG embutido (tamanho em 0x1712, dados em 0x171A, máx 0x4000 bytes)
    uint32_t thumbSize = ReadBE32(&buf[0x1712]);
    if (thumbSize > 0 && thumbSize <= 0x4000 && (0x171A + thumbSize) <= n) {
        info.thumbnailPng.assign(buf.begin() + 0x171A, buf.begin() + 0x171A + thumbSize);
    }

    info.valid = (info.titleId != 0);
    return info;
}

std::string FormatTitleId(uint32_t titleId) {
    char tmp[16];
    std::snprintf(tmp, sizeof(tmp), "%08X", titleId);
    return std::string(tmp);
}

} // namespace FenixSTFS
