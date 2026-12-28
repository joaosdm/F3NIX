#pragma once

// ============================================================================
// F3NIX Dev-Only Network Screen Capture (MJPEG / JPEG)
// Disabled by default for end users. Enable ONLY for recording builds via:
//   /DF3NIX_DEV_CAPTURE  (or -DF3NIX_DEV_CAPTURE)
// To remove completely: delete src/dev_capture.h/.cpp and the two #ifdef blocks.
// ============================================================================

#include "f3nix_compat.h"
#include <vector>

#ifdef _XBOX
#include <d3d9.h>
#endif

namespace FenixDevCapture {

#ifdef _XBOX
void CaptureFrame(IDirect3DDevice9* device);
#endif
bool GetLatestJpeg(std::vector<uint8_t>& outJpeg);

} // namespace FenixDevCapture
