// SPDX-License-Identifier: GPL-3.0-or-later
//
// resources/presets.json: the shipped file parses, and broken ones are
// refused with a reason. PresetGain: a preset's gain holds while the stick
// stays on the preset, and the user's gain comes back afterwards.

#include "device/PresetGain.h"
#include "device/Presets.h"

#include <doctest/doctest.h>

#include <set>

using namespace zarescope::device;
using zarescope::dsp::DemodMode;

TEST_CASE("presets: the shipped file parses and covers the brief's list") {
    std::string error;
    const auto presets = loadPresets(ZARESCOPE_PRESETS_FILE, error);
    INFO(error);
    REQUIRE(presets);
    std::set<std::string> ids;
    for (const auto& preset : *presets) {
        ids.insert(preset.id);
        CHECK(preset.frequencyHz > 0);
    }
    // The M2 presets: FM radio, airband (AM), 2 m amateur, 446 MHz, ADS-B, Meteor.
    for (const char* id : {"fm-broadcast", "airband", "amateur-2m", "pmr446", "adsb", "meteor"}) {
        CAPTURE(id);
        CHECK(ids.contains(id));
    }
    const auto fm = std::find_if(presets->begin(), presets->end(),
                                 [](const Preset& p) { return p.id == "fm-broadcast"; });
    CHECK(fm->mode == DemodMode::Wfm);
    const auto air = std::find_if(presets->begin(), presets->end(),
                                  [](const Preset& p) { return p.id == "airband"; });
    CHECK(air->mode == DemodMode::Am);
    CHECK_FALSE(air->maxGain);
    // ADS-B needs 2 MS/s and the tuner's highest gain.
    const auto adsb = std::find_if(presets->begin(), presets->end(),
                                   [](const Preset& p) { return p.id == "adsb"; });
    CHECK(adsb->sampleRateSps == 2'000'000);
    CHECK(adsb->maxGain);
}

TEST_CASE("presets: malformed files are refused") {
    std::string error;
    CHECK_FALSE(parsePresets("[", error));
    CHECK_FALSE(parsePresets(R"({"zarescopePresets":2,"presets":[]})", error));
    CHECK_FALSE(parsePresets(
        R"({"zarescopePresets":1,"presets":[{"id":"x","frequencyHz":1,"mode":"usb"}]})", error));
    CHECK(error.find("mode") != std::string::npos);
    CHECK_FALSE(parsePresets(R"({"zarescopePresets":1,"presets":[
        {"id":"x","frequencyHz":1,"mode":"am"},{"id":"x","frequencyHz":2,"mode":"am"}]})",
                             error));
    CHECK_FALSE(parsePresets(
        R"({"zarescopePresets":1,"presets":[{"id":"x","frequencyHz":-1,"mode":"am"}]})", error));
    CHECK_FALSE(parsePresets(
        R"({"zarescopePresets":1,"presets":[{"id":"x","frequencyHz":1,"mode":"am","gain":42}]})",
        error));
    CHECK(error.find("gain") != std::string::npos);
    CHECK(parseMode("wfm") == DemodMode::Wfm);
    CHECK_FALSE(parseMode("WFM"));
}

namespace {

constexpr int64_t kAdsbHz = 1'090'000'000;
constexpr int kMaxGain = 496;

PresetGainView on(std::optional<int> gain, int64_t centerHz = kAdsbHz + 500'000) {
    return {.deviceOpen = true,
            .centerFrequencyHz = centerHz,
            .sampleRateSps = 2'000'000,
            .gainTenthsDb = gain};
}

}  // namespace

TEST_CASE("preset gain: the user's gain comes back after leaving the preset") {
    PresetGain gain;
    gain.begin(kAdsbHz, kMaxGain, 207);
    // The commands haven't reached the stick yet: still elsewhere, old gain.
    CHECK_FALSE(gain.update(on(207, 100'000'000)));
    // On the preset, at its gain.
    CHECK_FALSE(gain.update(on(kMaxGain)));
    CHECK_FALSE(gain.update(on(kMaxGain)));
    // Tuned away: put back 20.7 dB, once.
    const auto restore = gain.update(on(kMaxGain, 100'000'000));
    REQUIRE(restore);
    CHECK(*restore == std::optional<int>(207));
    CHECK_FALSE(gain.active());
    CHECK_FALSE(gain.update(on(kMaxGain, 100'000'000)));
}

TEST_CASE("preset gain: automatic gain comes back as automatic") {
    PresetGain gain;
    gain.begin(kAdsbHz, kMaxGain, std::nullopt);
    CHECK_FALSE(gain.update(on(kMaxGain)));
    const auto restore = gain.update(on(kMaxGain, 137'900'000));
    REQUIRE(restore);
    CHECK_FALSE(restore->has_value());
}

TEST_CASE("preset gain: a gain picked by hand wins") {
    PresetGain gain;
    gain.begin(kAdsbHz, kMaxGain, 207);
    CHECK_FALSE(gain.update(on(kMaxGain)));
    CHECK_FALSE(gain.update(on(434)));  // the user moved the slider
    CHECK_FALSE(gain.active());
    CHECK_FALSE(gain.update(on(434, 100'000'000)));
}

TEST_CASE("preset gain: another preset ends it; closing forgets it") {
    PresetGain gain;
    gain.begin(kAdsbHz, kMaxGain, 207);
    CHECK_FALSE(gain.update(on(kMaxGain)));
    const auto restore = gain.end();
    REQUIRE(restore);
    CHECK(*restore == std::optional<int>(207));
    CHECK_FALSE(gain.end());

    gain.begin(kAdsbHz, kMaxGain, 207);
    CHECK_FALSE(gain.update(on(kMaxGain)));
    CHECK_FALSE(gain.update(PresetGainView{}));  // device closed
    CHECK_FALSE(gain.active());
}

TEST_CASE("preset gain: picking the preset twice keeps the first gain to put back") {
    PresetGain gain;
    gain.begin(kAdsbHz, kMaxGain, 207);
    CHECK_FALSE(gain.update(on(kMaxGain)));
    gain.begin(kAdsbHz, kMaxGain, kMaxGain);
    CHECK_FALSE(gain.update(on(kMaxGain)));
    const auto restore = gain.update(on(kMaxGain, 100'000'000));
    REQUIRE(restore);
    CHECK(*restore == std::optional<int>(207));
}
