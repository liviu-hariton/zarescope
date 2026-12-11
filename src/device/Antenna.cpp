// SPDX-License-Identifier: GPL-3.0-or-later

#include "device/Antenna.h"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <cmath>
#include <fstream>
#include <set>
#include <sstream>

namespace zarescope::device {

std::string_view polarisationKey(Polarisation polarisation) {
    switch (polarisation) {
    case Polarisation::Vertical: return "vertical";
    case Polarisation::Horizontal: return "horizontal";
    case Polarisation::Circular: return "circular";
    case Polarisation::Unknown: break;
    }
    return "unknown";
}

std::optional<Polarisation> parsePolarisation(std::string_view key) {
    for (const Polarisation p : {Polarisation::Vertical, Polarisation::Horizontal,
                                 Polarisation::Circular, Polarisation::Unknown}) {
        if (polarisationKey(p) == key) {
            return p;
        }
    }
    return std::nullopt;
}

std::optional<std::vector<AntennaType>> parseAntennaTypes(std::string_view text,
                                                          std::string& error) {
    nlohmann::json json;
    try {
        json = nlohmann::json::parse(text);
    } catch (const nlohmann::json::parse_error& e) {
        error = std::string("antenna types: not valid JSON: ") + e.what();
        return std::nullopt;
    }
    try {
        if (json.value("zarescopeAntennaTypes", 0) != 1) {
            error = "antenna types: unknown format version";
            return std::nullopt;
        }
        std::vector<AntennaType> types;
        std::set<std::string> ids;
        for (const auto& entry : json.at("types")) {
            AntennaType type;
            type.id = entry.at("id").get<std::string>();
            type.nameEn = entry.at("name").at("en").get<std::string>();
            type.nameRo = entry.at("name").at("ro").get<std::string>();
            type.noteEn = entry.at("note").at("en").get<std::string>();
            type.noteRo = entry.at("note").at("ro").get<std::string>();
            type.minHz = entry.value("minHz", int64_t{0});
            type.maxHz = entry.value("maxHz", int64_t{0});
            type.cutHz = entry.value("cutHz", int64_t{0});
            type.cutSpread = entry.value("cutSpread", 0.0);
            const auto polarisation =
                parsePolarisation(entry.at("polarisation").get<std::string>());
            type.dcShort = entry.at("dcShort").get<bool>();
            const bool rangeOk = type.isCut() ? type.cutSpread > 0.0 && type.cutSpread < 1.0
                                              : type.minHz > 0 && type.maxHz > type.minHz;
            if (type.id.empty() || !ids.insert(type.id).second || !polarisation || !rangeOk) {
                error = "antenna types: \"" + type.id +
                        "\" needs a unique id, a polarisation and a valid range";
                return std::nullopt;
            }
            type.polarisation = *polarisation;
            types.push_back(std::move(type));
        }
        if (!ids.contains(std::string(kOtherAntennaType))) {
            error = "antenna types: the \"other\" type is missing";
            return std::nullopt;
        }
        return types;
    } catch (const nlohmann::json::exception& e) {
        error = std::string("antenna types: ") + e.what();
        return std::nullopt;
    }
}

std::optional<std::vector<AntennaType>> loadAntennaTypes(const std::filesystem::path& path,
                                                         std::string& error) {
    std::ifstream in(path, std::ios::binary);
    if (!in) {
        error = "cannot open " + path.string();
        return std::nullopt;
    }
    std::ostringstream text;
    text << in.rdbuf();
    return parseAntennaTypes(text.str(), error);
}

const AntennaType* findAntennaType(std::span<const AntennaType> types, std::string_view id) {
    const auto it = std::ranges::find(types, id, &AntennaType::id);
    return it == types.end() ? nullptr : &*it;
}

void applyCut(Antenna& antenna, const AntennaType& type, int64_t cutHz) {
    antenna.cutHz = cutHz;
    const auto spread = static_cast<double>(cutHz) * type.cutSpread;
    antenna.minHz = static_cast<int64_t>(std::llround(static_cast<double>(cutHz) - spread));
    antenna.maxHz = static_cast<int64_t>(std::llround(static_cast<double>(cutHz) + spread));
}

Antenna makeAntenna(const AntennaType& type, std::string id, std::string name, int64_t cutHz) {
    Antenna antenna;
    antenna.id = std::move(id);
    antenna.name = std::move(name);
    antenna.type = type.id;
    antenna.polarisation = type.polarisation;
    antenna.dcShort = type.dcShort;
    if (type.isCut()) {
        applyCut(antenna, type, cutHz > 0 ? cutHz : type.cutHz);
    } else {
        antenna.minHz = type.minHz;
        antenna.maxHz = type.maxHz;
    }
    return antenna;
}

const Antenna* AntennaProfile::find(std::string_view id) const {
    const auto it = std::ranges::find(antennas, id, &Antenna::id);
    return it == antennas.end() ? nullptr : &*it;
}

const Antenna* AntennaProfile::connectedAntenna() const {
    return connected.empty() ? nullptr : find(connected);
}

std::string AntennaProfile::nextId() const {
    for (int n = 1;; ++n) {
        std::string id = "a" + std::to_string(n);
        if (find(id) == nullptr) {
            return id;
        }
    }
}

Fit fitFor(const Antenna& antenna, std::span<const std::string> types, int64_t frequencyHz) {
    if (antenna.type == kOtherAntennaType) {
        return Fit::Unknown;
    }
    if (!types.empty() && std::ranges::find(types, antenna.type) == types.end()) {
        return Fit::WrongType;
    }
    if (frequencyHz < antenna.minHz || frequencyHz > antenna.maxHz) {
        return Fit::OutOfRange;
    }
    return Fit::Suits;
}

AntennaAdvice adviseFor(const AntennaProfile& profile, std::span<const std::string> types,
                        int64_t frequencyHz) {
    AntennaAdvice advice;
    if (profile.empty() || types.empty()) {
        return advice;
    }
    advice.checked = true;
    advice.connected = profile.connectedAntenna();
    if (advice.connected != nullptr) {
        advice.fit = fitFor(*advice.connected, types, frequencyHz);
    }
    for (const Antenna& antenna : profile.antennas) {
        if (&antenna != advice.connected && fitFor(antenna, types, frequencyHz) == Fit::Suits) {
            advice.alternatives.push_back(&antenna);
        }
    }
    return advice;
}

bool biasTeeAllowed(const AntennaProfile& profile) {
    const Antenna* connected = profile.connectedAntenna();
    return connected == nullptr || !connected->dcShort;
}

std::optional<AntennaLabel> connectedLabel(const AntennaProfile& profile) {
    const Antenna* connected = profile.connectedAntenna();
    if (connected == nullptr) {
        return std::nullopt;
    }
    return AntennaLabel{.name = connected->name, .type = connected->type};
}

}  // namespace zarescope::device
