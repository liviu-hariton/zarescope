// SPDX-License-Identifier: GPL-3.0-or-later
//
// IqTap: a narrow slice of the capture, as cu8, for a program that decodes
// it on its own (rtl_433, the scanner's devices; docs/DECISIONS.md,
// 2026-12-11).
//
//   cu8 → complex → shift the slice's centre to 0 Hz → low-pass + decimate
//   (in stages) to about 250 kS/s → level → cu8
//
// 433.92 MHz sensors are cheap and drift by tens of kilohertz, so the slice
// keeps ±40 % of its own rate (±96 kHz at 240 kS/s, what rtl_433 sees at its
// default 250 kS/s). The decimation is a whole number: 2.4 MS/s → 240 kS/s,
// 2.048 MS/s → 256 kS/s.
//
// Levelling: the slice is scaled so its noise floor sits at about −22 dBFS.
// rtl_433's pulse detector is tuned for a stick at its own automatic gain,
// with signals near full scale: by default it ignores pulses under −12 dBFS
// (`-Y minlevel`), and lowering that lets noise through instead. Checked with
// rtl_433 25.12 on synthetic sensors: with the noise at −37 dBFS a message
// needed 30 dB of SNR to decode; at −20 to −25 dBFS, 8–12 dB. After the
// decimation the stick's own noise is far below that, so the slice is
// raised (by up to 40 dB). The floor is the 20th percentile of each block's
// sample power (for complex noise, 0.223 of its mean), followed quickly
// down and slowly up, in dB, so bursts don't lift it. A strong signal
// lowers the gain instead, at once, so nothing goes over −3 dBFS (clipping
// would cap the SNR rtl_433 measures); it recovers over about 10 s. SNR is
// unchanged; the levels rtl_433 reports ("rssi") become relative.
//
// configure() allocates; setOffset() and process() never do.

#pragma once

#include "dsp/Filters.h"

#include <cstdint>
#include <span>
#include <vector>

namespace zarescope::dsp {

class IqTap {
public:
    static constexpr double kTargetRateSps = 250'000.0;
    static constexpr double kPassShare = 0.4;  // of the output rate, each side

    // Prepares for `inputRateSps`, blocks of at most `maxBlockBytes`.
    void configure(uint32_t inputRateSps, size_t maxBlockBytes);
    [[nodiscard]] uint32_t inputRateSps() const { return m_inputRate; }
    [[nodiscard]] uint32_t outputRateSps() const { return m_outputRate; }

    // The slice's centre, from the capture's centre (Hz).
    void setOffset(double offsetHz);
    [[nodiscard]] double offsetHz() const { return m_offsetHz; }

    // One block of cu8 in, the slice as cu8 out (`out` must hold
    // maxOutputBytes(iq.size())). Returns the bytes written.
    size_t process(std::span<const uint8_t> iq, std::span<uint8_t> out);
    [[nodiscard]] size_t maxOutputBytes(size_t iqBytes) const;

    // Levelling (on by default; off: the slice keeps the capture's levels).
    void setLevelling(bool on) { m_levelling = on; }
    [[nodiscard]] float gainDb() const;

private:
    uint32_t m_inputRate = 0;
    uint32_t m_outputRate = 0;
    size_t m_decimation = 1;
    double m_offsetHz = 0.0;
    FrequencyShifter m_shifter;
    std::vector<DecimatingFir<Complex>> m_stages;
    std::vector<Complex> m_a;
    std::vector<Complex> m_b;
    // Levelling.
    bool m_levelling = true;
    std::vector<float> m_power;  // one block's sample powers (scratch)
    float m_floorDb = 0.0F;      // the floor's mean power (dBFS)
    bool m_floorKnown = false;
    float m_limitDb = 0.0F;  // the most gain the recent peaks allow
    bool m_limitKnown = false;
    float m_gain = 1.0F;
};

}  // namespace zarescope::dsp
