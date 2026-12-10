// SPDX-License-Identifier: GPL-3.0-or-later

#include "dsp/BandSurvey.h"

#include <algorithm>
#include <cmath>

namespace zarescope::dsp {

namespace {

// A bin "stands out" in a hop when it is this far over the hop's floor. With
// 64 FFT frames averaged per hop the noise in a bin varies by well under
// 1 dB, so 8 dB is clearly a signal.
constexpr float kHotDb = 8.0F;
// Wider than this, a signal's centre is the middle of its run of bins
// rather than its strongest bin.
constexpr int64_t kWideSignalHz = 25'000;
// The floor of a hop: this share of its usable bins lie below it.
constexpr double kFloorPercentile = 0.2;

}  // namespace

float percentile(std::span<float> values, double fraction) {
    if (values.empty()) {
        return BandSurvey::kNoData;
    }
    const auto k = static_cast<size_t>(std::clamp(fraction, 0.0, 1.0) *
                                       static_cast<double>(values.size() - 1));
    std::nth_element(values.begin(), values.begin() + static_cast<std::ptrdiff_t>(k), values.end());
    return values[k];
}

size_t surveyFftSize(int64_t spanHz) {
    // ~2.3 kHz bins up to 100 MHz of span (the 12.5 kHz channels of
    // walkie-talkies are five bins), coarser beyond.
    if (spanHz <= 100'000'000) {
        return 1024;
    }
    if (spanHz <= 400'000'000) {
        return 512;
    }
    return 256;
}

double surveyStepHz(const SurveyConfig& config) {
    return config.usableFraction * static_cast<double>(config.sampleRateSps);
}

std::vector<int64_t> sweepCentres(const SurveyConfig& config, bool shifted) {
    std::vector<int64_t> centres;
    const double step = surveyStepHz(config);
    if (step <= 0.0 || config.stopHz <= config.startHz) {
        return centres;
    }
    double centre = static_cast<double>(config.startHz) + step / 2.0;
    if (shifted) {
        // Half a step earlier, so the shifted sweep still covers the start.
        centre -= step / 2.0;
    }
    // Cover up to stopHz: the last hop's usable part reaches past it.
    while (centre - step / 2.0 < static_cast<double>(config.stopHz)) {
        centres.push_back(static_cast<int64_t>(std::llround(centre)));
        centre += step;
    }
    return centres;
}

BandSurvey::BandSurvey(const SurveyConfig& config) : m_config(config) {
    m_binHz = static_cast<double>(config.sampleRateSps) / static_cast<double>(config.fftSize);
    m_firstBinHz = config.startHz + static_cast<int64_t>(std::llround(m_binHz / 2.0));
    const double span = static_cast<double>(std::max<int64_t>(config.stopHz - config.startHz, 0));
    const auto count = static_cast<size_t>(std::ceil(span / m_binHz));
    m_latest.assign(count, kNoData);
    m_peak.assign(count, kNoData);
    m_floor.assign(count, kNoData);
    m_hits.assign(count, 0);
    m_hot.assign(count, Clock::time_point{});
    m_scratch.reserve(config.fftSize);
}

int64_t BandSurvey::binFrequency(size_t i) const {
    return m_firstBinHz + static_cast<int64_t>(std::llround(static_cast<double>(i) * m_binHz));
}

void BandSurvey::clear() {
    std::fill(m_latest.begin(), m_latest.end(), kNoData);
    std::fill(m_peak.begin(), m_peak.end(), kNoData);
    std::fill(m_floor.begin(), m_floor.end(), kNoData);
    std::fill(m_hits.begin(), m_hits.end(), 0U);
    std::fill(m_hot.begin(), m_hot.end(), Clock::time_point{});
    m_steps = 0;
}

void BandSurvey::addStep(int64_t centreHz, uint32_t sampleRateSps, std::span<const float> dbfs,
                         Clock::time_point when) {
    const size_t n = m_config.fftSize;
    if (sampleRateSps != m_config.sampleRateSps || dbfs.size() != n || m_latest.empty()) {
        return;
    }
    const auto half = static_cast<std::ptrdiff_t>(n / 2);
    const auto keep =
        static_cast<std::ptrdiff_t>(m_config.usableFraction * static_cast<double>(n) / 2.0);
    const auto dc = static_cast<std::ptrdiff_t>(m_config.dcBins);
    auto usable = [&](std::ptrdiff_t k) {
        const std::ptrdiff_t fromCentre = std::abs(k - half);
        return fromCentre <= keep && fromCentre > dc;
    };

    // The hop's floor: a low percentile of its usable bins.
    m_scratch.clear();
    for (std::ptrdiff_t k = 0; k < static_cast<std::ptrdiff_t>(n); ++k) {
        if (usable(k)) {
            m_scratch.push_back(dbfs[static_cast<size_t>(k)]);
        }
    }
    const float hopFloor = percentile(m_scratch, kFloorPercentile);

    for (std::ptrdiff_t k = 0; k < static_cast<std::ptrdiff_t>(n); ++k) {
        if (!usable(k)) {
            continue;
        }
        const double frequency =
            static_cast<double>(centreHz) + static_cast<double>(k - half) * m_binHz;
        const double index = std::round((frequency - static_cast<double>(m_firstBinHz)) / m_binHz);
        if (index < 0.0 || index >= static_cast<double>(m_latest.size())) {
            continue;
        }
        const auto i = static_cast<size_t>(index);
        const float value = dbfs[static_cast<size_t>(k)];
        m_latest[i] = value;
        m_peak[i] = std::max(m_peak[i], value);
        m_floor[i] = hopFloor;
        if (value - hopFloor >= kHotDb) {
            ++m_hits[i];
            m_hot[i] = when;
        }
    }
    ++m_steps;
}

double BandSurvey::coverage() const {
    if (m_latest.empty()) {
        return 0.0;
    }
    const auto measured =
        std::count_if(m_latest.begin(), m_latest.end(), [](float v) { return v != kNoData; });
    return static_cast<double>(measured) / static_cast<double>(m_latest.size());
}

std::vector<SurveySignal> BandSurvey::signals(float thresholdDb, double mergeHz,
                                              Clock::time_point now,
                                              Clock::duration activeWindow) const {
    std::vector<SurveySignal> found;
    const auto mergeBins = static_cast<size_t>(std::max(0.0, std::round(mergeHz / m_binHz)));
    const auto standsOut = [&](size_t i) {
        return m_peak[i] != kNoData && m_floor[i] != kNoData &&
               m_peak[i] - m_floor[i] >= thresholdDb;
    };

    size_t i = 0;
    const size_t count = m_peak.size();
    while (i < count) {
        if (!standsOut(i)) {
            ++i;
            continue;
        }
        // A group: candidate bins with gaps of at most mergeBins between them.
        size_t first = i;
        size_t last = i;
        size_t gap = 0;
        for (size_t j = i + 1; j < count; ++j) {
            if (standsOut(j)) {
                last = j;
                gap = 0;
            } else if (++gap > mergeBins) {
                break;
            }
        }
        SurveySignal signal;
        size_t strongest = first;
        for (size_t j = first; j <= last; ++j) {
            if (!standsOut(j)) {
                continue;
            }
            if (m_peak[j] > m_peak[strongest]) {
                strongest = j;
            }
            signal.hits = std::max(signal.hits, m_hits[j]);
            signal.lastHeard = std::max(signal.lastHeard, m_hot[j]);
        }
        const auto halfBin = static_cast<int64_t>(std::llround(m_binHz / 2.0));
        signal.lowHz = binFrequency(first) - halfBin;
        signal.highHz = binFrequency(last) + halfBin;
        // A wide signal (broadcast FM) peaks anywhere across its deviation:
        // its carrier is nearer the middle of what it occupies.
        signal.centreHz = signal.highHz - signal.lowHz > kWideSignalHz
                              ? (signal.lowHz + signal.highHz) / 2
                              : binFrequency(strongest);
        signal.peakDb = m_peak[strongest];
        signal.aboveFloorDb = m_peak[strongest] - m_floor[strongest];
        signal.latestDb = m_latest[strongest];
        signal.activeNow = signal.hits > 0 && now - signal.lastHeard <= activeWindow;
        found.push_back(signal);
        i = last + 1;
    }
    std::sort(found.begin(), found.end(), [](const SurveySignal& a, const SurveySignal& b) {
        return a.aboveFloorDb > b.aboveFloorDb;
    });
    return found;
}

}  // namespace zarescope::dsp
