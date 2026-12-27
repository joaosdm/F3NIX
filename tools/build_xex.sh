#!/usr/bin/env bash
# Compila o F3NIX.xex no Linux via Wine + Xbox 360 SDK (XEDK 21256.3)
# Uso: XEDK_DIR=/caminho/para/XDK WINEPREFIX=/caminho/wineprefix ./tools/build_xex.sh
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
REPO_DIR="$(cd "$SCRIPT_DIR/.." && pwd)"
XEDK_DIR="${XEDK_DIR:-$REPO_DIR/../xedk_sdk/extracted/XDK}"
export WINEPREFIX="${WINEPREFIX:-$REPO_DIR/../xedk_sdk/wineprefix}"
export WINEDEBUG=-all

mkdir -p "$REPO_DIR/build/obj"

XDK_WIN="Z:${XEDK_DIR//\//\\}"
REPO_WIN="Z:${REPO_DIR//\//\\}"
JUL12_DIR="$XEDK_DIR/TechPreview/Jul12Compiler"
JUL12_WIN="${XDK_WIN}\\TechPreview\\Jul12Compiler"

export INCLUDE="${JUL12_WIN}\\include\\xbox;${XDK_WIN}\\include\\xbox"
export LIB="${JUL12_WIN}\\lib\\xbox;${XDK_WIN}\\lib\\xbox"

CL_EXE="$JUL12_DIR/bin/win32/cl.exe"
LINK_EXE="$JUL12_DIR/bin/win32/link.exe"
IMAGEXEX="$XEDK_DIR/bin/win32/imagexex.exe"

SRCS=()
OBJS=()
for src in "$REPO_DIR"/src/*.cpp; do
    base="$(basename "$src" .cpp)"
    SRCS+=("Z:${src//\//\\}")
    OBJS+=("${REPO_WIN}\\build\\obj\\${base}.obj")
done

echo "=== Compiling ${#SRCS[@]} F3NIX C++ sources for Xbox 360 (PowerPC) ==="
wine "$CL_EXE" /nologo /c /O2 /MT /EHsc /D_XBOX /DNDEBUG /W3 \
    /Fo"${REPO_WIN}\\build\\obj\\" "${SRCS[@]}"

echo "=== Linking F3NIX.exe ==="
wine "$LINK_EXE" /nologo /OUT:"${REPO_WIN}\\build\\F3NIX.exe" \
    /LIBPATH:"${JUL12_WIN}\\lib\\xbox" \
    /LIBPATH:"${XDK_WIN}\\lib\\xbox" \
    "${OBJS[@]}" \
    d3d9.lib d3dx9.lib xapilib.lib xnet.lib xboxkrnl.lib libcMT.lib libcpMT.lib

echo "=== Building F3NIX.xex ==="
wine "$IMAGEXEX" /nologo /out:"${REPO_WIN}\\build\\F3NIX.xex" "${REPO_WIN}\\build\\F3NIX.exe"

ls -lh "$REPO_DIR/build/F3NIX.xex"
echo "=== BUILD SUCCESS: build/F3NIX.xex ==="
