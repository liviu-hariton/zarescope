// SPDX-License-Identifier: GPL-3.0-or-later
//
// OnlineData: the answers of the free online services Zarescope can ask,
// parsed into plain structs. Pure functions, no network: the tests feed them
// saved answers (tests/data/online), and OnlineService does the fetching.
//
//   Space weather  NOAA Space Weather Prediction Center (US government data)
//                  https://services.swpc.noaa.gov/products/noaa-scales.json
//                    current R (radio blackout), S (solar radiation) and G
//                    (geomagnetic storm) levels, key "0"
//                  https://services.swpc.noaa.gov/products/noaa-planetary-k-index.json
//                    planetary Kp every 3 hours, the newest last
//   Sky check      adsb.lol, community ADS-B network, data under ODbL 1.0
//                  https://api.adsb.lol/v2/point/<lat>/<lon>/<radius NM>
//                    aircraft the network sees around a point (max 250 NM);
//                    500 requests a day per IP without a key
//   Routes         adsb.im (non-commercial use; the operator asks for plain
//                  HTTP, a User-Agent with a contact, and batches at least 30 s
//                  apart). Terms not published: docs/DECISIONS.md, 2026-12-10.
//                  http://adsb.im/api/0/routeset  POST {"planes":[{"callsign",
//                    "lat","lng"}]} → one entry per callsign
//   Catalog check  SatNOGS DB (Libre Space Foundation), data under CC BY-SA 4.0
//                  https://db.satnogs.org/api/transmitters/?satellite__norad_cat_id=<id>&format=json
//
// docs/DECISIONS.md, 2026-12-10, has why these and what each sends.

#pragma once

#include "decoders/adsb/Cpr.h"

#include <chrono>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace zarescope::online {

using Clock = std::chrono::system_clock;

// --- Space weather -------------------------------------------------------------

struct SpaceWeather {
    // NOAA space weather scales, 0 (none) to 5 (extreme), as observed now.
    int radioBlackout = 0;  // R: HF fades on the sunlit side of the Earth
    int radiation = 0;      // S: solar radiation storm
    int geomagnetic = 0;    // G: geomagnetic storm (aurora, HF disturbed)
    // The newest planetary Kp (0–9, in thirds) and the 3-hour slot it is for.
    double kp = 0.0;
    Clock::time_point kpTime;
};

// Both files' text → the current state. `error` says what was wrong.
std::optional<SpaceWeather> parseSpaceWeather(std::string_view scalesJson, std::string_view kpJson,
                                              std::string& error);

// Worth a warning: any scale at 1 or above, or Kp 5 or above (a G1 storm).
bool spaceWeatherDisturbed(const SpaceWeather& weather);

// "2026-12-10T15:00:00" (SWPC writes UTC without a zone) or with a trailing
// "Z" or fraction → the time. Exactly that shape; anything else is rejected.
std::optional<Clock::time_point> parseIsoUtc(std::string_view text);

// --- Sky check ------------------------------------------------------------------

struct NearbyAircraft {
    uint32_t icao = 0;
    std::string callsign;      // trimmed; may be empty
    std::string registration;  // "D-AIBA", from the network's aircraft database
    std::string type;          // ICAO type designator, "A319"
    std::optional<adsb::LatLon> position;
    std::optional<int> altitudeFt;  // barometric; nullopt on the ground or unknown
    bool onGround = false;
};

// The /v2/point answer → its aircraft. Entries without a real ICAO address
// (TIS-B tracks, "~" prefix) are left out.
std::optional<std::vector<NearbyAircraft>> parseNearbyAircraft(std::string_view json,
                                                               std::string& error);

// The station's coordinate as sent: rounded to 0.1° (about 11 km of
// latitude), so the request doesn't pinpoint the station.
double roundForPrivacy(double degrees);

// The request for aircraft within `radiusNm` of the (already rounded) point.
std::string nearbyAircraftUrl(double latDeg, double lonDeg, int radiusNm);

// --- Routes -----------------------------------------------------------------------

inline constexpr std::string_view kRoutesUrl = "http://adsb.im/api/0/routeset";

struct RouteQuery {
    std::string callsign;   // trimmed, as decoded
    adsb::LatLon position;  // where the aircraft is: tells reused callsigns apart
};

struct Airport {
    std::string iata;      // "OTP"
    std::string icao;      // "LROP"
    std::string location;  // "Bucharest"
};

struct Route {
    std::string callsign;
    std::vector<Airport> airports;  // in order; empty when unknown
    // adsb.im's judgement of whether the route fits where the aircraft is.
    // nullopt when it gave none.
    std::optional<bool> plausible;
};

// The request body for these aircraft.
std::string routesetBody(const std::vector<RouteQuery>& queries);
// The answer → one route per callsign it knew about (unknown ones come back
// with no airports).
std::optional<std::vector<Route>> parseRoutes(std::string_view json, std::string& error);
// "OTP → IST" (IATA codes, ICAO where there is no IATA); "" when unknown.
std::string routeCodes(const Route& route);
// "Bucharest → Istanbul".
std::string routePlaces(const Route& route);

// --- Catalog check ----------------------------------------------------------------

struct Transmitter {
    std::string description;
    int64_t downlinkHz = 0;
    std::string mode;  // "LRPT", "FSK", …
    double baud = 0.0;
    bool alive = false;
    std::string status;  // "active", "inactive", "invalid"
};

std::optional<std::vector<Transmitter>> parseTransmitters(std::string_view json,
                                                          std::string& error);

std::string transmittersUrl(uint32_t noradId);

// How one catalog downlink compares with SatNOGS: whether an alive, active
// transmitter is listed on it (within 5 kHz), and the other frequencies
// SatNOGS lists in the same band (within 1 MHz), lowest first.
struct DownlinkCheck {
    int64_t catalogHz = 0;
    bool listed = false;
    std::vector<int64_t> othersHz;
};
DownlinkCheck checkDownlink(int64_t catalogHz, const std::vector<Transmitter>& transmitters);

}  // namespace zarescope::online
