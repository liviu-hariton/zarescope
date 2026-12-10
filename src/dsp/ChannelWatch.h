// SPDX-License-Identifier: GPL-3.0-or-later
//
// ChannelWatch: a list of channels watched at once, from one tuning, the
// way a scanner's "channel watch" works (docs/DECISIONS.md, 2026-12-11).
//
// The stick sees 2.4 MHz at once: the 16 PMR446 channels (200 kHz) or the
// 69 LPD433 channels (1.7 MHz) all fit. So nothing hops: every averaged FFT
// row the receiver already makes for the waterfall gives each channel's
// power (measureChannels), and the watch turns those levels into
//
//   on air      a channel is on air from `openDb` over its own noise floor
//               until it falls under `closeDb` (hysteresis, so a fading
//               signal doesn't flicker)
//   the floor   per channel: follows a quieter channel quickly and a louder
//               one slowly (much more slowly while it's on air, so a long
//               transmission isn't mistaken for noise)
//   current     the channel to play. It is kept while on air and for
//               `hang` after (the reply usually comes on the same channel);
//               then the strongest channel on air takes over. A held
//               channel is the only one played; a skipped one never is,
//               nor one that carries data
//   counts      transmissions (at least `minimum` long), airtime, last heard
//
// Pure logic with the time passed in, like BandSurvey: tested on synthetic
// signals, driven by MainWindow on the UI thread.

#pragma once

#include <chrono>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace zarescope::dsp {

struct WatchChannel {
    std::string label;  // "3", "16", or a frequency for a list from the scanner
    int64_t frequencyHz = 0;
    bool listenable = true;  // false: data (marine 70, DSC): measured, never played
};

struct WatchConfig {
    std::vector<WatchChannel> channels;
    double bandwidthHz = 12'500.0;  // channel width; power is summed over 80 % of it
    float openDb = 10.0F;           // over the floor: on air
    float closeDb = 6.0F;           // under this over the floor: off air
    std::chrono::milliseconds hang{2000};
    std::chrono::milliseconds minimum{250};  // shorter isn't counted
};

// A level for a channel the row doesn't cover.
inline constexpr float kNoLevel = -999.0F;

// Where to tune so every channel lies in the middle 80 % of the capture and
// the DC spike (the receiver's own artefact at the centre) falls clear of
// every channel: the middle of the list, else a gap between two channels,
// else just outside the list. std::nullopt if the list doesn't fit.
std::optional<int64_t> watchCentre(std::span<const WatchChannel> channels, double bandwidthHz,
                                   uint32_t sampleRateSps);

// The power in each channel (dB, relative) from one FFT-shifted row of
// dBFS bins (−fs/2 … +fs/2): the bins within 40 % of the width either side
// of the channel, summed. `levelsDb` must hold one value per channel.
void measureChannels(std::span<const float> dbfs, int64_t centreHz, uint32_t sampleRateSps,
                     std::span<const WatchChannel> channels, double bandwidthHz,
                     std::span<float> levelsDb);

class ChannelWatch {
public:
    using Clock = std::chrono::system_clock;

    struct Channel {
        float levelDb = kNoLevel;
        float floorDb = kNoLevel;
        bool onAir = false;
        bool skipped = false;
        Clock::time_point since;  // when it came on air (valid while onAir)
        std::optional<Clock::time_point> lastHeard;
        uint32_t transmissions = 0;
        Clock::duration airtime{};  // finished transmissions
        bool counted = false;       // the current transmission is counted
        float peakDb = 0.0F;        // the current transmission's peak over the floor
        [[nodiscard]] float aboveFloorDb() const { return levelDb - floorDb; }
    };

    // A transmission that ended, for the journal.
    struct Transmission {
        size_t channel = 0;
        Clock::time_point start;
        Clock::time_point end;
        float peakDb = 0.0F;  // over the floor
    };

    explicit ChannelWatch(WatchConfig config);

    // One row's levels (one per channel), measured at `when`.
    void update(std::span<const float> levelsDb, Clock::time_point when);

    // The channel being played, or last played: the VFO sits on it.
    [[nodiscard]] std::optional<size_t> current() const { return m_current; }
    // Whether the current channel is on air (the audio opens).
    [[nodiscard]] bool playing() const;

    // Listen to this channel only (nullopt: back to watching them all).
    void hold(std::optional<size_t> channel);
    [[nodiscard]] std::optional<size_t> held() const { return m_held; }
    // A skipped channel is still measured but never played.
    void setSkipped(size_t channel, bool skipped);

    [[nodiscard]] const WatchConfig& config() const { return m_config; }
    [[nodiscard]] const std::vector<Channel>& channels() const { return m_channels; }
    [[nodiscard]] size_t onAirCount() const;

    // The transmissions that ended since the last call.
    std::vector<Transmission> takeEnded();

private:
    void choose(Clock::time_point when);
    [[nodiscard]] bool playable(size_t channel) const;

    WatchConfig m_config;
    std::vector<Channel> m_channels;
    std::optional<size_t> m_current;
    std::optional<size_t> m_held;
    std::optional<Clock::time_point> m_last;  // the previous update
    std::vector<Transmission> m_ended;
};

}  // namespace zarescope::dsp
