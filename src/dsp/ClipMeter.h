// SPDX-License-Identifier: GPL-3.0-or-later
//
// ClipMeter: how often the stick's converter runs out of range.
//
// The RTL2832U digitises I and Q with 8 bits each. When the tuner's gain is
// too high for the strongest signal in the captured span (a nearby FM
// transmitter, typically), the samples hit 0 or 255 and the waveform is
// flattened. That clipping spreads false signals across the whole spectrum
// and raises the noise floor; the cure is less gain. The tuner's automatic
// gain doesn't prevent it: measured on an RTL-SDR Blog V4 indoors near
// strong FM stations, "auto" left 67–74 % of samples clipped.
//
// The meter counts complex samples with I or Q at either limit over windows
// of a quarter of a second (so the verdict doesn't depend on block size or
// sample rate) and keeps an "overloaded" flag with hysteresis:
//   - on as soon as one window has at least kOverloadOnFraction clipped;
//   - off only after kClearWindows windows in a row below kOverloadOffFraction,
//     so the warning doesn't flicker while the gain is being lowered.
// It never allocates.

#pragma once

#include <cstddef>
#include <cstdint>
#include <span>

namespace zarescope::dsp {

class ClipMeter {
public:
    // 1 sample in 1 000 at the limit already shows as spurs in the spectrum.
    static constexpr double kOverloadOnFraction = 1e-3;
    // Back below 1 in 10 000: what a well-set gain leaves (occasional peaks).
    static constexpr double kOverloadOffFraction = 1e-4;
    // A second of clean windows before the warning goes away.
    static constexpr int kClearWindows = 4;

    // Sets the window length from the sample rate (a quarter of a second)
    // and starts afresh. Call when the rate changes.
    void setSampleRate(uint32_t sampleRateSps);
    // Forgets the measurement. A gain change doesn't need it: the next
    // window (a quarter second later) already measures the new gain, and the
    // hysteresis is what keeps the warning steady meanwhile.
    void reset();

    // Counts one block of cu8 samples (interleaved I, Q bytes).
    void process(std::span<const uint8_t> iq);

    // The clipped fraction (0…1) of the last complete window.
    [[nodiscard]] double clippedFraction() const { return m_lastFraction; }
    [[nodiscard]] bool overloaded() const { return m_overloaded; }

private:
    void finishWindow();

    uint64_t m_windowSamples = 600'000;  // 2.4 MS/s ÷ 4
    uint64_t m_samples = 0;
    uint64_t m_clipped = 0;
    double m_lastFraction = 0.0;
    bool m_overloaded = false;
    int m_cleanWindows = 0;
};

}  // namespace zarescope::dsp
