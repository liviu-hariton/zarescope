// SPDX-License-Identifier: GPL-3.0-or-later
//
// The online services, without a network: the parsers on saved answers
// (tests/data/online; the adsb.lol one is made up around a neutral point),
// the request timing, the cache files, and the worker with a fake download.

#include "online/OnlineService.h"

#include <doctest/doctest.h>

#include <atomic>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <sstream>
#include <vector>

using namespace zarescope::online;
using namespace std::chrono_literals;

namespace {

std::string readData(const char* name) {
    std::ifstream in(std::filesystem::path(ZARESCOPE_TEST_DATA_DIR) / "online" / name,
                     std::ios::binary);
    std::ostringstream text;
    text << in.rdbuf();
    return text.str();
}

std::filesystem::path scratchDir(const char* name) {
    auto dir = std::filesystem::temp_directory_path() / "zarescope-tests" / name;
    std::filesystem::remove_all(dir);
    return dir;
}

// A fake download: answers by URL prefix, and records what was asked.
struct FakeNet {
    std::mutex mutex;
    std::vector<std::string> asked;
    std::atomic<bool> fail{false};

    OnlineService::Fetch fetch() {
        return [this](const std::string& url, std::string& error) -> std::optional<std::string> {
            {
                const std::scoped_lock lock(mutex);
                asked.push_back(url);
            }
            if (fail) {
                error = "Couldn't resolve host name";
                return std::nullopt;
            }
            if (url.find("noaa-scales") != std::string::npos) {
                return readData("swpc_scales.json");
            }
            if (url.find("planetary-k-index") != std::string::npos) {
                return readData("swpc_kp.json");
            }
            if (url.find("db.satnogs.org") != std::string::npos) {
                return readData("satnogs_59051.json");
            }
            if (url.find("api.adsb.lol") != std::string::npos) {
                return readData("adsblol_point.json");
            }
            error = "unexpected URL";
            return std::nullopt;
        };
    }
    size_t count(std::string_view part) {
        const std::scoped_lock lock(mutex);
        return static_cast<size_t>(std::count_if(asked.begin(), asked.end(), [&](const auto& url) {
            return url.find(part) != std::string::npos;
        }));
    }
};

}  // namespace

TEST_CASE("online: space weather parses the SWPC answers") {
    std::string error;
    const auto weather =
        parseSpaceWeather(readData("swpc_scales.json"), readData("swpc_kp.json"), error);
    INFO(error);
    REQUIRE(weather);
    CHECK(weather->radioBlackout == 0);
    CHECK(weather->radiation == 0);
    CHECK(weather->geomagnetic == 0);
    CHECK(weather->kp == doctest::Approx(2.0));
    CHECK(weather->kpTime == *parseIsoUtc("2026-12-10T15:00:00"));
    CHECK_FALSE(spaceWeatherDisturbed(*weather));

    // A storm: G2 now and Kp 6.
    const auto storm = parseSpaceWeather(
        R"({"0":{"R":{"Scale":"1"},"S":{"Scale":null},"G":{"Scale":"2"}}})",
        R"([{"time_tag":"2026-12-10T12:00:00","Kp":6.33,"a_running":80,"station_count":8}])",
        error);
    REQUIRE(storm);
    CHECK(storm->radioBlackout == 1);
    CHECK(storm->radiation == 0);
    CHECK(storm->geomagnetic == 2);
    CHECK(spaceWeatherDisturbed(*storm));

    CHECK_FALSE(parseSpaceWeather("{}", "[]", error));
    CHECK_FALSE(parseSpaceWeather("not json", "[]", error));
    CHECK_FALSE(parseSpaceWeather(R"({"0":{}})", "[]", error));
}

TEST_CASE("online: ISO times, with or without the zone") {
    const auto plain = parseIsoUtc("2026-12-10T15:00:00");
    REQUIRE(plain);
    CHECK(parseIsoUtc("2026-12-10T15:00:00Z") == plain);
    CHECK(parseIsoUtc("2026-12-10T15:00:00.000Z") == plain);
    CHECK_FALSE(parseIsoUtc("2026-12-10"));
    CHECK_FALSE(parseIsoUtc("2026-13-10T15:00:00"));
    CHECK_FALSE(parseIsoUtc("2026-12-10T15:00:00+02:00"));
}

TEST_CASE("online: sky check parses adsb.lol and leaves out non-ICAO tracks") {
    std::string error;
    const auto aircraft = parseNearbyAircraft(readData("adsblol_point.json"), error);
    INFO(error);
    REQUIRE(aircraft);
    REQUIRE(aircraft->size() == 3);  // the "~" TIS-B track is not an aircraft address
    const NearbyAircraft& first = (*aircraft)[0];
    CHECK(first.icao == 0x3c6586);
    CHECK(first.callsign == "DLH4AB");
    CHECK(first.registration == "D-AIBA");
    CHECK(first.type == "A319");
    REQUIRE(first.position);
    CHECK(first.position->latDeg == doctest::Approx(50.112));
    CHECK(first.altitudeFt == 34000);
    CHECK_FALSE(first.onGround);
    CHECK((*aircraft)[1].onGround);
    CHECK_FALSE((*aircraft)[1].altitudeFt);
    CHECK_FALSE((*aircraft)[2].position);  // Mode S only: no position

    CHECK(parseNearbyAircraft(R"({"ac":[]})", error)->empty());
    CHECK_FALSE(parseNearbyAircraft(R"({"msg":"No error"})", error));
}

TEST_CASE("online: the station is rounded before it is sent") {
    CHECK(roundForPrivacy(50.0333) == doctest::Approx(50.0));
    CHECK(roundForPrivacy(-0.04) == doctest::Approx(0.0));
    CHECK(roundForPrivacy(8.5706) == doctest::Approx(8.6));
    CHECK(nearbyAircraftUrl(50.0, 8.6, 100) == "https://api.adsb.lol/v2/point/50.0/8.6/100");
    CHECK(nearbyAircraftUrl(-33.9, 151.2, 999) == "https://api.adsb.lol/v2/point/-33.9/151.2/250");
}

TEST_CASE("online: SatNOGS transmitters and the catalog comparison") {
    std::string error;
    const auto transmitters = parseTransmitters(readData("satnogs_59051.json"), error);
    INFO(error);
    REQUIRE(transmitters);
    CHECK(transmitters->size() == 10);
    CHECK(transmittersUrl(59051) ==
          "https://db.satnogs.org/api/transmitters/?satellite__norad_cat_id=59051&format=json");

    // The catalog's 137.9 MHz is listed; SatNOGS also lists 137.1 and
    // 137.9125 MHz in the band. L-band and HRPT are far away: not "others".
    const DownlinkCheck check = checkDownlink(137'900'000, *transmitters);
    CHECK(check.listed);
    CHECK(check.othersHz == std::vector<int64_t>{137'100'000, 137'912'500});

    const DownlinkCheck missing = checkDownlink(137'500'000, *transmitters);
    CHECK_FALSE(missing.listed);

    // Dead or inactive transmitters don't count.
    const std::vector<Transmitter> dead{{.description = "x",
                                         .downlinkHz = 137'900'000,
                                         .mode = "LRPT",
                                         .baud = 72000,
                                         .alive = false,
                                         .status = "active"},
                                        {.description = "y",
                                         .downlinkHz = 137'900'000,
                                         .mode = "LRPT",
                                         .baud = 72000,
                                         .alive = true,
                                         .status = "inactive"}};
    CHECK_FALSE(checkDownlink(137'900'000, dead).listed);

    CHECK_FALSE(parseTransmitters("{}", error));
}

TEST_CASE("online: request timing") {
    const auto now = Clock::now();
    CHECK(requestDue(std::nullopt, std::nullopt, 30min, 15min, now));
    CHECK_FALSE(requestDue(now - 10min, std::nullopt, 30min, 15min, now));
    CHECK(requestDue(now - 31min, std::nullopt, 30min, 15min, now));
    // A failure 5 minutes ago: not yet; 16 minutes ago: again.
    CHECK_FALSE(requestDue(std::nullopt, now - 5min, 30min, 15min, now));
    CHECK(requestDue(std::nullopt, now - 16min, 30min, 15min, now));
    // A clock set back by a day.
    CHECK(requestDue(now + 24h, std::nullopt, 30min, 15min, now));
}

TEST_CASE("online: cache files round-trip") {
    const auto dir = scratchDir("online-cache");
    const auto file = dir / "x.json";
    const auto when = std::chrono::floor<std::chrono::milliseconds>(Clock::now());
    std::string error;
    REQUIRE(writeCachedAnswers(
        file, CachedAnswers{.fetched = when, .bodies = {{"a", "{\"k\":1}"}, {"b", "[]"}}}, error));
    const auto back = readCachedAnswers(file, error);
    REQUIRE(back);
    CHECK(back->fetched == when);
    CHECK(back->bodies.at("a") == "{\"k\":1}");
    CHECK(back->bodies.at("b") == "[]");
    CHECK_FALSE(readCachedAnswers(dir / "missing.json", error));
}

TEST_CASE("online: the worker fetches what is switched on, and caches it") {
    const auto dir = scratchDir("online-worker");
    FakeNet net;
    {
        OnlineService service(OnlineService::Options{.cacheDir = dir,
                                                     .noradIds = {59051},
                                                     .switches = {},
                                                     .startDelay = 0ms,
                                                     .fetch = net.fetch()});
        service.waitIdle();
        const OnlineSnapshot snap = service.snapshot();
        REQUIRE(snap.spaceWeather.weather);
        CHECK(snap.spaceWeather.weather->kp == doctest::Approx(2.0));
        CHECK(snap.catalog.transmitters.at(59051).size() == 10);
        // Off by default: the sky check never asked, even with a station.
        service.setStation(zarescope::adsb::LatLon{.latDeg = 50.03, .lonDeg = 8.57});
        service.setSkyWanted(true);
        service.waitIdle();
        CHECK(net.count("adsb.lol") == 0);
        CHECK_FALSE(service.snapshot().sky.aircraft);
    }
    CHECK(net.count("noaa-scales") == 1);
    CHECK(net.count("satnogs") == 1);
    CHECK(std::filesystem::exists(dir / "space_weather.json"));
    CHECK(std::filesystem::exists(dir / "satnogs.json"));

    // Started again within the half hour: the cache is used, nothing asked.
    FakeNet offline;
    offline.fail = true;
    OnlineService again(OnlineService::Options{.cacheDir = dir,
                                               .noradIds = {59051},
                                               .switches = {},
                                               .startDelay = 0ms,
                                               .fetch = offline.fetch()});
    again.waitIdle();
    CHECK(offline.count("") == 0);
    CHECK(again.snapshot().spaceWeather.weather);
    CHECK(again.snapshot().catalog.transmitters.contains(59051));
}

TEST_CASE("online: the sky check sends the rounded station, only when wanted") {
    FakeNet net;
    OnlineService service(OnlineService::Options{
        .cacheDir = scratchDir("online-sky"),
        .noradIds = {},
        .switches = {.spaceWeather = false, .catalogCheck = false, .skyCheck = true},
        .startDelay = 0ms,
        .fetch = net.fetch()});
    service.waitIdle();
    CHECK(net.count("") == 0);  // no station yet

    service.setStation(zarescope::adsb::LatLon{.latDeg = 50.0333, .lonDeg = 8.5706});
    service.waitIdle();
    CHECK(net.count("") == 0);  // not on screen yet

    service.setSkyWanted(true);
    service.waitIdle();
    REQUIRE(net.count("adsb.lol") == 1);
    CHECK(net.asked.back() == "https://api.adsb.lol/v2/point/50.0/8.6/100");
    const auto sky = service.snapshot().sky;
    REQUIRE(sky.aircraft);
    CHECK(sky.aircraft->size() == 3);
    CHECK(sky.radiusNm == 100);

    // Asked again at once: too soon (30 s), nothing sent.
    service.checkSkyNow();
    service.waitIdle();
    CHECK(net.count("adsb.lol") == 1);

    // Switched off: the answer is forgotten.
    service.setSwitches({.spaceWeather = false, .catalogCheck = false, .skyCheck = false});
    service.waitIdle();
    CHECK_FALSE(service.snapshot().sky.aircraft);
}

TEST_CASE("online: failures are kept as errors and the cached answer stays") {
    FakeNet net;
    net.fail = true;
    OnlineService service(OnlineService::Options{.cacheDir = scratchDir("online-fail"),
                                                 .noradIds = {59051},
                                                 .switches = {},
                                                 .startDelay = 0ms,
                                                 .fetch = net.fetch()});
    service.waitIdle();
    const auto snap = service.snapshot();
    CHECK_FALSE(snap.spaceWeather.weather);
    CHECK(snap.spaceWeather.error == "Couldn't resolve host name");
    CHECK_FALSE(snap.catalog.error.empty());
    // Not retried right away.
    const size_t asked = net.count("");
    service.setSkyWanted(true);
    service.waitIdle();
    CHECK(net.count("") == asked);
}
