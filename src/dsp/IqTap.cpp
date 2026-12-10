// SPDX-License-Identifier: GPL-3.0-or-later

#include "dsp/IqTap.h"

#include "dsp/IqConvert.h"

#include <algorithm>
#include <cmath>

namespace zarescope::dsp {

namespace {

// Levelling (see IqTap.h): the noise floor's level in the output (complex
// RMS, dBFS), the percentile it is estimated from and its ratio to the mean
// power of complex Gaussian noise (−ln 0.8), how fast the estimate follows
// (per block of about 27 ms, in dB: down in about 0.1 s, up in about 10 s), and the
// gain's limits.
constexpr float kNoiseTargetDbfs = -22.0F;
constexpr double kFloorPercentile = 0.2;
constexpr float kPercentileToMean = 0.2231F;
constexpr float kFollowDown = 0.25F;
constexpr float kFollowUp = 0.003F;
constexpr float kMinGainDb = -12.0F;
constexpr float kMaxGainDb = 40.0F;
// The peak limit: no sample above this (dBFS), so strong sensors aren't
// clipped (which would cap the SNR rtl_433 measures); the limit drops at
// once and recovers in about 10 s, so a message keeps one gain throughout.
constexpr float kPeakCeilingDbfs = -3.0F;
constexpr float kPeakRelease = 0.003F;

}  // namespace

void IqTap::configure(uint32_t inputRateSps, size_t maxBlockBytes) {
    m_inputRate = std::max<uint32_t>(inputRateSps, 1);
    m_decimation = std::max<size_t>(
        1, static_cast<size_t>(std::lround(static_cast<double>(m_inputRate) / kTargetRateSps)));
    m_outputRate = static_cast<uint32_t>(m_inputRate / m_decimation);
    const double pass = kPassShare * m_outputRate;
    m_stages.clear();
    double rate = m_inputRate;
    for (const size_t factor : decimationStages(m_decimation)) {
        const double outRate = rate / static_cast<double>(factor);
        // Nothing that would fold into the slice may pass: the stopband
        // starts at outRate − pass.
        const double transition = std::max(outRate - 2.0 * pass, outRate * 0.1);
        const size_t taps = tapsForTransition(transition, rate);
        m_stages.emplace_back(designLowPass(pass + transition / 2.0, rate, taps), factor);
        rate = outRate;
    }
    const size_t samples = maxBlockBytes / 2;
    m_a.assign(samples + 1, Complex{});
    m_b.assign(samples + 1, Complex{});
    m_power.assign(samples / m_decimation + m_stages.size() + 1, 0.0F);
    m_floorKnown = false;
    m_limitKnown = false;
    m_gain = 1.0F;
    m_shifter = FrequencyShifter{};
    m_shifter.configure(m_offsetHz, m_inputRate);
}

void IqTap::setOffset(double offsetHz) {
    if (offsetHz == m_offsetHz) {
        return;
    }
    m_offsetHz = offsetHz;
    m_shifter.configure(offsetHz, m_inputRate);
}

size_t IqTap::maxOutputBytes(size_t iqBytes) const {
    return 2 * (iqBytes / 2 / std::max<size_t>(m_decimation, 1) + m_stages.size() + 1);
}

size_t IqTap::process(std::span<const uint8_t> iq, std::span<uint8_t> out) {
    const size_t samples = std::min(iq.size() / 2, m_a.size());
    if (samples == 0 || m_inputRate == 0) {
        return 0;
    }
    std::span<Complex> current(m_a.data(), samples);
    cu8ToComplex(iq.first(samples * 2), current);
    m_shifter.process(current);
    std::span<Complex> spare(m_b);
    for (auto& stage : m_stages) {
        const size_t count = stage.process(current, spare);
        const std::span<Complex> next = spare.first(count);
        spare = std::span<Complex>(current.data() == m_a.data() ? m_a : m_b);
        current = next;
    }
    const size_t count = std::min(current.size(), out.size() / 2);
    if (m_levelling && count > 0 && count <= m_power.size()) {
        float peak = 0.0F;
        for (size_t i = 0; i < count; ++i) {
            m_power[i] = std::norm(current[i]);
            peak = std::max(peak, m_power[i]);
        }
        const auto nth = m_power.begin() +
                         static_cast<std::ptrdiff_t>(static_cast<double>(count) * kFloorPercentile);
        std::nth_element(m_power.begin(), nth,
                         m_power.begin() + static_cast<std::ptrdiff_t>(count));
        // In dB, so a burst far above the floor moves it by a fraction of a
        // dB rather than by its own power.
        const float floorDb = 10.0F * std::log10(std::max(*nth / kPercentileToMean, 1e-12F));
        if (!m_floorKnown) {
            m_floorDb = floorDb;
            m_floorKnown = true;
        } else {
            m_floorDb += (floorDb < m_floorDb ? kFollowDown : kFollowUp) * (floorDb - m_floorDb);
        }
        // The most this block allows; the limit follows it down at once and
        // up slowly.
        const float allowedDb = kPeakCeilingDbfs - 10.0F * std::log10(std::max(peak, 1e-12F));
        if (!m_limitKnown || allowedDb < m_limitDb) {
            m_limitDb = allowedDb;
            m_limitKnown = true;
        } else {
            m_limitDb += kPeakRelease * (allowedDb - m_limitDb);
        }
        const float wantedDb = std::min(kNoiseTargetDbfs - m_floorDb, m_limitDb);
        m_gain = std::pow(10.0F, std::clamp(wantedDb, kMinGainDb, kMaxGainDb) / 20.0F);
    }
    const float gain = m_levelling ? m_gain : 1.0F;
    for (size_t i = 0; i < count; ++i) {
        out[2 * i] = floatToCu8(gain * current[i].real());
        out[2 * i + 1] = floatToCu8(gain * current[i].imag());
    }
    return 2 * count;
}

float IqTap::gainDb() const { return m_levelling ? 20.0F * std::log10(m_gain) : 0.0F; }

}  // namespace zarescope::dsp
