// SPDX-License-Identifier: GPL-3.0-or-later
//
// SimulatedSource: a pretend stick with pretend transmitters on the air.
//
// Each transmitter sits at an absolute frequency; the source produces what a
// stick tuned to its current centre would see: the transmitters inside the
// captured span, at their offsets, plus noise. It can be retuned, so the
// scanner's sweep (which hops across a range) can be tested end to end, and
// shown, without hardware. A transmitter can also key up and down on a
// cycle, like a walkie-talkie or a sensor that sends every few seconds, or
// be keyed on and off in a pattern (on-off keying: a sensor's message, which
// rtl_433 can decode).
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
    // On-off keying, from the start of each period: on for keying[0]
    // seconds, off for keying[1], on for keying[2]… (replaces onSeconds;
    // the carrier is plain, without FM or AM).
    std::vector<double> keying{};
    // FM broadcast: RDS bits (rds::demoTransmission), sent with a 19 kHz
    // pilot; empty = none.
    std::vector<uint8_t> rdsBits{};
};

// The keying of a Nexus-style thermometer's message (a format many cheap
// 433.92 MHz sensors share; rtl_433 decodes it as "Nexus-TH"): 36 bits,
// each a 500 µs pulse then a 1 ms gap for 0 or a 2 ms gap for 1, ended by
// a pulse and a 4 ms gap, sent 12 times. Bits: the id (8), battery ok (1),
// 0, the channel − 1 (2), the temperature in tenths of °C (12, two's
// complement), 1111, the humidity in % (8).
std::vector<double> nexusKeying(uint8_t id, int channel, int temperatureTenthsC, int humidity);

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
    // the airband, marine, PMR446 (keying up now and then), two 433.92 MHz
    // thermometers (a message every 30 and 47 s) and a 868 MHz meter.
    static std::vector<SimulatedTransmitter> demoBand();

private:
    void run(BlockQueue& queue);
    // Adds the keyed transmitters to one block starting at `t` seconds.
    void addKeyed(std::vector<uint8_t>& buffer, int64_t centre, double t) const;

    std::vector<SimulatedTransmitter> m_transmitters;
    std::vector<std::vector<double>> m_keyingEdges;  // per transmitter
    SimulatedSourceOptions m_options;
    std::atomic<int64_t> m_centerFrequencyHz;
    std::thread m_thread;
    std::atomic<bool> m_stopRequested{false};
};

}  // namespace zarescope::device
