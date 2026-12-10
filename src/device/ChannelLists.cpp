// SPDX-License-Identifier: GPL-3.0-or-later

#include "device/ChannelLists.h"

#include "device/Presets.h"
#include "device/RtlSdrSource.h"

#include <nlohmann/json.hpp>

#include <fstream>
#include <set>
#include <sstream>

namespace zarescope::device {

std::optional<std::vector<ChannelList>> parseChannelLists(std::string_view text,
                                                          std::string& error) {
    nlohmann::json json;
    try {
        json = nlohmann::json::parse(text);
    } catch (const nlohmann::json::parse_error& e) {
        error = std::string("channel lists: not valid JSON: ") + e.what();
        return std::nullopt;
    }
    try {
        if (json.value("zarescopeChannels", 0) != 1) {
            error = "channel lists: unknown format version";
            return std::nullopt;
        }
        std::vector<ChannelList> lists;
        std::set<std::string> ids;
        for (const auto& entry : json.at("lists")) {
            ChannelList list;
            list.id = entry.at("id").get<std::string>();
            const auto fail = [&](const std::string& why) {
                error = "channel lists: \"" + list.id + "\" " + why;
                return std::nullopt;
            };
            if (list.id.empty() || !ids.insert(list.id).second) {
                return fail("needs a unique, non-empty id");
            }
            const auto mode = parseMode(entry.at("mode").get<std::string>());
            if (!mode || (*mode != dsp::DemodMode::Nfm && *mode != dsp::DemodMode::Am)) {
                return fail("must be nfm or am");
            }
            list.mode = *mode;
            list.bandwidthHz = entry.at("bandwidthHz").get<double>();
            if (list.bandwidthHz < dsp::minBandwidthHz(list.mode) ||
                list.bandwidthHz > dsp::maxBandwidthHz(list.mode)) {
                return fail("has a bandwidth out of range");
            }
            if (entry.contains("series")) {
                const auto& series = entry.at("series");
                const auto first = series.at("firstHz").get<int64_t>();
                const auto spacing = series.at("spacingHz").get<int64_t>();
                const auto count = series.at("count").get<int64_t>();
                const auto label = series.value("firstLabel", int64_t{1});
                if (spacing <= 0 || count <= 0 || count > static_cast<int64_t>(kMaxWatchChannels)) {
                    return fail("has an invalid series");
                }
                for (int64_t i = 0; i < count; ++i) {
                    list.channels.push_back({std::to_string(label + i), first + i * spacing, true});
                }
            } else {
                for (const auto& channel : entry.at("channels")) {
                    list.channels.push_back({channel.at("label").get<std::string>(),
                                             channel.at("frequencyHz").get<int64_t>(),
                                             channel.value("listen", true)});
                }
            }
            if (list.channels.empty() || list.channels.size() > kMaxWatchChannels) {
                return fail("needs 1 to 128 channels");
            }
            for (const dsp::WatchChannel& channel : list.channels) {
                if (channel.label.empty() || channel.frequencyHz < kMinFrequencyHz ||
                    channel.frequencyHz > kMaxFrequencyHz) {
                    return fail("has a channel without a label or out of range");
                }
            }
            lists.push_back(std::move(list));
        }
        return lists;
    } catch (const nlohmann::json::exception& e) {
        error = std::string("channel lists: ") + e.what();
        return std::nullopt;
    }
}

std::optional<std::vector<ChannelList>> loadChannelLists(const std::filesystem::path& path,
                                                         std::string& error) {
    std::ifstream in(path, std::ios::binary);
    if (!in) {
        error = "cannot open " + path.string();
        return std::nullopt;
    }
    std::ostringstream text;
    text << in.rdbuf();
    return parseChannelLists(text.str(), error);
}

}  // namespace zarescope::device
