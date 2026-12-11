// SPDX-License-Identifier: GPL-3.0-or-later
//
// RDS: the data link (checkwords, block sync, burst correction), what a
// station says (name, radiotext, programme type, clock, alternative
// frequencies, characters) and the demodulator, on synthetic multiplex
// signals and through the wideband FM demodulator. No stick, no recording.

#include "decoders/rds/Demodulator.h"
#include "decoders/rds/Rds.h"
#include "decoders/rds/Station.h"
#include "dsp/AudioDemodulator.h"
#include "dsp/SignalGenerator.h"
#include "ui/RdsView.h"

#include <doctest/doctest.h>

#include <chrono>
#include <cmath>
#include <numbers>
#include <random>

using namespace zarescope;

namespace {

rds::StationInfo zare() {
    rds::StationInfo s;
    s.pi = 0xC201;
    s.pty = 10;  // pop music
    s.tp = true;
    s.ps = "ZARE FM";
    s.rt = "Listen to the sky";
    return s;
}

// A multiplex as the FM discriminator gives it (1.0 = 75 kHz deviation):
// a 1 kHz tone, the pilot, RDS at `rdsLevel` and white noise. `clockError`
// makes everything run that much fast, as a receiver's clock error would.
std::vector<float> multiplex(double rate, double seconds, const std::vector<uint8_t>& bits,
                             double rdsLevel, double noiseRms, double clockError = 0.0) {
    constexpr double kTwoPi = 2.0 * std::numbers::pi;
    std::mt19937 rng(3);
    std::normal_distribution<double> noise(0.0, noiseRms);
    std::vector<float> out(static_cast<size_t>(rate * seconds));
    for (size_t i = 0; i < out.size(); ++i) {
        const double t = static_cast<double>(i) / rate * (1.0 + clockError);
        const double bitPos = t * rds::kBitRate;
        const double whole = std::floor(bitPos);
        const double m = (bits[static_cast<size_t>(whole) % bits.size()] != 0 ? 1.0 : -1.0) *
                         std::sin(kTwoPi * (bitPos - whole));
        out[i] = static_cast<float>(0.5 * std::sin(kTwoPi * 1000.0 * t) +
                                    0.1 * std::cos(kTwoPi * 19'000.0 * t) +
                                    rdsLevel * m * std::sin(kTwoPi * 57'000.0 * t) + noise(rng));
    }
    return out;
}

// Runs a multiplex through the demodulator in blocks, into a station.
rds::Station decode(const std::vector<float>& mpx, double rate, rds::Demodulator& demod) {
    demod.configure(rate, 4096);
    rds::Station station;
    std::array<rds::Group, 8> groups{};
    for (size_t at = 0; at < mpx.size(); at += 3000) {
        const auto piece =
            std::span<const float>(mpx).subspan(at, std::min<size_t>(3000, mpx.size() - at));
        const size_t n = demod.process(piece, groups);
        for (size_t g = 0; g < n; ++g) {
            station.add(groups[g]);
        }
    }
    return station;
}

}  // namespace

TEST_CASE("rds: checkwords agree with the standard's parity-check matrix") {
    // EN 50067:1998 B.1.1, as redsea writes it (src/block_sync.cc): the
    // syndrome is the XOR of the rows of the bits that are set, row 0 for
    // the first bit sent.
    constexpr std::array<uint16_t, 26> kH{
        0b1000000000, 0b0100000000, 0b0010000000, 0b0001000000, 0b0000100000, 0b0000010000,
        0b0000001000, 0b0000000100, 0b0000000010, 0b0000000001, 0b1011011100, 0b0101101110,
        0b0010110111, 0b1010000111, 0b1110011111, 0b1100010011, 0b1101010101, 0b1101110110,
        0b0110111011, 0b1000000001, 0b1111011100, 0b0111101110, 0b0011110111, 0b1010100111,
        0b1110001111, 0b1100011011};
    const auto referenceSyndrome = [&](uint32_t block) {
        uint16_t s = 0;
        for (int k = 0; k < 26; ++k) {
            if ((block >> k & 1U) != 0) {
                s ^= kH[static_cast<size_t>(25 - k)];
            }
        }
        return s;
    };
    // Table B.1's syndromes for blocks carrying each offset.
    const std::array<std::pair<rds::Offset, uint16_t>, 5> expected{{{rds::Offset::A, 0x3D8},
                                                                    {rds::Offset::B, 0x3D4},
                                                                    {rds::Offset::C, 0x25C},
                                                                    {rds::Offset::CPrime, 0x3CC},
                                                                    {rds::Offset::D, 0x258}}};
    std::mt19937 rng(11);
    for (int i = 0; i < 500; ++i) {
        const auto data = static_cast<uint16_t>(rng());
        for (const auto& [offset, syndrome] : expected) {
            const uint32_t block = rds::encodeBlock(data, offset);
            CHECK(referenceSyndrome(block) == syndrome);
            CHECK(rds::syndrome(block) == rds::kOffsetWords[static_cast<size_t>(offset)]);
        }
    }
}

TEST_CASE("rds: block sync finds the groups in a bit stream and corrects short bursts") {
    const rds::StationInfo s = zare();
    std::vector<rds::Group> sent;
    for (int round = 0; round < 3; ++round) {
        for (int seg = 0; seg < 4; ++seg) {
            sent.push_back(rds::psGroup(s, seg));
        }
        for (int seg = 0; seg < 5; ++seg) {
            sent.push_back(rds::radiotextGroup(s, seg, false));
        }
    }
    std::vector<uint8_t> bits{1, 0, 0, 1, 1, 1, 0, 1, 0, 0, 1};  // starts mid-stream
    for (const rds::Group& g : sent) {
        const auto b = rds::groupBits(g);
        bits.insert(bits.end(), b.begin(), b.end());
    }
    const size_t start = 11;
    // Group 20: one wrong bit in block B; group 22: two adjacent wrong bits
    // in block D.
    bits[start + size_t{20 * 104 + 26 + 7}] ^= 1U;
    bits[start + size_t{22 * 104 + 78 + 12}] ^= 1U;
    bits[start + size_t{22 * 104 + 78 + 13}] ^= 1U;

    rds::BlockSync sync;
    std::vector<rds::Group> received;
    rds::Group g;
    for (const uint8_t bit : bits) {
        if (sync.push(bit != 0, g)) {
            received.push_back(g);
        }
    }
    CHECK(sync.synced());
    // Sync takes three blocks, so the first group is lost; then every group
    // arrives, in order.
    REQUIRE(received.size() == sent.size() - 1);
    for (size_t i = 0; i < received.size(); ++i) {
        const rds::Group& want = sent[i + 1];
        const rds::Group& got = received[i];
        for (int b = 0; b < 4; ++b) {
            CHECK(got.ok(b));
            CHECK(got.blocks[static_cast<size_t>(b)] == want.blocks[static_cast<size_t>(b)]);
        }
    }
    CHECK(sync.blocksCorrected() == 2);
    CHECK(sync.blocksFailed() == 0);
}

TEST_CASE("rds: wider errors are mostly caught, and rarely miscorrected") {
    // Correcting 1–2 bit bursts has a price: 51 of the 1024 syndromes mean
    // "fixable", so an error that is not a short burst is taken for one
    // about 5 % of the time (redsea makes the same trade). Short bursts are
    // the common case: one wrong symbol becomes two wrong bits after
    // differential decoding. The station shows a name or text only once all
    // of it has arrived, which limits the harm.
    const rds::StationInfo s = zare();
    std::vector<uint8_t> bits;
    std::vector<rds::Group> sent;
    for (int i = 0; i < 1200; ++i) {
        sent.push_back(rds::radiotextGroup(s, i % 5, false));
        const auto b = rds::groupBits(sent.back());
        bits.insert(bits.end(), b.begin(), b.end());
    }
    // From group 4 on, three scattered wrong bits in block C of every
    // other group (block sync stays: half the blocks C fail at most).
    std::mt19937 rng(5);
    size_t damaged = 0;
    for (size_t g = 4; g < sent.size(); g += 2) {
        std::array<int, 3> at{};
        do {
            at = {static_cast<int>(rng() % 26), static_cast<int>(rng() % 26),
                  static_cast<int>(rng() % 26)};
            std::sort(at.begin(), at.end());
        } while (at[1] - at[0] < 2 || at[2] - at[1] < 2);  // not a burst of 1–2
        for (const int a : at) {
            bits[g * 104 + 52 + static_cast<size_t>(a)] ^= 1U;
        }
        ++damaged;
    }
    rds::BlockSync sync;
    rds::Group got;
    size_t caught = 0;
    size_t wrong = 0;
    for (size_t p = 0; p < bits.size(); ++p) {
        if (!sync.push(bits[p] != 0, got)) {
            continue;
        }
        const size_t index = (p + 1) / 104 - 1;  // a group ends on its last bit
        if (index >= 4 && index % 2 == 0) {
            if (!got.ok(2)) {
                ++caught;
            } else if (got.blocks[2] != sent[index].blocks[2]) {
                ++wrong;
            }
        }
    }
    CAPTURE(caught);
    CAPTURE(wrong);
    CHECK(caught + wrong == damaged);
    CHECK(static_cast<double>(caught) / static_cast<double>(damaged) > 0.9);
    CHECK(static_cast<double>(wrong) / static_cast<double>(damaged) < 0.08);
}

TEST_CASE("rds: a station's name, radiotext, programme type, clock and alternatives") {
    rds::StationInfo s = zare();
    rds::Station station;
    CHECK_FALSE(station.add(rds::psGroup(s, 0)));  // the code once: not yet heard
    CHECK(station.add(rds::psGroup(s, 1)));        // twice: heard
    CHECK(station.heard());
    CHECK(station.pi() == 0xC201);
    CHECK(station.pty() == 10);
    CHECK(station.trafficProgramme());
    CHECK(station.name().empty());  // half a name is never shown
    station.add(rds::psGroup(s, 2));
    station.add(rds::psGroup(s, 3));
    CHECK(station.name() == "ZARE FM");

    for (int seg = 0; seg < 4; ++seg) {
        station.add(rds::radiotextGroup(s, seg, false));
    }
    CHECK(station.radiotext().empty());  // the end mark is in segment 4
    station.add(rds::radiotextGroup(s, 4, false));
    CHECK(station.radiotext() == "Listen to the sky");

    // A new text flips the A/B flag; the old one stays until the new one
    // is complete.
    s.rt = "Meteor-M N2-4";
    station.add(rds::radiotextGroup(s, 0, true));
    CHECK(station.radiotext() == "Listen to the sky");
    for (int seg = 1; seg < 4; ++seg) {
        station.add(rds::radiotextGroup(s, seg, true));
    }
    CHECK(station.radiotext() == "Meteor-M N2-4");

    // Clock: 11 December 2026, 14:05 UTC, local time two hours ahead.
    using namespace std::chrono;
    const int64_t mjd =
        (sys_days{year{2026} / December / 11} - sys_days{year{1858} / November / 17}).count();
    CHECK(mjd == 61385);
    station.add(rds::clockGroup(s, mjd, 14, 5, 4));
    REQUIRE(station.clock());
    CHECK(station.clock()->utc == sys_days{year{2026} / December / 11} + 14h + 5min);
    CHECK(station.clock()->localOffsetMinutes == 120);
    station.add(rds::clockGroup(s, mjd, 23, 59, -7));
    CHECK(station.clock()->localOffsetMinutes == -210);

    // Alternative frequencies (0A block C): "2 follow", 98.0 MHz; then
    // 98.1 MHz and a filler; an LF/MF frequency (250, then its code) is skipped.
    rds::Group af = rds::psGroup(s, 0);
    af.blocks[2] = static_cast<uint16_t>(226 << 8 | 105);
    station.add(af);
    af.blocks[2] = static_cast<uint16_t>(106 << 8 | 205);
    station.add(af);
    af.blocks[2] = static_cast<uint16_t>(250 << 8 | 20);
    station.add(af);
    CHECK(station.alternativeFrequencies() == std::vector<int64_t>{98'000'000, 98'100'000});

    // Another station's code starts over.
    rds::StationInfo other = s;
    other.pi = 0xC202;
    station.add(rds::psGroup(other, 0));
    CHECK(station.name().empty());
    CHECK_FALSE(station.clock());
}

TEST_CASE("rds: characters from the RDS table") {
    // G0's letters (Romanian among them: ş Ş â î, cedilla forms; RDS has no ă or ţ).
    const std::string text = "Ştiri în Bârlad, 5 €";
    const std::vector<uint8_t> codes = rds::fromUtf8(text);
    CHECK(codes[0] == 0x8C);
    CHECK(rds::toUtf8(codes) == text);
    // The lower half's differences from ASCII, and control codes.
    const std::array<uint8_t, 5> special{0x24, 0x5E, 0x0D, 'A', 0xAB};
    CHECK(rds::toUtf8(special) == "¤― A$");
}

TEST_CASE("rds: the demodulator reads a station from its multiplex") {
    const rds::StationInfo s = zare();
    const std::vector<uint8_t> bits = rds::demoTransmission(s);
    constexpr double kRate = 200'000.0;

    SUBCASE("clean, RDS at 3 kHz of deviation") {
        rds::Demodulator demod;
        const rds::Station station = decode(multiplex(kRate, 3.0, bits, 0.04, 0.01), kRate, demod);
        CHECK(station.name() == "ZARE FM");
        CHECK(station.radiotext() == "Listen to the sky");
        CHECK(station.pty() == 10);
        CHECK(demod.blockSync().blocksFailed() < 5);
    }
    SUBCASE("a receiver clock 80 ppm fast, other sample rates") {
        for (const double rate : {171'000.0, 240'000.0, 300'000.0}) {
            CAPTURE(rate);
            rds::Demodulator demod;
            const rds::Station station =
                decode(multiplex(rate, 3.0, bits, 0.04, 0.01, 80e-6), rate, demod);
            CHECK(station.name() == "ZARE FM");
            CHECK(station.radiotext() == "Listen to the sky");
        }
    }
    SUBCASE("weak: RDS about 10 dB over the noise in its band") {
        rds::Demodulator demod;
        const rds::Station station = decode(multiplex(kRate, 5.0, bits, 0.03, 0.05), kRate, demod);
        CHECK(station.name() == "ZARE FM");
    }
    SUBCASE("no RDS: nothing is made up") {
        rds::Demodulator demod;
        const rds::Station station = decode(multiplex(kRate, 3.0, bits, 0.0, 0.02), kRate, demod);
        CHECK_FALSE(station.heard());
        CHECK(station.name().empty());
    }
}

TEST_CASE("rds: an FM station with RDS through the wideband FM demodulator") {
    const rds::StationInfo s = zare();
    const std::vector<uint8_t> bits = rds::demoTransmission(s);
    constexpr uint32_t kRate = 2'400'000;
    const std::array carriers{dsp::Carrier{.offsetHz = 300'000.0,
                                           .amplitude = 0.3F,
                                           .deviationHz = 50'000.0,
                                           .toneHz = 1000.0,
                                           .pilotDeviationHz = 7'500.0,
                                           .rdsDeviationHz = 3'000.0,
                                           .rdsBits = bits}};
    dsp::SignalGenerator generator(kRate, 0.02F);
    dsp::AudioDemodulator fm;
    fm.configure(kRate, 48'000, {.mode = dsp::DemodMode::Wfm, .offsetHz = 300'000.0});
    REQUIRE(fm.channelRateHz() >= 128'000.0);
    rds::Demodulator demod;
    demod.configure(fm.channelRateHz(), 32'768);
    rds::Station station;
    std::vector<uint8_t> iq(65'536);
    std::vector<float> audio(fm.maxAudioSamples(iq.size()));
    std::array<rds::Group, 8> groups{};
    const auto blocks = static_cast<size_t>(2.5 * kRate * 2 / static_cast<double>(iq.size()));
    for (size_t b = 0; b < blocks; ++b) {
        generator.generate(carriers, iq);
        fm.process(iq, audio);
        const size_t n = demod.process(fm.multiplex(), groups);
        for (size_t g = 0; g < n; ++g) {
            station.add(groups[g]);
        }
    }
    CHECK(station.pi() == 0xC201);
    CHECK(station.name() == "ZARE FM");
    CHECK(station.radiotext() == "Listen to the sky");
}

TEST_CASE("rds view: the station's clock, and groups from before a retune") {
    using namespace std::chrono;
    const rds::ClockTime clock{sys_days{year{2026} / December / 11} + 23h + 40min, 120};
    CHECK(ui::stationClockText(clock) == "01:40");  // past midnight, local time
    CHECK(ui::stationClockText({clock.utc, -210}) == "20:10");

    const rds::StationInfo s = zare();
    ui::RdsView view;
    view.tunedTo(99'600'000);
    const auto message = [](const rds::Group& g, int64_t hz) {
        return device::RdsMessage{.group = g, .frequencyHz = hz, .time = {}};
    };
    // Still queued from the station before: ignored.
    for (int seg = 0; seg < 4; ++seg) {
        CHECK_FALSE(view.add(message(rds::psGroup(s, seg), 99'100'000)));
    }
    CHECK_FALSE(view.station().heard());
    bool changed = false;
    for (int seg = 0; seg < 4; ++seg) {
        changed = view.add(message(rds::psGroup(s, seg), 99'600'000)) || changed;
    }
    CHECK(changed);  // the name arrived: a journal update
    CHECK(view.station().name() == "ZARE FM");
    CHECK_FALSE(view.add(message(rds::psGroup(s, 0), 99'600'000)));  // nothing new
    view.tunedTo(0);                                                 // not in wideband FM any more
    CHECK(view.station().name().empty());
}
