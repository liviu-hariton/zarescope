// SPDX-License-Identifier: GPL-3.0-or-later
//
// BandPlan: what a frequency is usually used for, in Europe. Read from
// resources/bandplan.json (format: docs/FORMATS.md).
//
// The scanner names what it finds with it ("PMR446 walkie-talkies"), picks
// the mode to listen with, and says when a band carries something that
// can't be listened to: data, digital voice or TV, or encrypted traffic
// (mobile phones, TETRA), which Zarescope never decodes.
//
// Like a preset, a band holds data only. Its name is UI text and comes from
// the string table by id.

#pragma once

#include "dsp/AudioDemodulator.h"

#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace zarescope::device {

enum class BandKind : uint8_t {
    Voice,      // analogue voice: listen with `mode`
    Broadcast,  // FM radio
    Data,       // sensors, beacons, satellites, aircraft: seen, not heard
    Digital,    // digital voice, radio or TV: not decoded
    Encrypted,  // mobile phones, TETRA: never decoded
};

struct Band {
    std::string id;
    int64_t startHz = 0;
    int64_t stopHz = 0;
    BandKind kind = BandKind::Voice;
    dsp::DemodMode mode = dsp::DemodMode::Off;
};

class BandPlan {
public:
    BandPlan() = default;
    explicit BandPlan(std::vector<Band> bands) : m_bands(std::move(bands)) {}

    // The narrowest band that holds `frequencyHz` (433.92 MHz is in both the
    // 70 cm amateur band and the 433 MHz sensor band: the sensors win).
    [[nodiscard]] const Band* find(int64_t frequencyHz) const;
    [[nodiscard]] const std::vector<Band>& bands() const { return m_bands; }
    [[nodiscard]] bool empty() const { return m_bands.empty(); }

private:
    std::vector<Band> m_bands;
};

// Parses the band plan's text. Returns std::nullopt and fills `error` on a
// malformed file or entry.
std::optional<BandPlan> parseBandPlan(std::string_view json, std::string& error);
std::optional<BandPlan> loadBandPlan(const std::filesystem::path& path, std::string& error);

std::optional<BandKind> parseBandKind(std::string_view text);

}  // namespace zarescope::device
