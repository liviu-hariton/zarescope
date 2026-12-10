// SPDX-License-Identifier: GPL-3.0-or-later

#include "device/SimulatedSource.h"

#include "device/RtlSdrSource.h"

#include <chrono>
#include <cmath>

namespace zarescope::device {

SimulatedSource::SimulatedSource(std::vector<SimulatedTransmitter> transmitters,
                                 SimulatedSourceOptions options)
    : m_transmitters(std::move(transmitters)),
      m_options(std::move(options)),
      m_centerFrequencyHz(m_options.centerFrequencyHz) {}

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
            if (tx.periodSeconds > 0.0 && std::fmod(t, tx.periodSeconds) >= tx.onSeconds) {
                continue;  // keyed off
            }
            carriers.push_back({offset, tx.amplitude, tx.deviationHz, tx.toneHz, tx.amDepth});
        }
        generator.generate(carriers, buffer);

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

std::vector<SimulatedTransmitter> SimulatedSource::demoBand() {
    std::vector<SimulatedTransmitter> band;
    // FM radio: a few strong stations.
    for (const int64_t f :
         {88'600'000LL, 91'400'000LL, 95'800'000LL, 99'100'000LL, 104'300'000LL}) {
        band.push_back({f, 0.12F, 75'000.0, 1000.0});
    }
    // Air traffic control, AM, on and off.
    band.push_back({118'100'000, 0.04F, 0.0, 800.0, 0.6F, 4.0, 11.0});
    band.push_back({127'830'000, 0.03F, 0.0, 600.0, 0.6F, 3.0, 17.0});
    band.push_back({118'700'000, 0.03F, 0.0, 700.0, 0.6F, 3.5, 15.0});
    // Two-metre amateur repeater, marine channel 16.
    band.push_back({145'600'000, 0.05F, 2'500.0, 1000.0, 0.0F, 6.0, 20.0});
    band.push_back({156'800'000, 0.03F, 2'500.0, 700.0, 0.0F, 5.0, 25.0});
    // PMR446 channels 1, 3 and 7: walkie-talkies keying up now and then.
    band.push_back({446'006'250, 0.05F, 2'000.0, 900.0, 0.0F, 3.0, 9.0});
    band.push_back({446'031'250, 0.03F, 2'000.0, 500.0, 0.0F, 2.0, 14.0});
    band.push_back({446'081'250, 0.04F, 2'000.0, 700.0, 0.0F, 4.0, 21.0});
    // LPD433 channel 12, a cheap handheld; marine channel 6, ship to ship.
    band.push_back({433'350'000, 0.03F, 2'500.0, 800.0, 0.0F, 2.5, 13.0});
    band.push_back({156'300'000, 0.03F, 2'500.0, 650.0, 0.0F, 3.0, 19.0});
    // Sensors: a weather station at 433.92 MHz, a meter at 868.3 MHz.
    band.push_back({433'920'000, 0.06F, 0.0, 1000.0, 0.0F, 0.4, 30.0});
    band.push_back({868'300'000, 0.04F, 0.0, 1000.0, 0.0F, 0.3, 16.0});
    return band;
}

}  // namespace zarescope::device
