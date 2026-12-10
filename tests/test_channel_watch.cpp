// SPDX-License-Identifier: GPL-3.0-or-later
//
// The scanner's channel watch: where to tune for a list, the power in each
// channel from a spectrum row, and the watch's choices (on air, hang, hold,
// skip, data channels, counts). Levels are synthetic, or measured from
// SignalGenerator IQ through the same SpectrumAnalyzer the receiver uses.

#include "device/ChannelLists.h"
#include "dsp/ChannelWatch.h"
#include "dsp/SignalGenerator.h"
#include "dsp/SpectrumAnalyzer.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <optional>
#include <vector>

using namespace zarescope;
using namespace zarescope::dsp;
using namespace std::chrono_literals;

namespace {

constexpr uint32_t kRate = 2'400'000;

std::vector<WatchChannel> series(int64_t firstHz, int64_t spacingHz, int count) {
    std::vector<WatchChannel> channels;
    for (int i = 0; i < count; ++i) {
        channels.push_back({std::to_string(i + 1), firstHz + i * spacingHz, true});
    }
    return channels;
}

// Nothing within the DC clearance, everything in the usable middle.
void checkCentre(const std::vector<WatchChannel>& channels, double bandwidthHz, int64_t centre) {
    for (const WatchChannel& channel : channels) {
        const double distance = std::abs(static_cast<double>(channel.frequencyHz - centre));
        CHECK(distance >= bandwidthHz / 2.0 + 3'000.0);
        CHECK(distance + bandwidthHz / 2.0 <= kRate * 0.4);
    }
}

struct LastRow final : SpectrumRowSink {
    std::vector<float> row;
    void onSpectrumRow(std::span<const float> dbfs) override {
        row.assign(dbfs.begin(), dbfs.end());
    }
};

// What the receiver's analyser makes of the channels on air at `centre`:
// one averaged row (4096 bins, as the waterfall's default).
std::vector<float> row(int64_t centre, const std::vector<std::pair<int64_t, float>>& onAir,
                       uint32_t seed) {
    std::vector<Carrier> carriers;
    for (const auto& [frequency, amplitude] : onAir) {
        carriers.push_back({static_cast<double>(frequency - centre), amplitude, 2'000.0, 900.0});
    }
    SignalGenerator generator(kRate, 0.02F, seed);
    SpectrumAnalyzer analyzer({4096, 30.0, 16});
    std::vector<uint8_t> iq(4096 * 2 * 16);
    generator.generate(carriers, iq);
    LastRow sink;
    analyzer.process(iq, sink);
    return sink.row;
}

// A watch fed one row of levels every 33 ms.
struct Timeline {
    ChannelWatch watch;
    ChannelWatch::Clock::time_point now{};
    std::vector<float> levels;

    explicit Timeline(size_t channels, std::vector<bool> listenable = {})
        : watch(config(channels, listenable)), levels(channels, -50.0F) {}

    static WatchConfig config(size_t count, const std::vector<bool>& listenable) {
        WatchConfig config;
        for (size_t i = 0; i < count; ++i) {
            const bool listen = i < listenable.size() ? listenable[i] : true;
            config.channels.push_back(
                {std::to_string(i + 1), 446'006'250 + static_cast<int64_t>(i) * 12'500, listen});
        }
        return config;
    }

    // Runs for `duration` with these channels `dbOver` the noise.
    void run(std::chrono::milliseconds duration, std::vector<std::pair<size_t, float>> on = {}) {
        for (auto t = 0ms; t < duration; t += 33ms) {
            for (size_t c = 0; c < levels.size(); ++c) {
                // A little noise, the same every run.
                levels[c] =
                    -50.0F + 0.3F * static_cast<float>(std::sin(static_cast<double>(c) * 7.0 +
                                                                static_cast<double>(t.count())));
            }
            for (const auto& [channel, db] : on) {
                levels[channel] += db;
            }
            watch.update(levels, now);
            now += 33ms;
        }
    }
};

}  // namespace

TEST_CASE("channel watch: tuning keeps the DC spike clear of every channel") {
    SUBCASE("PMR446: channels edge to edge, so just below the list") {
        const auto pmr = series(446'006'250, 12'500, 16);
        const auto centre = watchCentre(pmr, 12'500.0, kRate);
        REQUIRE(centre);
        CHECK(*centre < 446'006'250);
        checkCentre(pmr, 12'500.0, *centre);
    }
    SUBCASE("LPD433: in a gap between two channels, near the middle") {
        const auto lpd = series(433'075'000, 25'000, 69);
        const auto centre = watchCentre(lpd, 12'500.0, kRate);
        REQUIRE(centre);
        CHECK(std::llabs(*centre - 433'925'000) == 12'500);
        checkCentre(lpd, 12'500.0, *centre);
    }
    SUBCASE("a list wider than the capture doesn't fit") {
        const auto wide = series(156'000'000, 100'000, 30);
        CHECK_FALSE(watchCentre(wide, 16'000.0, kRate));
        CHECK_FALSE(watchCentre({}, 12'500.0, kRate));
    }
}

TEST_CASE("channel watch: the power in each channel, from a spectrum row") {
    const auto pmr = series(446'006'250, 12'500, 16);
    const auto centre = *watchCentre(pmr, 12'500.0, kRate);
    // Channels 1 and 3 on the air (walkie-talkies, ±2 kHz FM).
    const auto spectrum = row(centre, {{446'006'250, 0.05F}, {446'031'250, 0.03F}}, 3);
    std::vector<float> levels(pmr.size());
    measureChannels(spectrum, centre, kRate, pmr, 12'500.0, levels);
    std::vector<float> quiet(levels.begin() + 4, levels.end());
    std::ranges::sort(quiet);
    const float noise = quiet[quiet.size() / 2];
    CHECK(levels[0] - noise > 20.0F);
    CHECK(levels[2] - noise > 15.0F);
    // The channel between them stays near the noise.
    CHECK(levels[1] - noise < 6.0F);
    for (size_t c = 4; c < levels.size(); ++c) {
        CHECK(std::abs(levels[c] - noise) < 3.0F);
    }
    // A channel outside the row has no level.
    const std::vector<WatchChannel> far{{"x", 450'000'000, true}};
    std::vector<float> none(1);
    measureChannels(spectrum, centre, kRate, far, 12'500.0, none);
    CHECK(none[0] == kNoLevel);
}

TEST_CASE("channel watch: on air, the hang, and the next channel") {
    Timeline t(16);
    t.run(2s);
    CHECK_FALSE(t.watch.current());
    CHECK_FALSE(t.watch.playing());

    // Channel 3 (index 2) talks for a second.
    t.run(1s, {{2, 20.0F}});
    REQUIRE(t.watch.current() == std::optional<size_t>{2});
    CHECK(t.watch.playing());
    CHECK(t.watch.channels()[2].transmissions == 1);
    CHECK(t.watch.onAirCount() == 1);

    // It stops; channel 9 starts at once. Within the hang, 3 is kept (the
    // reply usually comes back there) but not played.
    t.run(1s, {{8, 20.0F}});
    CHECK(t.watch.current() == std::optional<size_t>{2});
    CHECK_FALSE(t.watch.playing());
    const auto ended = t.watch.takeEnded();
    REQUIRE(ended.size() == 1);
    CHECK(ended[0].channel == 2);
    CHECK(ended[0].end - ended[0].start >= 900ms);
    CHECK(ended[0].peakDb > 18.0F);
    CHECK(t.watch.takeEnded().empty());

    // After the hang, channel 9 takes over.
    t.run(1500ms, {{8, 20.0F}});
    CHECK(t.watch.current() == std::optional<size_t>{8});
    CHECK(t.watch.playing());

    // Two on air: the stronger is chosen once 9 is done and its hang over.
    t.run(3s, {{4, 12.0F}, {11, 25.0F}});
    CHECK(t.watch.current() == std::optional<size_t>{11});
}

TEST_CASE("channel watch: blips, long calls, hold, skip and data channels") {
    SUBCASE("a blip shorter than the minimum isn't counted") {
        Timeline t(8);
        t.run(1s);
        t.run(100ms, {{3, 20.0F}});
        t.run(1s);
        CHECK(t.watch.channels()[3].transmissions == 0);
        CHECK_FALSE(t.watch.channels()[3].lastHeard);
        CHECK(t.watch.takeEnded().empty());
    }
    SUBCASE("a long transmission stays on air") {
        Timeline t(8);
        t.run(1s);
        t.run(60s, {{5, 15.0F}});
        CHECK(t.watch.channels()[5].onAir);
        CHECK(t.watch.channels()[5].transmissions == 1);
        t.run(500ms);
        CHECK_FALSE(t.watch.channels()[5].onAir);
        CHECK(t.watch.channels()[5].airtime >= 59s);
    }
    SUBCASE("a held channel is the only one played") {
        Timeline t(8);
        t.run(1s);
        t.watch.hold(6);
        t.run(1s, {{1, 25.0F}});
        CHECK(t.watch.current() == std::optional<size_t>{6});
        CHECK_FALSE(t.watch.playing());
        t.run(1s, {{6, 15.0F}, {1, 25.0F}});
        CHECK(t.watch.playing());
        t.watch.hold(std::nullopt);
        t.run(5s, {{1, 25.0F}});
        CHECK(t.watch.current() == std::optional<size_t>{1});
    }
    SUBCASE("a skipped channel, or one carrying data, is never played") {
        Timeline t(8, {true, true, false});
        t.run(1s);
        t.watch.setSkipped(4, true);
        t.run(2s, {{2, 30.0F}, {4, 30.0F}});
        CHECK_FALSE(t.watch.current());
        // Both are still measured and counted.
        CHECK(t.watch.channels()[2].transmissions == 1);
        CHECK(t.watch.channels()[4].transmissions == 1);
        t.watch.hold(2);  // data: refused
        CHECK_FALSE(t.watch.held());
    }
    SUBCASE("a channel already on air at the start isn't taken for the noise") {
        Timeline t(8);
        t.run(2s, {{0, 20.0F}});
        CHECK(t.watch.channels()[0].onAir);
        CHECK(t.watch.current() == std::optional<size_t>{0});
    }
}

TEST_CASE("channel watch: the shipped lists") {
    std::string error;
    const auto lists = device::loadChannelLists(ZARESCOPE_CHANNELS_FILE, error);
    REQUIRE_MESSAGE(lists, error);
    REQUIRE(lists->size() == 3);
    const auto find = [&](std::string_view id) {
        return std::ranges::find(*lists, id, &device::ChannelList::id);
    };
    const auto pmr = find("pmr446");
    REQUIRE(pmr != lists->end());
    REQUIRE(pmr->channels.size() == 16);
    CHECK(pmr->channels.front().frequencyHz == 446'006'250);
    CHECK(pmr->channels.back().frequencyHz == 446'193'750);
    CHECK(pmr->channels.back().label == "16");
    const auto lpd = find("lpd433");
    REQUIRE(lpd != lists->end());
    CHECK(lpd->channels.size() == 69);
    CHECK(lpd->channels.back().frequencyHz == 434'775'000);
    const auto marine = find("marine");
    REQUIRE(marine != lists->end());
    const auto sixteen = std::ranges::find(marine->channels, "16", &WatchChannel::label);
    REQUIRE(sixteen != marine->channels.end());
    CHECK(sixteen->frequencyHz == 156'800'000);
    const auto seventy = std::ranges::find(marine->channels, "70", &WatchChannel::label);
    REQUIRE(seventy != marine->channels.end());
    CHECK_FALSE(seventy->listenable);
    // Every list fits one tuning at 2.4 MS/s.
    for (const device::ChannelList& list : *lists) {
        CHECK_MESSAGE(watchCentre(list.channels, list.bandwidthHz, kRate), list.id);
    }
}

TEST_CASE("channel watch: malformed lists are refused") {
    std::string error;
    CHECK_FALSE(device::parseChannelLists("{", error));
    CHECK_FALSE(device::parseChannelLists(R"({"zarescopeChannels": 2, "lists": []})", error));
    // Wideband FM isn't a channel mode.
    CHECK_FALSE(device::parseChannelLists(
        R"({"zarescopeChannels":1,"lists":[{"id":"a","mode":"wfm","bandwidthHz":12500,
            "series":{"firstHz":446006250,"spacingHz":12500,"count":2}}]})",
        error));
    // Duplicate ids.
    CHECK_FALSE(device::parseChannelLists(
        R"({"zarescopeChannels":1,"lists":[
            {"id":"a","mode":"nfm","bandwidthHz":12500,"channels":[{"label":"1","frequencyHz":446006250}]},
            {"id":"a","mode":"nfm","bandwidthHz":12500,"channels":[{"label":"1","frequencyHz":446006250}]}]})",
        error));
    // Too many channels.
    CHECK_FALSE(device::parseChannelLists(
        R"({"zarescopeChannels":1,"lists":[{"id":"a","mode":"nfm","bandwidthHz":12500,
            "series":{"firstHz":446006250,"spacingHz":12500,"count":500}}]})",
        error));
    CHECK(error.find("\"a\"") != std::string::npos);
}
