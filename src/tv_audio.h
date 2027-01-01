#pragma once

#include "cloud_client.h"
#include <string>

namespace FenixTvAudio {

// Starts streaming 48kHz stereo PCM audio from VPS /api/tv/audio?id=<channelId>
// and plays it natively through the Xbox 360 hardware XAudio render driver.
void Start(const FenixCloud::CloudConfig& cfg, const std::string& channelId);

// Switches channel immediately (flushes ring buffer & reconnects).
void SwitchChannel(const std::string& channelId);

// Pauses or resumes audio output cleanly (outputs silence while paused).
void SetPaused(bool paused);

// Stops audio stream and unregisters hardware render driver cleanly.
void Stop();

} // namespace FenixTvAudio
