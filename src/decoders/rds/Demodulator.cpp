// SPDX-License-Identifier: GPL-3.0-or-later

#include "decoders/rds/Demodulator.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace zarescope::rds {

namespace {

constexpr double kSymbolRate = 2.0 * kBitRate;  // biphase: two symbols a bit
constexpr double kTargetRate = 16'000.0;        // decimate to at least this
constexpr double kChannelCutoffHz = 2'600.0;    // RDS fills ±2.4 kHz
constexpr double kChannelTransitionHz = 1'200.0;

// Loop gains, per sample (carrier) and per symbol (timing). The carrier
// loop settles in a few tens of milliseconds and follows the few hertz a
// receiver's clock error moves the subcarrier.
constexpr double kCostasAlpha = 0.006;
constexpr double kCostasBeta = kCostasAlpha * kCostasAlpha / 4.0;
constexpr double kTimingGain = 0.04;
constexpr double kTimingTrimGain = 0.0005;
constexpr float kPairMemory = 0.99F;  // biphase pairing: about 100 symbols

}  // namespace

void Demodulator::configure(double rateHz, size_t maxSamples) {
    m_rate = rateHz;
    m_stages.clear();
    const auto total = std::max<size_t>(1, static_cast<size_t>(std::floor(rateHz / kTargetRate)));
    double rate = rateHz;
    for (const size_t factor : dsp::decimationStages(total)) {
        const double outRate = rate / static_cast<double>(factor);
        // Nothing that would fold into the RDS band may pass.
        const double transition = std::max(outRate - 2.0 * kChannelCutoffHz, outRate * 0.1);
        m_stages.emplace_back(dsp::designLowPass(kChannelCutoffHz + transition / 2.0, rate,
                                                 dsp::tapsForTransition(transition, rate)),
                              factor);
        rate = outRate;
    }
    m_outRate = rate;
    m_samplesPerSymbol = m_outRate / kSymbolRate;
    m_channel = dsp::DecimatingFir<dsp::Complex>(
        dsp::designLowPass(kChannelCutoffHz, m_outRate,
                           dsp::tapsForTransition(kChannelTransitionHz, m_outRate)),
        1);
    m_shifter = dsp::FrequencyShifter{};
    m_shifter.configure(kSubcarrierHz, rateHz);
    m_work.assign(maxSamples, {});
    m_a.assign(maxSamples + 1, {});
    m_b.assign(maxSamples + 1, {});
    m_box.assign(std::max<size_t>(1, static_cast<size_t>(std::lround(m_samplesPerSymbol))), 0.0F);
    reset();
}

void Demodulator::reset() {
    m_level = 0.0F;
    m_phase = 0.0;
    m_freq = 0.0;
    std::fill(m_box.begin(), m_box.end(), 0.0F);
    m_boxPos = 0;
    m_boxSum = 0.0F;
    m_history.fill(0.0F);
    m_samples = 0;
    m_nextStrobe = m_samplesPerSymbol + 2.0;
    m_periodTrim = 0.0;
    m_lastSymbol = 0.0F;
    m_symbols = 0;
    m_previousSymbol = 0.0F;
    m_pairEnergy = {};
    m_lastRawBit = false;
    m_sync.reset();
}

size_t Demodulator::process(std::span<const float> mpx, std::span<Group> out) {
    if (m_work.empty()) {
        return 0;
    }
    size_t count = 0;
    // Blocks larger than the work buffer are taken in pieces.
    for (size_t start = 0; start < mpx.size(); start += m_work.size()) {
        const std::span<const float> piece =
            mpx.subspan(start, std::min(m_work.size(), mpx.size() - start));
        std::span<dsp::Complex> work(m_work.data(), piece.size());
        for (size_t i = 0; i < piece.size(); ++i) {
            work[i] = {piece[i], 0.0F};
        }
        m_shifter.process(work);
        std::span<const dsp::Complex> in = work;
        std::vector<dsp::Complex>* target = &m_a;
        for (auto& stage : m_stages) {
            const size_t n = stage.process(in, *target);
            in = std::span<const dsp::Complex>(target->data(), n);
            target = target == &m_a ? &m_b : &m_a;
        }
        const size_t n = m_channel.process(in, *target);
        const std::span<const dsp::Complex> baseband(target->data(), n);

        for (const dsp::Complex& sample : baseband) {
            // Level: follow the mean magnitude over about 50 ms.
            const float magnitude = std::abs(sample);
            m_level = m_level <= 0.0F
                          ? magnitude
                          : m_level + (magnitude - m_level) / static_cast<float>(0.05 * m_outRate);
            const dsp::Complex z = sample / std::max(m_level, 1e-9F);

            // Costas loop: rotate by the estimated phase; for BPSK the error
            // is I·Q (zero when all the energy sits on I).
            const auto rotation = dsp::Complex(static_cast<float>(std::cos(m_phase)),
                                               static_cast<float>(-std::sin(m_phase)));
            const dsp::Complex locked = z * rotation;
            const double error = std::clamp(
                static_cast<double>(locked.real()) * static_cast<double>(locked.imag()), -1.0, 1.0);
            m_freq += kCostasBeta * error;
            m_phase += m_freq + kCostasAlpha * error;
            m_phase = std::remainder(m_phase, 2.0 * std::numbers::pi);

            // Matched filter: a moving sum over one symbol.
            m_boxSum += locked.real() - m_box[m_boxPos];
            m_box[m_boxPos] = locked.real();
            m_boxPos = (m_boxPos + 1) % m_box.size();
            if (m_boxPos == 0) {
                // Sum afresh once a lap, so rounding never accumulates.
                m_boxSum = 0.0F;
                for (const float v : m_box) {
                    m_boxSum += v;
                }
            }
            const float y = m_boxSum / static_cast<float>(m_box.size());
            m_history[m_samples % kHistory] = y;
            ++m_samples;

            // Gardner timing: a symbol is due at m_nextStrobe; sample it
            // and the point halfway back, by linear interpolation.
            const auto at = [this](double t) {
                const double floorT = std::floor(t);
                const auto i = static_cast<uint64_t>(floorT);
                const auto frac = static_cast<float>(t - floorT);
                return m_history[i % kHistory] * (1.0F - frac) +
                       m_history[(i + 1) % kHistory] * frac;
            };
            if (static_cast<double>(m_samples) >= m_nextStrobe + 2.0) {
                const double t = m_nextStrobe;
                const float symbol = at(t);
                const float middle = at(t - m_samplesPerSymbol / 2.0);
                const double timingError =
                    std::clamp(static_cast<double>(middle * (m_lastSymbol - symbol)), -1.0, 1.0);
                m_periodTrim =
                    std::clamp(m_periodTrim + kTimingTrimGain * timingError, -0.02, 0.02);
                m_nextStrobe =
                    t + m_samplesPerSymbol * (1.0 + m_periodTrim + kTimingGain * timingError);
                m_lastSymbol = symbol;
                chip(symbol, out, count);
            }
        }
    }
    return std::min(count, out.size());
}

void Demodulator::chip(float value, std::span<Group> out, size_t& count) {
    // Each bit is a symbol pair (+s, −s). (previous − this)/2 is ±1 for a
    // true pair and often 0 across a bit boundary: the pairing whose
    // differences carry more energy is the right one.
    const float difference = (m_previousSymbol - value) * 0.5F;
    m_previousSymbol = value;
    const size_t parity = m_symbols & 1U;
    ++m_symbols;
    m_pairEnergy[parity] = m_pairEnergy[parity] * kPairMemory + std::fabs(difference);
    const size_t chosen = m_pairEnergy[0] >= m_pairEnergy[1] ? 0 : 1;
    if (parity != chosen || m_symbols < 2) {
        return;
    }
    const bool raw = difference >= 0.0F;
    const bool bit = raw != m_lastRawBit;  // differential decoding
    m_lastRawBit = raw;
    Group group;
    if (m_sync.push(bit, group)) {
        if (count < out.size()) {
            out[count] = group;
        }
        ++count;
    }
}

}  // namespace zarescope::rds
