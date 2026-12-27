#pragma once

// ============================================================================
// F3NIX Compatibility Header for Xbox 360 SDK (MSVC 16.00 / VS 2010 PowerPC)
// Keeps code 100% compatible with both XEDK cl.exe and modern GCC/Clang.
// ============================================================================

#ifdef _XBOX
#include <xtl.h>
#ifndef INVALID_FILE_ATTRIBUTES
#define INVALID_FILE_ATTRIBUTES ((DWORD)-1)
#endif
#endif

#include <cstdio>
#include <string>

#if defined(_MSC_VER) && (_MSC_VER < 1900)
typedef signed char        int8_t;
typedef short              int16_t;
typedef int                int32_t;
typedef __int64            int64_t;
typedef unsigned char      uint8_t;
typedef unsigned short     uint16_t;
typedef unsigned int       uint32_t;
typedef unsigned __int64   uint64_t;
#define F3NIX_SNPRINTF _snprintf
#define F3NIX_STRTOULL _strtoui64
#else
#include <stdint.h>
#define F3NIX_SNPRINTF std::snprintf
#define F3NIX_STRTOULL std::strtoull
#endif

inline char f3nix_str_back(const std::string& s) {
    return s[s.size() - 1];
}

inline void f3nix_str_pop_back(std::string& s) {
    if (!s.empty()) s.erase(s.size() - 1);
}
