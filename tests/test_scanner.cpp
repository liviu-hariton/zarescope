// SPDX-License-Identifier: GPL-3.0-or-later
//
// The signal scanner: the band survey (hops planned, spectra folded into one
// wide picture, signals found) and the band plan that names them. All on
// synthetic IQ: SignalGenerator makes what the stick would see at each hop.

#include "device/BandPlan.h"
#include "device/Receiver.h"
#include "device/SimulatedSource.h"
#include "dsp/BandSurvey.h"
#include "dsp/SignalGenerator.h"
#include "dsp/SpectrumAnalyzer.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <cmath>
#include <thread>
#include <vector>

using namespace zarescope;
using namespace zarescope::dsp;

namespace {

struct LastRow final : SpectrumRowSink {
    std::vector<float> row;
    void onSpectrumRow(std::span<const float> dbfs) override {
        row.assign(dbfs.begin(), dbfs.end());
    }
};

// A transmitter on the air at an absolute frequency.
struct OnAir {
    int64_t frequencyHz = 0;
    float amplitude = 0.05F;
};

// One hop: what the stick tuned to `centreHz` would capture, averaged into
// one spectrum row (64 frames), as the receiver will do it.
std::vector<float> hop(int64_t centreHz, const SurveyConfig& config,
                       const std::vector<OnAir>& transmitters, uint32_t seed) {
    std::vector<Carrier> carriers;
    const double half = config.sampleRateSps / 2.0;
    for (const OnAir& t : transmitters) {
        const auto offset = static_cast<double>(t.frequencyHz - centreHz);
        if (std::abs(offset) < half) {
            carriers.push_back({offset, t.amplitude});
        }
    }
    SignalGenerator generator(config.sampleRateSps, 0.02F, seed);
    SpectrumAnalyzer analyzer({config.fftSize, 30.0, 64});
    std::vector<uint8_t> iq(config.fftSize * 2 * 64);
    generator.generate(carriers, iq);
    LastRow sink;
    analyzer.process(iq, sink);
    return sink.row;
}

void sweep(BandSurvey& survey, const std::vector<OnAir>& transmitters, bool shifted,
           BandSurvey::Clock::time_point when) {
    uint32_t seed = shifted ? 1000 : 1;
    for (const int64_t centre : sweepCentres(survey.config(), shifted)) {
        const auto row = hop(centre, survey.config(), transmitters, seed++);
        survey.addStep(centre, survey.config().sampleRateSps, row, when);
    }
}

}  // namespace

TEST_CASE("survey: the hops cover the whole range, shifted ones too") {
    SurveyConfig config;
    config.startHz = 430'000'000;
    config.stopHz = 440'000'000;
    const double step = surveyStepHz(config);
    CHECK(step == doctest::Approx(1'800'000.0));
    for (const bool shifted : {false, true}) {
        const auto centres = sweepCentres(config, shifted);
        REQUIRE(!centres.empty());
        CHECK(static_cast<double>(centres.front()) - step / 2.0 <= config.startHz);
        CHECK(static_cast<double>(centres.back()) + step / 2.0 >= config.stopHz);
        for (size_t i = 1; i < centres.size(); ++i) {
            CHECK(static_cast<double>(centres[i] - centres[i - 1]) ==
                  doctest::Approx(step).epsilon(1e-6));
        }
    }
    // The shifted sweep's centres fall halfway between the plain sweep's.
    const auto plain = sweepCentres(config, false);
    const auto shifted = sweepCentres(config, true);
    CHECK(std::llabs(plain.front() - shifted.front() - static_cast<int64_t>(step / 2.0)) <= 1);
}

TEST_CASE("survey: the FFT size gets coarser with the span") {
    CHECK(surveyFftSize(10'000'000) == 1024);
    CHECK(surveyFftSize(300'000'000) == 512);
    CHECK(surveyFftSize(1'600'000'000) == 256);
}

TEST_CASE("survey: two sweeps measure every bin, DC holes included") {
    SurveyConfig config;
    config.startHz = 440'000'000;
    config.stopHz = 450'000'000;
    BandSurvey survey(config);
    const auto now = BandSurvey::Clock::now();
    sweep(survey, {}, false, now);
    CHECK(survey.coverage() > 0.98);
    CHECK(survey.coverage() < 1.0);  // the bins around each centre are missing
    sweep(survey, {}, true, now);
    CHECK(survey.coverage() == doctest::Approx(1.0));
}

TEST_CASE("survey: carriers are found at their frequencies, noise is not") {
    SurveyConfig config;
    config.startHz = 440'000'000;
    config.stopHz = 450'000'000;
    BandSurvey survey(config);
    const std::vector<OnAir> onAir{{446'006'250, 0.05F}, {443'210'000, 0.02F}};
    const auto now = BandSurvey::Clock::now();
    sweep(survey, onAir, false, now);
    sweep(survey, onAir, true, now);

    const auto found = survey.signals(10.0F, 10'000.0, now, std::chrono::seconds(30));
    REQUIRE(found.size() == 2);
    // Strongest first.
    CHECK(std::llabs(found[0].centreHz - 446'006'250) <= static_cast<int64_t>(survey.binHz()));
    CHECK(std::llabs(found[1].centreHz - 443'210'000) <= static_cast<int64_t>(survey.binHz()));
    CHECK(found[0].aboveFloorDb > found[1].aboveFloorDb);
    for (const SurveySignal& s : found) {
        CHECK(s.activeNow);
        CHECK(s.hits >= 2);
        CHECK(s.lowHz <= s.centreHz);
        CHECK(s.highHz >= s.centreHz);
        CHECK(s.highHz - s.lowHz < 30'000);  // a carrier, not a band
    }
}

TEST_CASE("survey: a wide FM station is placed at its carrier, not its strongest bin") {
    SurveyConfig config;
    config.startHz = 98'000'000;
    config.stopHz = 101'000'000;
    BandSurvey survey(config);
    const auto now = BandSurvey::Clock::now();
    for (const bool shifted : {false, true}) {
        uint32_t seed = shifted ? 50 : 5;
        for (const int64_t centre : sweepCentres(config, shifted)) {
            // 99.6 MHz, FM by a 1 kHz tone with 75 kHz deviation.
            std::vector<Carrier> carriers;
            const auto offset = static_cast<double>(99'600'000 - centre);
            if (std::abs(offset) < config.sampleRateSps / 2.0) {
                carriers.push_back({offset, 0.1F, 75'000.0, 1000.0});
            }
            SignalGenerator generator(config.sampleRateSps, 0.02F, seed++);
            SpectrumAnalyzer analyzer({config.fftSize, 30.0, 64});
            std::vector<uint8_t> iq(config.fftSize * 2 * 64);
            generator.generate(carriers, iq);
            LastRow sink;
            analyzer.process(iq, sink);
            survey.addStep(centre, config.sampleRateSps, sink.row, now);
        }
    }
    const auto found = survey.signals(10.0F, 3.0 * survey.binHz(), now, std::chrono::seconds(30));
    REQUIRE(found.size() == 1);
    CHECK(found[0].highHz - found[0].lowHz > 100'000);
    CHECK(std::llabs(found[0].centreHz - 99'600'000) < 10'000);
}

TEST_CASE("survey: a burst is kept by the peak hold and ages out of 'now'") {
    SurveyConfig config;
    config.startHz = 433'000'000;
    config.stopHz = 435'000'000;
    BandSurvey survey(config);
    const auto t0 = BandSurvey::Clock::now();
    sweep(survey, {{433'920'000, 0.05F}}, false, t0);  // a sensor transmits once
    const auto later = t0 + std::chrono::minutes(5);
    sweep(survey, {}, true, later);  // then it's quiet

    const auto found = survey.signals(10.0F, 10'000.0, later, std::chrono::seconds(30));
    REQUIRE(found.size() == 1);
    CHECK(std::llabs(found[0].centreHz - 433'920'000) <= static_cast<int64_t>(survey.binHz()));
    CHECK_FALSE(found[0].activeNow);
    CHECK(found[0].lastHeard == t0);
}

TEST_CASE("survey: hops at another rate or FFT size are ignored; clear forgets") {
    SurveyConfig config;
    config.startHz = 100'000'000;
    config.stopHz = 102'000'000;
    BandSurvey survey(config);
    std::vector<float> row(config.fftSize, -60.0F);
    survey.addStep(101'000'000, 2'048'000, row, BandSurvey::Clock::now());
    CHECK(survey.steps() == 0);
    std::vector<float> small(512, -60.0F);
    survey.addStep(101'000'000, config.sampleRateSps, small, BandSurvey::Clock::now());
    CHECK(survey.steps() == 0);
    survey.addStep(101'000'000, config.sampleRateSps, row, BandSurvey::Clock::now());
    CHECK(survey.steps() == 1);
    CHECK(survey.coverage() > 0.0);
    survey.clear();
    CHECK(survey.steps() == 0);
    CHECK(survey.coverage() == 0.0);
}

TEST_CASE("bandplan: the shipped file loads and names what the scanner finds") {
    std::string error;
    const auto plan = device::loadBandPlan(ZARESCOPE_BANDPLAN_FILE, error);
    REQUIRE_MESSAGE(plan.has_value(), error);
    REQUIRE(!plan->empty());

    const device::Band* pmr = plan->find(446'006'250);
    REQUIRE(pmr != nullptr);
    CHECK(pmr->id == "pmr446");
    CHECK(pmr->mode == DemodMode::Nfm);
    CHECK(pmr->kind == device::BandKind::Voice);

    // 433.92 MHz is in the 70 cm amateur band, LPD433 and the sensor band:
    // the narrowest wins.
    const device::Band* sensors = plan->find(433'920'000);
    REQUIRE(sensors != nullptr);
    CHECK(sensors->id == "sensors-433");
    CHECK(sensors->kind == device::BandKind::Data);

    CHECK(plan->find(100'000'000)->mode == DemodMode::Wfm);
    CHECK(plan->find(125'000'000)->mode == DemodMode::Am);
    CHECK(plan->find(390'000'000)->kind == device::BandKind::Encrypted);  // TETRA
    CHECK(plan->find(1'090'000'000)->id == "adsb");
    CHECK(plan->find(70'000'000) == nullptr);

    // Encrypted and digital bands never offer a listening mode.
    for (const device::Band& band : plan->bands()) {
        if (band.kind == device::BandKind::Encrypted || band.kind == device::BandKind::Digital) {
            CHECK_MESSAGE(band.mode == DemodMode::Off, band.id);
        }
    }
}

TEST_CASE("bandplan: malformed files are refused") {
    std::string error;
    CHECK_FALSE(device::parseBandPlan("{", error));
    CHECK_FALSE(device::parseBandPlan(R"({"zarescopeBandPlan": 2, "bands": []})", error));
    CHECK_FALSE(device::parseBandPlan(
        R"({"zarescopeBandPlan": 1, "bands": [{"id": "x", "startHz": 2, "stopHz": 1, "kind": "voice"}]})",
        error));
    CHECK_FALSE(device::parseBandPlan(
        R"({"zarescopeBandPlan": 1, "bands": [{"id": "x", "startHz": 1, "stopHz": 2, "kind": "loud"}]})",
        error));
    CHECK_FALSE(device::parseBandPlan(
        R"({"zarescopeBandPlan": 1, "bands": [{"id": "x", "startHz": 1, "stopHz": 2, "kind": "voice"},
                                              {"id": "x", "startHz": 3, "stopHz": 4, "kind": "voice"}]})",
        error));
    CHECK(device::parseBandPlan(
        R"({"zarescopeBandPlan": 1, "bands": [{"id": "x", "startHz": 1, "stopHz": 2, "kind": "data"}]})",
        error));
}

namespace {

template <typename Predicate>
bool waitUntil(Predicate done, std::chrono::milliseconds timeout) {
    const auto until = std::chrono::steady_clock::now() + timeout;
    while (!done()) {
        if (std::chrono::steady_clock::now() > until) {
            return false;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
    return true;
}

}  // namespace

TEST_CASE("receiver survey: hops a simulated stick and finds its transmitters") {
    using device::SimulatedSource;
    using device::SimulatedTransmitter;
    const std::vector<SimulatedTransmitter> onAir{
        {.frequencyHz = 446'006'250, .amplitude = 0.05F, .deviationHz = 2'000.0},
        {.frequencyHz = 441'500'000, .amplitude = 0.03F}};
    device::Receiver receiver;
    receiver.openSource(std::make_unique<SimulatedSource>(
        onAir, device::SimulatedSourceOptions{.centerFrequencyHz = 100'000'000}));
    REQUIRE(waitUntil([&] { return receiver.status().state == device::ReceiverState::Running; },
                      std::chrono::seconds(2)));
    CHECK(receiver.status().tunable);

    SurveyConfig config;
    config.startHz = 440'000'000;
    config.stopHz = 448'000'000;
    BandSurvey survey(config);
    receiver.startSurvey(config);
    const auto sweepsDone = [&] {
        receiver.drainSurvey([&](const device::SurveyStep& step) {
            survey.addStep(step.centerFrequencyHz, step.sampleRateSps, step.dbfs, step.timeUtc);
        });
        return receiver.status().surveySweeps >= 2;
    };
    REQUIRE(waitUntil(sweepsDone, std::chrono::seconds(10)));
    const device::ReceiverStatus status = receiver.status();
    CHECK(status.surveying);
    CHECK(status.surveyStartHz == config.startHz);
    CHECK(status.surveyHops == sweepCentres(config, status.surveySweeps % 2 == 1).size());
    CHECK(status.surveyMissedHops == 0);
    CHECK(survey.coverage() == doctest::Approx(1.0));

    const auto found =
        survey.signals(10.0F, 10'000.0, BandSurvey::Clock::now(), std::chrono::seconds(30));
    REQUIRE(found.size() == 2);
    CHECK(std::llabs(found[0].centreHz - 446'006'250) < 6'000);  // FM: a few bins wide
    CHECK(std::llabs(found[1].centreHz - 441'500'000) <= static_cast<int64_t>(survey.binHz()));

    // Stopping tunes back to where the receiver was.
    receiver.stopSurvey();
    receiver.waitForCommands();
    CHECK_FALSE(receiver.status().surveying);
    CHECK(receiver.status().source.centerFrequencyHz == 100'000'000);
}

TEST_CASE("receiver survey: refused on a recording; tuning ends it") {
    device::Receiver receiver;
    receiver.startSurvey(SurveyConfig{});
    receiver.waitForCommands();
    CHECK_FALSE(receiver.status().surveying);  // nothing open

    receiver.openSource(
        std::make_unique<device::SimulatedSource>(std::vector<device::SimulatedTransmitter>{}));
    receiver.waitForCommands();
    receiver.startSurvey(SurveyConfig{});
    receiver.waitForCommands();
    CHECK(receiver.status().surveying);
    receiver.setCenterFrequency(145'500'000);
    receiver.waitForCommands();
    CHECK_FALSE(receiver.status().surveying);
    CHECK(receiver.status().source.centerFrequencyHz == 145'500'000);
}
