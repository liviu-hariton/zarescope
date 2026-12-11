// SPDX-License-Identifier: GPL-3.0-or-later

#include "device/SimulatedSource.h"

#include "decoders/rds/Rds.h"
#include "device/RtlSdrSource.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <complex>
#include <iterator>
#include <numbers>
#include <numeric>

namespace zarescope::device {

namespace {
// What a broadcast station adds to its audio: the stereo pilot at 10 % of
// the 75 kHz deviation, RDS at about 4 % (stations use 2–5 kHz).
constexpr double kPilotDeviationHz = 7'500.0;
constexpr double kRdsDeviationHz = 3'000.0;
}  // namespace

std::vector<double> nexusKeying(uint8_t id, int channel, int temperatureTenthsC, int humidity) {
    // Layout as rtl_433's nexus.c documents it (IIIIIIII B0CC TTTTTTTTTTTT
    // 1111 HHHHHHHH).
    uint64_t bits = id;
    bits = (bits << 1) | 1U;  // battery ok
    bits = (bits << 1);
    bits = (bits << 2) | static_cast<uint64_t>((channel - 1) & 0x3);
    bits = (bits << 12) | static_cast<uint64_t>(temperatureTenthsC & 0xFFF);
    bits = (bits << 4) | 0xFU;
    bits = (bits << 8) | static_cast<uint64_t>(humidity & 0xFF);
    constexpr int kBits = 36;
    std::vector<double> keying;
    for (int repeat = 0; repeat < 12; ++repeat) {
        for (int i = kBits - 1; i >= 0; --i) {
            keying.push_back(500e-6);
            keying.push_back(((bits >> i) & 1U) != 0 ? 2000e-6 : 1000e-6);
        }
        keying.push_back(500e-6);
        keying.push_back(4000e-6);
    }
    return keying;
}

SimulatedSource::SimulatedSource(std::vector<SimulatedTransmitter> transmitters,
                                 SimulatedSourceOptions options)
    : m_transmitters(std::move(transmitters)),
      m_options(std::move(options)),
      m_centerFrequencyHz(m_options.centerFrequencyHz) {
    // Each keyed transmitter's edges: when each part of its keying ends.
    for (const SimulatedTransmitter& tx : m_transmitters) {
        std::vector<double>& edges = m_keyingEdges.emplace_back();
        std::partial_sum(tx.keying.begin(), tx.keying.end(), std::back_inserter(edges));
    }
}

SimulatedSource::~SimulatedSource() { stop(); }

bool SimulatedSource::start(BlockQueue& queue, std::string& /*error*/) {
    stop();
    resetState();
    m_stopRequested.store(false);
    m_thread = std::thread([this, &queue] { run(queue); });
    return true;
}

void SimulatedSource::stop() {
    m_stopRequested.store(true);
    if (m_thread.joinable()) {
        m_thread.join();
    }
}

SourceInfo SimulatedSource::info() const {
    return {SourceKind::Device, m_options.name, m_centerFrequencyHz.load(),
            m_options.sampleRateSps};
}

bool SimulatedSource::tune(int64_t frequencyHz, std::string& error) {
    if (frequencyHz < kMinFrequencyHz || frequencyHz > kMaxFrequencyHz) {
        error = "frequency out of the receiver's range";
        return false;
    }
    m_centerFrequencyHz.store(frequencyHz);
    return true;
}

void SimulatedSource::run(BlockQueue& queue) {
    using namespace std::chrono;
    const uint32_t rate = m_options.sampleRateSps;
    dsp::SignalGenerator generator(rate, m_options.noiseRms);
    // Allocated once: one block, and room for every transmitter's carrier.
    std::vector<uint8_t> buffer(kBlockBytes);
    std::vector<dsp::Carrier> carriers;
    carriers.reserve(m_transmitters.size());
    const double half = static_cast<double>(rate) / 2.0;
    const auto paceStart = steady_clock::now();
    const auto startUtc = system_clock::now();
    uint64_t samples = 0;

    while (!m_stopRequested.load(std::memory_order_relaxed)) {
        const int64_t centre = m_centerFrequencyHz.load(std::memory_order_relaxed);
        const double t = static_cast<double>(samples) / static_cast<double>(rate);
        carriers.clear();
        for (const SimulatedTransmitter& tx : m_transmitters) {
            const auto offset = static_cast<double>(tx.frequencyHz - centre);
            if (std::abs(offset) >= half) {
                continue;
            }
            if (!tx.keying.empty()) {
                continue;  // added below, sample by sample
            }
            if (tx.periodSeconds > 0.0 && std::fmod(t, tx.periodSeconds) >= tx.onSeconds) {
                continue;  // keyed off
            }
            dsp::Carrier carrier{offset, tx.amplitude, tx.deviationHz, tx.toneHz, tx.amDepth};
            if (!tx.rdsBits.empty()) {
                carrier.pilotDeviationHz = kPilotDeviationHz;
                carrier.rdsDeviationHz = kRdsDeviationHz;
                carrier.rdsBits = tx.rdsBits;
            }
            carriers.push_back(carrier);
        }
        generator.generate(carriers, buffer);
        addKeyed(buffer, centre, t);

        const auto offset = duration_cast<system_clock::duration>(duration<double>(t));
        if (!m_options.realTime) {
            while (queue.beginWrite() == nullptr) {
                if (m_stopRequested.load(std::memory_order_relaxed)) {
                    return;
                }
                std::this_thread::yield();
            }
        }
        pushBlock(queue, buffer, centre, rate, startUtc + offset);
        samples += kBlockBytes / 2;
        if (m_options.realTime) {
            std::this_thread::sleep_until(
                paceStart + duration_cast<steady_clock::duration>(duration<double>(
                                static_cast<double>(samples) / static_cast<double>(rate))));
        }
    }
}

void SimulatedSource::addKeyed(std::vector<uint8_t>& buffer, int64_t centre, double t) const {
    const uint32_t rate = m_options.sampleRateSps;
    const double half = static_cast<double>(rate) / 2.0;
    const size_t count = buffer.size() / 2;
    const double blockSeconds = static_cast<double>(count) / rate;
    for (size_t k = 0; k < m_transmitters.size(); ++k) {
        const SimulatedTransmitter& tx = m_transmitters[k];
        const std::vector<double>& edges = m_keyingEdges[k];
        const auto offset = static_cast<double>(tx.frequencyHz - centre);
        if (edges.empty() || std::abs(offset) >= half) {
            continue;
        }
        const double length = edges.back();
        const double period = std::max(tx.periodSeconds, length);
        const double start = std::fmod(t, period);
        if (start >= length && start + blockSeconds < period) {
            continue;  // quiet for this whole block
        }
        for (size_t n = 0; n < count; ++n) {
            const double time = t + static_cast<double>(n) / rate;
            // On during the even-numbered parts (the first is on).
            const auto part = std::ranges::upper_bound(edges, std::fmod(time, period));
            if (part == edges.end() || (part - edges.begin()) % 2 != 0) {
                continue;
            }
            const double phase = 2.0 * std::numbers::pi * std::fmod(offset * time, 1.0);
            const auto add = [&](size_t i, double value) {
                const double sample = (buffer[i] - 127.5) + value * 127.5;
                buffer[i] = static_cast<uint8_t>(std::clamp(std::lround(sample + 127.5), 0L, 255L));
            };
            add(2 * n, tx.amplitude * std::cos(phase));
            add(2 * n + 1, tx.amplitude * std::sin(phase));
        }
    }
}

std::vector<SimulatedTransmitter> SimulatedSource::demoBand() {
    std::vector<SimulatedTransmitter> band;
    // FM radio: a few strong stations, three of them with RDS (made-up
    // names; ŞTIRI uses one of RDS's Romanian letters).
    for (const int64_t f :
         {88'600'000LL, 91'400'000LL, 95'800'000LL, 99'100'000LL, 104'300'000LL}) {
        band.push_back({f, 0.12F, 75'000.0, 1000.0, 0.0F, 0.0, 0.0, {}});
    }
    const auto withRds = [&band](int64_t frequencyHz, const rds::StationInfo& station) {
        for (SimulatedTransmitter& tx : band) {
            if (tx.frequencyHz == frequencyHz) {
                tx.rdsBits = rds::demoTransmission(station);
            }
        }
    };
    withRds(88'600'000, {.pi = 0xE1A1,
                         .pty = 10,
                         .tp = false,
                         .ta = false,
                         .ps = "ZARE FM",
                         .rt = "Zarescope demo band: simulated stations"});
    withRds(95'800'000, {.pi = 0xE1A2,
                         .pty = 1,
                         .tp = true,
                         .ta = true,
                         .ps = "ŞTIRI",
                         .rt = "Clear skies tonight, good for a satellite pass"});
    withRds(104'300'000, {.pi = 0xE1A3,
                          .pty = 14,
                          .tp = false,
                          .ta = false,
                          .ps = "CLASIC",
                          .rt = "Now playing: a 1 kHz tone"});
    // Air traffic control, AM, on and off.
    band.push_back({118'100'000, 0.04F, 0.0, 800.0, 0.6F, 4.0, 11.0, {}});
    band.push_back({127'830'000, 0.03F, 0.0, 600.0, 0.6F, 3.0, 17.0, {}});
    band.push_back({118'700'000, 0.03F, 0.0, 700.0, 0.6F, 3.5, 15.0, {}});
    // Two-metre amateur repeater, marine channel 16.
    band.push_back({145'600'000, 0.05F, 2'500.0, 1000.0, 0.0F, 6.0, 20.0, {}});
    band.push_back({156'800'000, 0.03F, 2'500.0, 700.0, 0.0F, 5.0, 25.0, {}});
    // PMR446 channels 1, 3 and 7: walkie-talkies keying up now and then.
    band.push_back({446'006'250, 0.05F, 2'000.0, 900.0, 0.0F, 3.0, 9.0, {}});
    band.push_back({446'031'250, 0.03F, 2'000.0, 500.0, 0.0F, 2.0, 14.0, {}});
    band.push_back({446'081'250, 0.04F, 2'000.0, 700.0, 0.0F, 4.0, 21.0, {}});
    // LPD433 channel 12, a cheap handheld; marine channel 6, ship to ship.
    band.push_back({433'350'000, 0.03F, 2'500.0, 800.0, 0.0F, 2.5, 13.0, {}});
    band.push_back({156'300'000, 0.03F, 2'500.0, 650.0, 0.0F, 3.0, 19.0, {}});
    // Sensors: two thermometers near 433.92 MHz (indoors and out, sending
    // their message every 30 and 47 s), a meter at 868.3 MHz.
    band.push_back({433'925'000, 0.2F, 0.0, 0.0, 0.0F, 0.0, 30.0, nexusKeying(165, 1, 214, 56)});
    // The second starts 11 s into its period (on for 0 s, then off), so the
    // two never send at once: a collision decodes as some other device.
    std::vector<double> outdoor = nexusKeying(42, 2, 48, 81);
    outdoor.insert(outdoor.begin(), {0.0, 11.0});
    band.push_back({433'905'000, 0.08F, 0.0, 0.0, 0.0F, 0.0, 47.0, std::move(outdoor)});
    band.push_back({868'300'000, 0.04F, 0.0, 1000.0, 0.0F, 0.3, 16.0, {}});
    return band;
}

}  // namespace zarescope::device
