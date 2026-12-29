#pragma once

#include <juce_core/juce_core.h>
#include <cmath>

// Shared musical-division table for BPM-synced effects (Delay, Chorus, Phaser).
// Index order MUST match the SYNC_DIVISIONS array in ui/src/App.tsx so that
// quantizing a 0-1 knob value produces the same division on both sides.
static constexpr int kNumSyncDivisions = 14;

static constexpr const char* kSyncDivisionNames[kNumSyncDivisions] = {
    "1/1", "1/2d", "1/2", "1/2t",
    "1/4d", "1/4", "1/4t",
    "1/8d", "1/8", "1/8t",
    "1/16d", "1/16", "1/16t",
    "1/32"
};

// Beat count (quarter notes) per cycle / delay tap for each division.
static constexpr double kSyncDivisionBeats[kNumSyncDivisions] = {
    4.0,          // 1/1  — one bar
    3.0,          // 1/2d
    2.0,          // 1/2
    4.0 / 3.0,    // 1/2t
    1.5,          // 1/4d
    1.0,          // 1/4
    2.0 / 3.0,    // 1/4t
    0.75,         // 1/8d
    0.5,          // 1/8
    1.0 / 3.0,    // 1/8t
    0.375,        // 1/16d
    0.25,         // 1/16
    1.0 / 6.0,    // 1/16t
    0.125         // 1/32
};

// Quantize a 0..1 knob value to a division index.
inline int syncIndexFromKnob (float knob) noexcept
{
    const float clamped = juce::jlimit (0.0f, 1.0f, knob);
    const int idx = (int) std::round (clamped * (kNumSyncDivisions - 1));
    return juce::jlimit (0, kNumSyncDivisions - 1, idx);
}
