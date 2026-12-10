// SPDX-License-Identifier: GPL-3.0-or-later

#include "dsp/ClipMeter.h"

#include <algorithm>

namespace zarescope::dsp {

namespace {

constexpr bool atLimit(uint8_t value) { return value == 0 || value == 255; }

}  // namespace

void ClipMeter::setSampleRate(uint32_t sampleRateSps) {
    m_windowSamples = std::max<uint64_t>(sampleRateSps / 4, 1);
    reset();
}

void ClipMeter::reset() {
    m_samples = 0;
    m_clipped = 0;
    m_lastFraction = 0.0;
    m_overloaded = false;
    m_cleanWindows = 0;
}

void ClipMeter::process(std::span<const uint8_t> iq) {
    const size_t count = iq.size() / 2;
    size_t i = 0;
    while (i < count) {
        // Up to the end of the block or of the current window.
        const size_t end =
            std::min<size_t>(count, i + static_cast<size_t>(m_windowSamples - m_samples));
        uint64_t clipped = 0;
        for (size_t n = i; n < end; ++n) {
            clipped += (atLimit(iq[2 * n]) || atLimit(iq[2 * n + 1])) ? 1U : 0U;
        }
        m_clipped += clipped;
        m_samples += end - i;
        i = end;
        if (m_samples >= m_windowSamples) {
            finishWindow();
        }
    }
}

void ClipMeter::finishWindow() {
    m_lastFraction = static_cast<double>(m_clipped) / static_cast<double>(m_samples);
    m_samples = 0;
    m_clipped = 0;
    if (m_lastFraction >= kOverloadOnFraction) {
        m_overloaded = true;
        m_cleanWindows = 0;
    } else if (m_overloaded && m_lastFraction < kOverloadOffFraction) {
        if (++m_cleanWindows >= kClearWindows) {
            m_overloaded = false;
            m_cleanWindows = 0;
        }
    } else {
        m_cleanWindows = 0;
    }
}

}  // namespace zarescope::dsp
