// Hardware profile: detects a machine that cannot afford live screen capture
// (an integrated GPU on a four-thread CPU) and lowers the glass to what it can
// draw. The profile only ever relaxes settings: it never raises a value the
// user lowered, and the one-time migration in main.cpp is what writes it to
// settings.json, so a later change in the Settings app sticks.
#pragma once

#include "settings.h"

#include <string>

namespace atrium {

struct HardwareProfile {
    bool lowEnd = false;
    std::wstring summary; // "Intel(R) Core(TM) i5-4460 ... | Intel(R) HD Graphics 4600 (integrated) | 4 threads | 15.9 GB"
};

// Reads the CPU, the first hardware GPU (DXGI), the thread count and the RAM.
HardwareProfile DetectHardwareProfile();

// Lowers `s` to the profile's values. Returns true when something changed and
// leaves a human-readable list of the changes in `notes`.
bool ApplyHardwareProfile(const HardwareProfile& profile, Settings& s, std::wstring* notes);

} // namespace atrium
