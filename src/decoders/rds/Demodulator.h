// SPDX-License-Identifier: GPL-3.0-or-later
//
// rds::Demodulator: RDS groups out of an FM station's multiplex signal (the
// FM discriminator's output before de-emphasis, at the channel rate, which
// must be at least about 128 kS/s so 57 kHz ± 2.4 kHz fits).
//
//   multiplex → shift 57 kHz to 0 Hz → low-pass + decimate to about
//   16.7 kS/s (≈ 7 samples a symbol) → 2.6 kHz channel filter → level
//   (AGC) → Costas loop (the subcarrier's phase) → matched filter (a
//   symbol-long moving sum) → Gardner timing recovery → symbols at
//   2375 a second → biphase: one bit from each pair of symbols, (s₁ − s₂)/2
//   → differential decoding (bit ≠ previous bit) → BlockSync → groups.
//
// The subcarrier is double-sideband suppressed-carrier AM of a biphase
// (Manchester) signal, i.e. BPSK at 2375 symbols a second with each bit a
// +/− pair. The Costas loop's 180° ambiguity flips every symbol, which the
// differential coding cancels. Which pairs of symbols form bits is found
// by comparing the energy of the two possible pairings (as redsea does).
//
// Sources: IEC 62106 / EN 50067 section 1 (modulation, 1187.5 bit/s,
// biphase, differential coding); redsea's src/dsp/subcarrier.cc (the same
// chain with liquid-dsp: 57 kHz NCO, 2.4 kHz low-pass, symbol sync, PSK2,
// biphase and delta decoders); F. M. Gardner, "A BPSK/QPSK timing-error
// detector for sampled receivers", IEEE Trans. Commun. 34(5), 1986.
//
// configure() allocates; process() never does.

#pragma once

#include "decoders/rds/Rds.h"
#include "dsp/Filters.h"

#include <array>
#include <cstdint>
#include <span>
#include <vector>

namespace zarescope::rds {

class Demodulator {
public:
    // Prepares for a multiplex at `rateHz` and blocks of up to `maxSamples`.
    void configure(double rateHz, size_t maxSamples);
    // Starts over (another station), keeping the configuration.
    void reset();

    // Reads multiplex samples and writes the groups completed to `out`;
    // returns how many (at most out.size(); any more are dropped).
    size_t process(std::span<const float> mpx, std::span<Group> out);

    [[nodiscard]] double rateHz() const { return m_rate; }
    [[nodiscard]] bool synced() const { return m_sync.synced(); }
    [[nodiscard]] const BlockSync& blockSync() const { return m_sync; }

private:
    void chip(float value, std::span<Group> out, size_t& count);

    double m_rate = 0.0;
    double m_outRate = 0.0;
    double m_samplesPerSymbol = 0.0;

    dsp::FrequencyShifter m_shifter;
    std::vector<dsp::DecimatingFir<dsp::Complex>> m_stages;
    dsp::DecimatingFir<dsp::Complex> m_channel;
    std::vector<dsp::Complex> m_work;
    std::vector<dsp::Complex> m_a;
    std::vector<dsp::Complex> m_b;

    // Level and carrier.
    float m_level = 0.0F;
    double m_phase = 0.0;
    double m_freq = 0.0;

    // Matched filter: a moving sum one symbol long.
    std::vector<float> m_box;
    size_t m_boxPos = 0;
    float m_boxSum = 0.0F;

    // Timing: the matched filter's output, with absolute sample numbers.
    static constexpr size_t kHistory = 64;
    std::array<float, kHistory> m_history{};
    uint64_t m_samples = 0;     // samples seen
    double m_nextStrobe = 0.0;  // when the next symbol is due (sample number)
    double m_periodTrim = 0.0;  // the timing loop's integral part
    float m_lastSymbol = 0.0F;

    // Biphase and differential decoding.
    uint64_t m_symbols = 0;
    float m_previousSymbol = 0.0F;
    std::array<float, 2> m_pairEnergy{};
    bool m_lastRawBit = false;

    BlockSync m_sync;
};

}  // namespace zarescope::rds
