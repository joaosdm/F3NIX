#pragma once

#include "cloud_client.h"
#include "scanner.h"
#include <string>
#include <vector>

namespace FenixCloudPlay {

// Appends official Xbox Cloud Gaming (xCloud) catalog entries (GameType::CloudPlay)
// into the library vector (fetches from VPS /api/play/catalog with built-in offline fallback).
void LoadCloudCatalog(const FenixCloud::CloudConfig& cfg, std::vector<FenixScanner::GameEntry>& games);

// Checks Microsoft account pairing status on VPS (/api/play/status).
bool CheckPairingStatus(const FenixCloud::CloudConfig& cfg, bool& outPaired,
                        std::string& outGamertag, std::string& outRelayHost);

// Requests a fresh XCL-XXXX pairing code from VPS (/api/play/pair/start).
bool StartPairing(const FenixCloud::CloudConfig& cfg, std::string& outCode, std::string& outUrl);

// Starts a cloud gaming session on VPS (/api/play/start?id=<gameId>) and opens the 60 Hz UDP XInput sender.
bool StartSession(const FenixCloud::CloudConfig& cfg, const std::string& gameId, const std::string& relayHost);

// Sends a 16-byte FPLY XInput packet over UDP port 47992 at 60 Hz.
void SendControllerInput(uint16_t buttons, uint8_t lt, uint8_t rt,
                         int16_t lx, int16_t ly, int16_t rx, int16_t ry);

// Closes the UDP input socket cleanly.
void StopSession();

} // namespace FenixCloudPlay
