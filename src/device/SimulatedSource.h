// SPDX-License-Identifier: GPL-3.0-or-later
//
// SimulatedSource: a pretend stick with pretend transmitters on the air.
//
// Each transmitter sits at an absolute frequency; the source produces what a
// stick tuned to its current centre would see: the transmitters inside the
// captured span, at their offsets, plus noise. It can be retuned, so the
// scanner's sweep (which hops across a range) can be tested end to end, and
// shown, without hardware. A transmitter can also key up and down on a
// cycle, like a walkie-talkie or a sensor that sends every few seconds.
//
// Samples are made with dsp::SignalGenerator, in real time (paced at the
// sample rate) or as fast as the consumer takes them.

#pragma once

#include "device/SampleSource.h"
#include "dsp/SignalGenerator.h"

#include <atomic>
#include <string>
#include <thread>
#include <vector>

namespace zarescope::device {

struct SimulatedTransmitter {
    int64_t frequencyHz = 0;
    float amplitude = 0.05F;   // 1.0 = full scale
    double deviationHz = 0.0;  // FM by a tone, as in dsp::Carrier
    double toneHz = 1000.0;
    float amDepth = 0.0F;
    // Keyed on for `onSeconds` out of every `periodSeconds` (0 = always on).
    double onSeconds = 0.0;
    double periodSeconds = 0.0;
};

struct SimulatedSourceOptions {
    int64_t centerFrequencyHz = 446'000'000;
    uint32_t sampleRateSps = 2'400'000;
    float noiseRms = 0.02F;
    bool realTime = true;
    std::string name = "Simulated receiver";
};

class SimulatedSource final : public SampleSource {
public:
    SimulatedSource(std::vector<SimulatedTransmitter> transmitters,
                    SimulatedSourceOptions options = {});
    ~SimulatedSource() override;
    SimulatedSource(const SimulatedSource&) = delete;
    SimulatedSource& operator=(const SimulatedSource&) = delete;
    SimulatedSource(SimulatedSource&&) = delete;
    SimulatedSource& operator=(SimulatedSource&&) = delete;

    bool start(BlockQueue& queue, std::string& error) override;
    void stop() override;
    [[nodiscard]] SourceInfo info() const override;
    [[nodiscard]] bool tunable() const override { return true; }
    bool tune(int64_t frequencyHz, std::string& error) override;

    // A handful of transmitters across VHF and UHF, for a demo: FM radio,
    // the airband, marine, PMR446 (keying up now and then), a 433.92 MHz
    // sensor (a short burst every 30 s) and a 868 MHz one.
    static std::vector<SimulatedTransmitter> demoBand();

private:
    void run(BlockQueue& queue);

    std::vector<SimulatedTransmitter> m_transmitters;
    SimulatedSourceOptions m_options;
    std::atomic<int64_t> m_centerFrequencyHz;
    std::thread m_thread;
    std::atomic<bool> m_stopRequested{false};
};

}  // namespace zarescope::device
