// SPDX-License-Identifier: GPL-3.0-or-later
//
// BandSurvey: one wide spectrum built from many narrow ones, and the
// signals in it.
//
// The stick sees 2.4 MHz at a time. To look at, say, 400–470 MHz, the
// receiver hops: it tunes to a centre, measures one averaged spectrum there,
// moves on by `stepHz`, and starts again at the bottom when it reaches the
// top (a sweep). The method is the one rtl_power uses (librtlsdr's
// rtl_power.c): keep only the flat middle of each capture, because the
// stick's anti-alias filter rolls off towards the edges, and drop the few
// bins around the centre, where the RTL2832U's DC offset leaves a spike.
//
//   sweepCentres()  where to tune for one sweep. Every other sweep is shifted
//                   by half a step, so the bins lost around one sweep's
//                   centres are measured by the next.
//   addStep()       folds one hop's spectrum (dBFS, FFT-shifted, from
//                   SpectrumAnalyzer) into the wide picture.
//   signals()       groups the bins that stand out above the local noise
//                   floor into signals: where, how wide, how strong, when
//                   last heard and in how many hops.
//
// For each bin the survey keeps the latest value, the highest value seen
// (peak hold: bursts such as walkie-talkies and sensors are on air for a
// moment, so a single sweep often misses them) and the noise floor of the
// hop it came from (a low percentile of that hop's bins: robust as long as
// most of a 1.8 MHz slice is empty, which holds outside the FM band).
//
// Pure: no device, no UI, no threads. The UI thread owns one and feeds it.

#pragma once

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace zarescope::dsp {

struct SurveyConfig {
    int64_t startHz = 400'000'000;
    int64_t stopHz = 470'000'000;
    uint32_t sampleRateSps = 2'400'000;
    size_t fftSize = 1024;  // 2.34 kHz bins at 2.4 MS/s
    // The middle share of each capture that is kept (and the step between
    // hops, as a share of the sample rate).
    double usableFraction = 0.75;
    // Bins dropped either side of the centre (the DC spike).
    size_t dcBins = 2;
};

// The FFT size for a span: finer bins for a narrow range, coarser ones for a
// wide one, so a sweep stays a few hundred thousand bins at most.
size_t surveyFftSize(int64_t spanHz);

// The centres to tune to for one sweep of `config`; `shifted` moves them
// up by half a step.
std::vector<int64_t> sweepCentres(const SurveyConfig& config, bool shifted);

// How far apart the hops are.
double surveyStepHz(const SurveyConfig& config);

struct SurveySignal {
    int64_t centreHz = 0;  // the strongest bin; the middle, for one over 25 kHz wide
    int64_t lowHz = 0;
    int64_t highHz = 0;
    float peakDb = -200.0F;     // dBFS per bin, highest seen
    float aboveFloorDb = 0.0F;  // peak over the local noise floor
    float latestDb = -200.0F;   // the strongest bin's latest value
    bool activeNow = false;     // above the threshold in the latest sweep
    uint32_t hits = 0;          // hops in which it stood out
    std::chrono::system_clock::time_point lastHeard;
};

class BandSurvey {
public:
    using Clock = std::chrono::system_clock;

    explicit BandSurvey(const SurveyConfig& config);

    [[nodiscard]] const SurveyConfig& config() const { return m_config; }
    [[nodiscard]] double binHz() const { return m_binHz; }
    [[nodiscard]] size_t bins() const { return m_latest.size(); }
    // The frequency of bin `i`'s centre.
    [[nodiscard]] int64_t binFrequency(size_t i) const;

    // Folds one hop into the picture. `dbfs` is FFT-shifted (index 0 is
    // centre − rate/2), as SpectrumAnalyzer produces it. Hops with another
    // rate or FFT size than the config are ignored.
    void addStep(int64_t centreHz, uint32_t sampleRateSps, std::span<const float> dbfs,
                 Clock::time_point when);

    // Forgets everything measured (a new range, or Clear).
    void clear();

    // Per bin; a bin never measured holds kNoData.
    static constexpr float kNoData = -999.0F;
    [[nodiscard]] const std::vector<float>& latest() const { return m_latest; }
    [[nodiscard]] const std::vector<float>& peak() const { return m_peak; }
    [[nodiscard]] const std::vector<float>& floor() const { return m_floor; }

    // Hops folded in so far, and the share of bins measured at least once.
    [[nodiscard]] uint64_t steps() const { return m_steps; }
    [[nodiscard]] double coverage() const;

    // The bins whose peak stands at least `thresholdDb` over their floor,
    // grouped into signals (gaps up to `mergeHz` are bridged), strongest
    // first. `activeWindow`: a signal counts as active now when it stood out
    // within that long before `now`.
    [[nodiscard]] std::vector<SurveySignal> signals(float thresholdDb, double mergeHz,
                                                    Clock::time_point now,
                                                    Clock::duration activeWindow) const;

private:
    SurveyConfig m_config;
    double m_binHz = 0.0;
    int64_t m_firstBinHz = 0;  // centre of bin 0
    std::vector<float> m_latest;
    std::vector<float> m_peak;
    std::vector<float> m_floor;
    std::vector<uint32_t> m_hits;          // hops in which the bin stood out
    std::vector<Clock::time_point> m_hot;  // the last time it stood out
    std::vector<float> m_scratch;          // one hop's usable bins, for its percentile
    uint64_t m_steps = 0;
};

// The value below which `fraction` of `values` lie (values reordered).
float percentile(std::span<float> values, double fraction);

}  // namespace zarescope::dsp
