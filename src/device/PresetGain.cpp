// SPDX-License-Identifier: GPL-3.0-or-later

#include "device/PresetGain.h"

#include <cstdlib>

namespace zarescope::device {

void PresetGain::begin(int64_t frequencyHz, int appliedTenthsDb, std::optional<int> previous) {
    if (m_state == State::Idle) {
        m_previous = previous;
    }
    m_state = State::Pending;
    m_frequencyHz = frequencyHz;
    m_appliedTenthsDb = appliedTenthsDb;
}

std::optional<std::optional<int>> PresetGain::end() {
    if (m_state == State::Idle) {
        return std::nullopt;
    }
    m_state = State::Idle;
    return m_previous;
}

std::optional<std::optional<int>> PresetGain::update(const PresetGainView& view) {
    if (m_state == State::Idle) {
        return std::nullopt;
    }
    if (!view.deviceOpen) {
        // A newly opened stick starts from its own default gain.
        m_state = State::Idle;
        return std::nullopt;
    }
    const bool onPreset = std::llabs(view.centerFrequencyHz - m_frequencyHz) <
                          static_cast<int64_t>(view.sampleRateSps / 2);
    const bool atPresetGain = view.gainTenthsDb == m_appliedTenthsDb;

    if (m_state == State::Pending) {
        if (onPreset && atPresetGain) {
            m_state = State::Holding;
        }
        return std::nullopt;
    }
    // Holding.
    if (!atPresetGain) {
        m_state = State::Idle;  // the user chose a gain by hand: theirs stays
        return std::nullopt;
    }
    if (!onPreset) {
        m_state = State::Idle;
        return m_previous;
    }
    return std::nullopt;
}

}  // namespace zarescope::device
