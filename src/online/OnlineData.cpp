// SPDX-License-Identifier: GPL-3.0-or-later

#include "online/OnlineData.h"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <charconv>
#include <cmath>
#include <cstdio>
#include <set>

namespace zarescope::online {

namespace {

using nlohmann::json;

constexpr int64_t kSameFrequencyHz = 5'000;
constexpr int64_t kSameBandHz = 1'000'000;

std::optional<int> digits(std::string_view text, size_t at, size_t count) {
    if (at + count > text.size()) {
        return std::nullopt;
    }
    int value = 0;
    const auto* first = text.data() + at;
    const auto [end, ec] = std::from_chars(first, first + count, value);
    if (ec != std::errc{} || end != first + count) {
        return std::nullopt;
    }
    return value;
}

// A scale level: SWPC writes it as a string ("0"), sometimes null.
int scaleLevel(const json& entry, const char* key) {
    const auto it = entry.find(key);
    if (it == entry.end() || !it->is_object()) {
        return 0;
    }
    const auto scale = it->find("Scale");
    if (scale == it->end()) {
        return 0;
    }
    int level = 0;
    if (scale->is_string()) {
        const std::string text = scale->get<std::string>();
        std::from_chars(text.data(), text.data() + text.size(), level);
    } else if (scale->is_number_integer()) {
        level = scale->get<int>();
    }
    return std::clamp(level, 0, 5);
}

std::string trimmed(std::string text) {
    while (!text.empty() && text.back() == ' ') {
        text.pop_back();
    }
    return text;
}

}  // namespace

std::optional<Clock::time_point> parseIsoUtc(std::string_view text) {
    // YYYY-MM-DDTHH:MM:SS, then optionally .fraction and/or Z.
    if (text.size() < 19 || text[4] != '-' || text[7] != '-' ||
        (text[10] != 'T' && text[10] != ' ') || text[13] != ':' || text[16] != ':') {
        return std::nullopt;
    }
    std::string_view rest = text.substr(19);
    if (!rest.empty() && rest.back() == 'Z') {
        rest.remove_suffix(1);
    }
    if (!rest.empty()) {
        if (rest.front() != '.' || rest.size() < 2 ||
            !std::all_of(rest.begin() + 1, rest.end(),
                         [](char c) { return c >= '0' && c <= '9'; })) {
            return std::nullopt;
        }
    }
    const auto y = digits(text, 0, 4);
    const auto mo = digits(text, 5, 2);
    const auto d = digits(text, 8, 2);
    const auto h = digits(text, 11, 2);
    const auto mi = digits(text, 14, 2);
    const auto s = digits(text, 17, 2);
    if (!y || !mo || !d || !h || !mi || !s || *h > 23 || *mi > 59 || *s > 60) {
        return std::nullopt;
    }
    const std::chrono::year_month_day date{std::chrono::year{*y},
                                           std::chrono::month{static_cast<unsigned>(*mo)},
                                           std::chrono::day{static_cast<unsigned>(*d)}};
    if (!date.ok()) {
        return std::nullopt;
    }
    return std::chrono::sys_days{date} + std::chrono::hours{*h} + std::chrono::minutes{*mi} +
           std::chrono::seconds{*s};
}

std::optional<SpaceWeather> parseSpaceWeather(std::string_view scalesJson, std::string_view kpJson,
                                              std::string& error) {
    try {
        const json scales = json::parse(scalesJson);
        const json kp = json::parse(kpJson);
        const auto now = scales.find("0");
        if (!scales.is_object() || now == scales.end() || !now->is_object()) {
            error = "space weather: the scales answer has no current entry";
            return std::nullopt;
        }
        SpaceWeather weather;
        weather.radioBlackout = scaleLevel(*now, "R");
        weather.radiation = scaleLevel(*now, "S");
        weather.geomagnetic = scaleLevel(*now, "G");

        // The newest Kp entry that parses.
        if (!kp.is_array() || kp.empty()) {
            error = "space weather: the Kp answer is empty";
            return std::nullopt;
        }
        for (auto it = kp.rbegin(); it != kp.rend(); ++it) {
            if (!it->is_object() || !it->contains("Kp") || !it->contains("time_tag") ||
                !(*it)["Kp"].is_number() || !(*it)["time_tag"].is_string()) {
                continue;
            }
            const auto when = parseIsoUtc((*it)["time_tag"].get<std::string>());
            const double value = (*it)["Kp"].get<double>();
            if (!when || !std::isfinite(value)) {
                continue;
            }
            weather.kp = std::clamp(value, 0.0, 9.0);
            weather.kpTime = *when;
            return weather;
        }
        error = "space weather: no usable Kp entry";
        return std::nullopt;
    } catch (const json::exception& e) {
        error = std::string("space weather: ") + e.what();
        return std::nullopt;
    }
}

bool spaceWeatherDisturbed(const SpaceWeather& weather) {
    return weather.radioBlackout >= 1 || weather.radiation >= 1 || weather.geomagnetic >= 1 ||
           weather.kp >= 5.0;
}

std::optional<std::vector<NearbyAircraft>> parseNearbyAircraft(std::string_view text,
                                                               std::string& error) {
    try {
        const json answer = json::parse(text);
        const auto list = answer.find("ac");
        if (!answer.is_object() || list == answer.end() || !list->is_array()) {
            error = "sky check: the answer has no aircraft list";
            return std::nullopt;
        }
        std::vector<NearbyAircraft> aircraft;
        for (const json& entry : *list) {
            if (!entry.is_object() || !entry.contains("hex") || !entry["hex"].is_string()) {
                continue;
            }
            const std::string hex = entry["hex"].get<std::string>();
            uint32_t icao = 0;
            const auto [end, ec] = std::from_chars(hex.data(), hex.data() + hex.size(), icao, 16);
            if (hex.size() != 6 || ec != std::errc{} || end != hex.data() + hex.size()) {
                continue;  // "~…": not a real ICAO address
            }
            NearbyAircraft plane;
            plane.icao = icao;
            if (entry.contains("flight") && entry["flight"].is_string()) {
                plane.callsign = trimmed(entry["flight"].get<std::string>());
            }
            if (entry.contains("r") && entry["r"].is_string()) {
                plane.registration = entry["r"].get<std::string>();
            }
            if (entry.contains("t") && entry["t"].is_string()) {
                plane.type = entry["t"].get<std::string>();
            }
            if (entry.contains("lat") && entry.contains("lon") && entry["lat"].is_number() &&
                entry["lon"].is_number()) {
                plane.position = adsb::LatLon{.latDeg = entry["lat"].get<double>(),
                                              .lonDeg = entry["lon"].get<double>()};
            }
            if (const auto alt = entry.find("alt_baro"); alt != entry.end()) {
                if (alt->is_number()) {
                    plane.altitudeFt = alt->get<int>();
                } else if (alt->is_string() && alt->get<std::string>() == "ground") {
                    plane.onGround = true;
                }
            }
            aircraft.push_back(std::move(plane));
        }
        return aircraft;
    } catch (const json::exception& e) {
        error = std::string("sky check: ") + e.what();
        return std::nullopt;
    }
}

double roundForPrivacy(double degrees) { return std::round(degrees * 10.0) / 10.0; }

std::string nearbyAircraftUrl(double latDeg, double lonDeg, int radiusNm) {
    char url[128];
    std::snprintf(url, sizeof url, "https://api.adsb.lol/v2/point/%.1f/%.1f/%d", latDeg, lonDeg,
                  std::clamp(radiusNm, 1, 250));
    return url;
}

std::string routesetBody(const std::vector<RouteQuery>& queries) {
    json planes = json::array();
    for (const RouteQuery& query : queries) {
        planes.push_back({{"callsign", query.callsign},
                          {"lat", query.position.latDeg},
                          {"lng", query.position.lonDeg}});
    }
    return json{{"planes", planes}}.dump();
}

std::optional<std::vector<Route>> parseRoutes(std::string_view text, std::string& error) {
    try {
        const json answer = json::parse(text);
        if (!answer.is_array()) {
            error = "routes: the answer is not a list";
            return std::nullopt;
        }
        std::vector<Route> routes;
        for (const json& entry : answer) {
            if (!entry.is_object() || !entry.contains("callsign") ||
                !entry["callsign"].is_string()) {
                continue;
            }
            Route route;
            route.callsign = trimmed(entry["callsign"].get<std::string>());
            if (const auto airports = entry.find("_airports");
                airports != entry.end() && airports->is_array()) {
                for (const json& item : *airports) {
                    if (!item.is_object()) {
                        continue;
                    }
                    Airport airport;
                    auto text = [&](const char* key) {
                        const auto it = item.find(key);
                        return it != item.end() && it->is_string() ? it->get<std::string>()
                                                                   : std::string{};
                    };
                    airport.iata = text("iata");
                    airport.icao = text("icao");
                    airport.location = text("location");
                    if (!airport.iata.empty() || !airport.icao.empty()) {
                        route.airports.push_back(std::move(airport));
                    }
                }
            }
            if (const auto plausible = entry.find("plausible"); plausible != entry.end()) {
                if (plausible->is_boolean()) {
                    route.plausible = plausible->get<bool>();
                } else if (plausible->is_number_integer()) {
                    route.plausible = plausible->get<int>() != 0;
                }
            }
            routes.push_back(std::move(route));
        }
        return routes;
    } catch (const json::exception& e) {
        error = std::string("routes: ") + e.what();
        return std::nullopt;
    }
}

std::string routeCodes(const Route& route) {
    std::string text;
    for (const Airport& airport : route.airports) {
        text += (text.empty() ? "" : " → ") + (airport.iata.empty() ? airport.icao : airport.iata);
    }
    return text;
}

std::string routePlaces(const Route& route) {
    std::string text;
    for (const Airport& airport : route.airports) {
        const std::string& name = airport.location.empty() ? airport.icao : airport.location;
        text += (text.empty() ? "" : " → ") + name;
    }
    return text;
}

std::optional<std::vector<Transmitter>> parseTransmitters(std::string_view text,
                                                          std::string& error) {
    try {
        const json answer = json::parse(text);
        if (!answer.is_array()) {
            error = "SatNOGS: the answer is not a list";
            return std::nullopt;
        }
        std::vector<Transmitter> transmitters;
        for (const json& entry : answer) {
            if (!entry.is_object() || !entry.contains("downlink_low") ||
                !entry["downlink_low"].is_number_integer()) {
                continue;  // uplink-only or unknown downlink
            }
            Transmitter transmitter;
            transmitter.downlinkHz = entry["downlink_low"].get<int64_t>();
            transmitter.description = entry.value("description", std::string{});
            if (entry.contains("mode") && entry["mode"].is_string()) {
                transmitter.mode = entry["mode"].get<std::string>();
            }
            if (entry.contains("baud") && entry["baud"].is_number()) {
                transmitter.baud = entry["baud"].get<double>();
            }
            transmitter.alive = entry.contains("alive") && entry["alive"].is_boolean() &&
                                entry["alive"].get<bool>();
            if (entry.contains("status") && entry["status"].is_string()) {
                transmitter.status = entry["status"].get<std::string>();
            }
            transmitters.push_back(std::move(transmitter));
        }
        return transmitters;
    } catch (const json::exception& e) {
        error = std::string("SatNOGS: ") + e.what();
        return std::nullopt;
    }
}

std::string transmittersUrl(uint32_t noradId) {
    return "https://db.satnogs.org/api/transmitters/?satellite__norad_cat_id=" +
           std::to_string(noradId) + "&format=json";
}

DownlinkCheck checkDownlink(int64_t catalogHz, const std::vector<Transmitter>& transmitters) {
    DownlinkCheck check;
    check.catalogHz = catalogHz;
    std::set<int64_t> others;
    for (const Transmitter& transmitter : transmitters) {
        if (!transmitter.alive || transmitter.status != "active") {
            continue;
        }
        const int64_t offset = std::llabs(transmitter.downlinkHz - catalogHz);
        if (offset <= kSameFrequencyHz) {
            check.listed = true;
        } else if (offset <= kSameBandHz) {
            others.insert(transmitter.downlinkHz);
        }
    }
    check.othersHz.assign(others.begin(), others.end());
    return check;
}

}  // namespace zarescope::online
