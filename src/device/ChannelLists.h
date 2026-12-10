// SPDX-License-Identifier: GPL-3.0-or-later
//
// ChannelLists: the channel lists the Scanner's channel watch offers, read
// from resources/channels.json (format: docs/FORMATS.md). Each list fits
// in one tuning of the stick, so all its channels are watched at once
// (dsp::ChannelWatch).
//
// A list is either a series (first frequency, spacing, count: PMR446,
// LPD433) or explicit channels with their own labels (marine VHF, where
// channel 70 is digital selective calling: listed, never played). Its name
// is UI text and comes from the string table by id.

#pragma once

#include "dsp/AudioDemodulator.h"
#include "dsp/ChannelWatch.h"

#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace zarescope::device {

struct ChannelList {
    std::string id;
    dsp::DemodMode mode = dsp::DemodMode::Nfm;
    double bandwidthHz = 12'500.0;
    std::vector<dsp::WatchChannel> channels;
};

// At most this many channels in a list (69 LPD433 channels fit).
inline constexpr size_t kMaxWatchChannels = 128;

// Parses the lists' text. Returns std::nullopt and fills `error` on a
// malformed file or list.
std::optional<std::vector<ChannelList>> parseChannelLists(std::string_view json,
                                                          std::string& error);
std::optional<std::vector<ChannelList>> loadChannelLists(const std::filesystem::path& path,
                                                         std::string& error);

}  // namespace zarescope::device
