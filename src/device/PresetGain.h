// SPDX-License-Identifier: GPL-3.0-or-later
//
// PresetGain: a gain that a preset sets for as long as the stick stays on
// the preset, and the user's own gain put back once it leaves.
//
// The ADS-B preset needs the tuner's highest gain: at 1090 MHz a mid-range
// manual gain leaves the noise under one step of the 8-bit converter, and
// weak replies vanish in it (dump1090 starts at the highest gain for the
// same reason). That gain is wrong almost everywhere else (it overloads the
// converter near FM stations), so it must not stay behind.
//
// The rule, kept free of UI and device code so it can be tested:
//   begin()   the preset sets its gain; the gain before it is remembered.
//   update()  every frame, with what the receiver reports. Once the stick
//             has been seen on the preset (its frequency inside the band
//             being received, at the preset's gain) and then leaves, it
//             returns the remembered gain to put back.
//   The remembered gain is dropped instead when the user picks another gain
//   by hand (their choice wins) or the device closes.
//
// Commands reach the device a few frames after they are posted, so until
// the stick has been seen on the preset nothing counts as leaving.

#pragma once

#include <cstdint>
#include <optional>

namespace zarescope::device {

// What the receiver reports for this frame.
struct PresetGainView {
    bool deviceOpen = false;
    int64_t centerFrequencyHz = 0;
    uint32_t sampleRateSps = 0;
    std::optional<int> gainTenthsDb;  // nullopt = automatic
};

class PresetGain {
public:
    // A preset tuned to `frequencyHz` has just set `appliedTenthsDb`; the
    // gain was `previous` before. A second preset with its own gain keeps
    // the gain remembered from before the first one.
    void begin(int64_t frequencyHz, int appliedTenthsDb, std::optional<int> previous);

    // A preset without a gain of its own was picked: if a preset gain is in
    // effect, returns the gain to put back (the caller applies it).
    std::optional<std::optional<int>> end();

    // Returns the gain to put back when it is time (the outer optional is
    // set; the inner one is nullopt for automatic gain).
    std::optional<std::optional<int>> update(const PresetGainView& view);

    [[nodiscard]] bool active() const { return m_state != State::Idle; }

private:
    enum class State : uint8_t { Idle, Pending, Holding };
    State m_state = State::Idle;
    int64_t m_frequencyHz = 0;
    int m_appliedTenthsDb = 0;
    std::optional<int> m_previous;
};

}  // namespace zarescope::device
