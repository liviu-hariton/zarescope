// SPDX-License-Identifier: GPL-3.0-or-later

#include "dsp/ChannelWatch.h"

#include <algorithm>
#include <cmath>

namespace zarescope::dsp {

namespace {

// Share of the capture each side of the centre that is flat enough to
// measure in (the analyser and the stick's filters roll off at the edges).
constexpr double kUsableHalf = 0.4;
// Room kept between the DC spike and a channel's edge.
constexpr double kDcGuardHz = 3'000.0;
// Share of the channel width the power is summed over: the signal, not the
// neighbours' skirts.
constexpr double kMeasuredShare = 0.8;
// The floor's time constants: down to a quieter level fast; up slowly, and
// much more slowly while the channel is on air.
constexpr double kFloorDownSeconds = 0.15;
constexpr double kFloorUpSeconds = 4.0;
constexpr double kFloorUpOnAirSeconds = 120.0;

bool fits(std::span<const WatchChannel> channels, double bandwidthHz, double rate, double centre) {
    const double usable = rate * kUsableHalf;
    const double clearance = bandwidthHz / 2.0 + kDcGuardHz;
    return std::ranges::all_of(channels, [&](const WatchChannel& channel) {
        const double distance = std::abs(static_cast<double>(channel.frequencyHz) - centre);
        return distance + bandwidthHz / 2.0 <= usable && distance >= clearance;
    });
}

}  // namespace

std::optional<int64_t> watchCentre(std::span<const WatchChannel> channels, double bandwidthHz,
                                   uint32_t sampleRateSps) {
    if (channels.empty() || sampleRateSps == 0 || bandwidthHz <= 0.0) {
        return std::nullopt;
    }
    std::vector<int64_t> sorted;
    sorted.reserve(channels.size());
    for (const WatchChannel& channel : channels) {
        sorted.push_back(channel.frequencyHz);
    }
    std::ranges::sort(sorted);
    const auto rate = static_cast<double>(sampleRateSps);
    const double middle =
        (static_cast<double>(sorted.front()) + static_cast<double>(sorted.back())) / 2.0;
    std::vector<double> candidates{middle};
    // Gaps between neighbours, nearest the middle first.
    std::vector<double> gaps;
    for (size_t i = 1; i < sorted.size(); ++i) {
        gaps.push_back((static_cast<double>(sorted[i - 1]) + static_cast<double>(sorted[i])) / 2.0);
    }
    std::ranges::sort(
        gaps, [middle](double a, double b) { return std::abs(a - middle) < std::abs(b - middle); });
    candidates.insert(candidates.end(), gaps.begin(), gaps.end());
    // Just outside the list: below it, then above it.
    const double outside = bandwidthHz / 2.0 + kDcGuardHz + 1'000.0;
    candidates.push_back(static_cast<double>(sorted.front()) - outside);
    candidates.push_back(static_cast<double>(sorted.back()) + outside);
    for (const double centre : candidates) {
        const double rounded = std::round(centre);
        if (fits(channels, bandwidthHz, rate, rounded)) {
            return static_cast<int64_t>(rounded);
        }
    }
    return std::nullopt;
}

void measureChannels(std::span<const float> dbfs, int64_t centreHz, uint32_t sampleRateSps,
                     std::span<const WatchChannel> channels, double bandwidthHz,
                     std::span<float> levelsDb) {
    const size_t bins = dbfs.size();
    const size_t count = std::min(channels.size(), levelsDb.size());
    if (bins == 0 || sampleRateSps == 0) {
        std::fill_n(levelsDb.begin(), count, kNoLevel);
        return;
    }
    const auto rate = static_cast<double>(sampleRateSps);
    const double binHz = rate / static_cast<double>(bins);
    // Bin i is at centre + (i − bins/2) · binHz.
    const double half = bandwidthHz * kMeasuredShare / 2.0;
    const auto binOf = [&](double offsetHz) {
        return offsetHz / binHz + static_cast<double>(bins) / 2.0;
    };
    for (size_t c = 0; c < count; ++c) {
        const double offset = static_cast<double>(channels[c].frequencyHz - centreHz);
        if (std::abs(offset) + half > rate / 2.0) {
            levelsDb[c] = kNoLevel;
            continue;
        }
        auto first = static_cast<int64_t>(std::ceil(binOf(offset - half)));
        auto last = static_cast<int64_t>(std::floor(binOf(offset + half)));
        if (first > last) {
            first = last = static_cast<int64_t>(std::lround(binOf(offset)));
        }
        first = std::max<int64_t>(first, 0);
        last = std::min<int64_t>(last, static_cast<int64_t>(bins) - 1);
        double power = 0.0;
        for (int64_t i = first; i <= last; ++i) {
            power += std::pow(10.0, static_cast<double>(dbfs[static_cast<size_t>(i)]) / 10.0);
        }
        levelsDb[c] = power > 0.0 ? static_cast<float>(10.0 * std::log10(power)) : kNoLevel;
    }
}

ChannelWatch::ChannelWatch(WatchConfig config)
    : m_config(std::move(config)), m_channels(m_config.channels.size()) {}

bool ChannelWatch::playable(size_t channel) const {
    return channel < m_channels.size() && m_config.channels[channel].listenable &&
           !m_channels[channel].skipped;
}

bool ChannelWatch::playing() const {
    return m_current && playable(*m_current) && m_channels[*m_current].onAir;
}

size_t ChannelWatch::onAirCount() const {
    return static_cast<size_t>(std::ranges::count_if(m_channels, &Channel::onAir));
}

void ChannelWatch::hold(std::optional<size_t> channel) {
    if (channel && !playable(*channel)) {
        return;
    }
    m_held = channel;
    if (channel) {
        m_current = channel;
    }
}

void ChannelWatch::setSkipped(size_t channel, bool skipped) {
    if (channel >= m_channels.size()) {
        return;
    }
    m_channels[channel].skipped = skipped;
    if (skipped && m_held == channel) {
        m_held.reset();
    }
}

std::vector<ChannelWatch::Transmission> ChannelWatch::takeEnded() {
    std::vector<Transmission> ended;
    ended.swap(m_ended);
    return ended;
}

void ChannelWatch::update(std::span<const float> levelsDb, Clock::time_point when) {
    const size_t count = std::min(levelsDb.size(), m_channels.size());
    // The first row: every floor starts at the lower quartile of the levels,
    // so a channel already on air isn't taken for the noise.
    float initialFloor = kNoLevel;
    if (std::ranges::any_of(m_channels, [](const Channel& c) { return c.floorDb == kNoLevel; })) {
        std::vector<float> valid;
        for (size_t c = 0; c < count; ++c) {
            if (levelsDb[c] != kNoLevel) {
                valid.push_back(levelsDb[c]);
            }
        }
        if (!valid.empty()) {
            const auto quartile = valid.begin() + static_cast<std::ptrdiff_t>(valid.size() / 4);
            std::ranges::nth_element(valid, quartile);
            initialFloor = *quartile;
        }
    }
    const double dt =
        m_last ? std::clamp(std::chrono::duration<double>(when - *m_last).count(), 0.0, 1.0) : 0.0;
    for (size_t c = 0; c < count; ++c) {
        Channel& channel = m_channels[c];
        const float level = levelsDb[c];
        if (level == kNoLevel) {
            continue;
        }
        channel.levelDb = level;
        if (channel.floorDb == kNoLevel) {
            channel.floorDb = initialFloor != kNoLevel ? initialFloor : level;
        }
        const float above = level - channel.floorDb;
        if (!channel.onAir && above >= m_config.openDb) {
            channel.onAir = true;
            channel.since = when;
            channel.counted = false;
            channel.peakDb = above;
        } else if (channel.onAir && above < m_config.closeDb) {
            channel.onAir = false;
            if (channel.counted) {
                channel.airtime += when - channel.since;
                channel.lastHeard = when;
                m_ended.push_back({c, channel.since, when, channel.peakDb});
            }
        }
        if (channel.onAir) {
            channel.peakDb = std::max(channel.peakDb, above);
            if (!channel.counted && when - channel.since >= m_config.minimum) {
                channel.counted = true;
                ++channel.transmissions;
            }
            if (channel.counted) {
                channel.lastHeard = when;
            }
        }
        const double tau = level < channel.floorDb ? kFloorDownSeconds
                           : channel.onAir         ? kFloorUpOnAirSeconds
                                                   : kFloorUpSeconds;
        const auto alpha = static_cast<float>(1.0 - std::exp(-dt / tau));
        channel.floorDb += alpha * (level - channel.floorDb);
    }
    choose(when);
    m_last = when;
}

void ChannelWatch::choose(Clock::time_point when) {
    if (m_held) {
        m_current = m_held;
        return;
    }
    if (m_current && playable(*m_current)) {
        const Channel& channel = m_channels[*m_current];
        const bool hanging = channel.lastHeard && when - *channel.lastHeard < m_config.hang;
        if (channel.onAir || hanging) {
            return;
        }
    }
    std::optional<size_t> best;
    for (size_t c = 0; c < m_channels.size(); ++c) {
        if (!m_channels[c].onAir || !playable(c)) {
            continue;
        }
        if (!best || m_channels[c].aboveFloorDb() > m_channels[*best].aboveFloorDb()) {
            best = c;
        }
    }
    if (best) {
        m_current = best;
    }
}

}  // namespace zarescope::dsp
