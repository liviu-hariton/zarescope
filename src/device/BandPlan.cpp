// SPDX-License-Identifier: GPL-3.0-or-later

#include "device/BandPlan.h"

#include "device/Presets.h"

#include <nlohmann/json.hpp>

#include <fstream>
#include <set>
#include <sstream>

namespace zarescope::device {

std::optional<BandKind> parseBandKind(std::string_view text) {
    if (text == "voice") {
        return BandKind::Voice;
    }
    if (text == "broadcast") {
        return BandKind::Broadcast;
    }
    if (text == "data") {
        return BandKind::Data;
    }
    if (text == "digital") {
        return BandKind::Digital;
    }
    if (text == "encrypted") {
        return BandKind::Encrypted;
    }
    return std::nullopt;
}

const Band* BandPlan::find(int64_t frequencyHz) const {
    const Band* best = nullptr;
    for (const Band& band : m_bands) {
        if (frequencyHz < band.startHz || frequencyHz > band.stopHz) {
            continue;
        }
        if (best == nullptr || band.stopHz - band.startHz < best->stopHz - best->startHz) {
            best = &band;
        }
    }
    return best;
}

std::optional<BandPlan> parseBandPlan(std::string_view text, std::string& error) {
    nlohmann::json json;
    try {
        json = nlohmann::json::parse(text);
    } catch (const nlohmann::json::parse_error& e) {
        error = std::string("band plan: not valid JSON: ") + e.what();
        return std::nullopt;
    }
    try {
        if (json.value("zarescopeBandPlan", 0) != 1) {
            error = "band plan: unknown format version";
            return std::nullopt;
        }
        std::vector<Band> bands;
        std::set<std::string> ids;
        for (const auto& entry : json.at("bands")) {
            Band band;
            band.id = entry.at("id").get<std::string>();
            band.startHz = entry.at("startHz").get<int64_t>();
            band.stopHz = entry.at("stopHz").get<int64_t>();
            const auto kind = parseBandKind(entry.at("kind").get<std::string>());
            const auto mode = parseMode(entry.value("mode", std::string("off")));
            if (!kind || !mode) {
                error = "band plan: \"" + band.id + "\" has an unknown kind or mode";
                return std::nullopt;
            }
            band.kind = *kind;
            band.mode = *mode;
            if (band.id.empty() || !ids.insert(band.id).second) {
                error = "band plan: ids must be unique and non-empty (\"" + band.id + "\")";
                return std::nullopt;
            }
            if (band.startHz <= 0 || band.stopHz <= band.startHz) {
                error = "band plan: \"" + band.id + "\" has an invalid range";
                return std::nullopt;
            }
            bands.push_back(std::move(band));
        }
        return BandPlan(std::move(bands));
    } catch (const nlohmann::json::exception& e) {
        error = std::string("band plan: ") + e.what();
        return std::nullopt;
    }
}

std::optional<BandPlan> loadBandPlan(const std::filesystem::path& path, std::string& error) {
    std::ifstream in(path, std::ios::binary);
    if (!in) {
        error = "cannot open " + path.string();
        return std::nullopt;
    }
    std::ostringstream text;
    text << in.rdbuf();
    return parseBandPlan(text.str(), error);
}

}  // namespace zarescope::device
