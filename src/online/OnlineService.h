// SPDX-License-Identifier: GPL-3.0-or-later
//
// OnlineService: asks the free online services (OnlineData.h) on worker
// threads, one per service, so the UI thread never waits on the network and a
// slow service (SatNOGS can take 30 s to answer) never holds up another. It
// keeps the latest answers for the UI to read.
//
// Each service has its own switch (Settings › Online services):
//
//   Space weather   on by default; sends nothing about the user. At most
//                   every 30 minutes; the answer is cached on disk
//                   (online_cache/space_weather.json) and shown with its age
//                   when offline.
//   Catalog check   on by default; sends nothing about the user (only the
//                   catalog's NORAD ids). At most once a day; cached
//                   (online_cache/satnogs.json).
//   Sky check       off by default: it sends the station's location, rounded
//                   to 0.1°. Only while the Aircraft tab is on screen, at most
//                   every 5 minutes (adsb.lol allows 500 requests a day
//                   without a key), or when the user asks (at most every
//                   30 s). Not cached: it is about now.
//   Routes          off by default: it sends the callsigns and positions of
//                   the aircraft on screen (received ones, and the sky
//                   check's), over plain HTTP as adsb.im asks. One batch at
//                   most every 30 s, only for callsigns not asked about in the
//                   last hour (at most 50 a batch). Kept in memory only.
//
// A request that fails is tried again 15 minutes later, silently; the error
// stays in the snapshot for the UI. Every request carries the app's
// identifiable User-Agent and nothing else about the user (net::httpGet).
//
// The workers take the download (and the routes' POST) as functions, so the tests give it a fake
// one and no network is needed.

#pragma once

#include "decoders/adsb/Cpr.h"
#include "online/OnlineData.h"

#include <array>
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <map>
#include <mutex>
#include <optional>
#include <string>
#include <thread>
#include <vector>

namespace zarescope::online {

struct OnlineSwitches {
    bool spaceWeather = true;
    bool catalogCheck = true;
    bool skyCheck = false;
    bool routes = false;
    bool operator==(const OnlineSwitches&) const = default;
};

struct SpaceWeatherState {
    std::optional<SpaceWeather> weather;
    std::optional<Clock::time_point> fetched;  // when the shown answer arrived
    std::string error;                         // the last attempt's, if it failed
    bool fetching = false;
};

struct SkyState {
    std::optional<std::vector<NearbyAircraft>> aircraft;
    std::optional<Clock::time_point> fetched;
    int radiusNm = 0;
    std::string error;
    bool checking = false;
};

struct CatalogState {
    std::map<uint32_t, std::vector<Transmitter>> transmitters;  // by NORAD id
    std::optional<Clock::time_point> fetched;
    std::string error;
    bool fetching = false;
};

struct RoutesState {
    // By callsign (trimmed). A callsign adsb.im doesn't know is here too,
    // with no airports.
    std::map<std::string, Route> byCallsign;
    std::string error;  // the last batch's, if it failed
    bool fetching = false;
};

struct OnlineSnapshot {
    OnlineSwitches switches;
    SpaceWeatherState spaceWeather;
    SkyState sky;
    CatalogState catalog;
    RoutesState routes;
};

// Whether a periodic request is due: never sooner than `retry` after the
// last attempt; otherwise when there is no answer yet or the last one is
// `every` old. A clock set back by more than `retry` counts as due.
bool requestDue(std::optional<Clock::time_point> lastSuccess,
                std::optional<Clock::time_point> lastAttempt, Clock::duration every,
                Clock::duration retry, Clock::time_point now);

class OnlineService {
public:
    static constexpr auto kSpaceWeatherEvery = std::chrono::minutes(30);
    static constexpr auto kCatalogEvery = std::chrono::hours(24);
    static constexpr auto kSkyEvery = std::chrono::minutes(5);
    static constexpr auto kSkyMinGap = std::chrono::seconds(30);
    static constexpr auto kRetryAfter = std::chrono::minutes(15);
    static constexpr auto kRoutesMinGap = std::chrono::seconds(30);
    static constexpr auto kRouteKeep = std::chrono::hours(1);
    static constexpr size_t kRoutesPerBatch = 50;
    static constexpr int kSkyRadiusNm = 100;  // about 185 km
    static constexpr size_t kMaxAnswerBytes = size_t{2} * 1024 * 1024;

    // Downloads `url`: the body, or std::nullopt with `error`. Blocking.
    using Fetch =
        std::function<std::optional<std::string>(const std::string& url, std::string& error)>;
    // Sends `body` (JSON) to `url`: the answer, or std::nullopt with `error`.
    using Post = std::function<std::optional<std::string>(
        const std::string& url, const std::string& body, std::string& error)>;
    struct Options {
        std::filesystem::path cacheDir;  // created on the first write
        std::vector<uint32_t> noradIds;  // the satellite catalog's
        OnlineSwitches switches;
        // The first request waits this long after start-up (the window
        // opens first).
        std::chrono::milliseconds startDelay = std::chrono::seconds(5);
        Fetch fetch;  // required
        Post post;    // for the routes; without it they are never asked
    };

    explicit OnlineService(Options options);
    ~OnlineService();
    OnlineService(const OnlineService&) = delete;
    OnlineService& operator=(const OnlineService&) = delete;
    OnlineService(OnlineService&&) = delete;
    OnlineService& operator=(OnlineService&&) = delete;

    // UI thread; return at once. Cheap enough to call every frame.
    void setSwitches(const OnlineSwitches& switches);
    void setStation(std::optional<adsb::LatLon> station);
    // Whether the sky check's answer is on screen (the Aircraft tab).
    void setSkyWanted(bool wanted);
    void checkSkyNow();
    // The aircraft whose routes are wanted (those on screen). Their callsigns
    // not asked about lately go in the next batch. Cheap; call every frame.
    void setRouteQueries(std::vector<RouteQuery> queries);

    [[nodiscard]] OnlineSnapshot snapshot() const;
    // Blocks until the worker has nothing left to do right now. For tests.
    void waitIdle();

private:
    enum Feed : uint8_t { kSpaceWeatherFeed, kCatalogFeed, kSkyFeed, kRoutesFeed, kFeedCount };

    void run(Feed feed);
    // Whether `feed` has a request to make now (called with the lock held).
    bool due(Feed feed, bool warm) const;
    void poke();
    void loadCache();
    void fetchSpaceWeather(std::unique_lock<std::mutex>& lock);
    void fetchCatalog(std::unique_lock<std::mutex>& lock);
    void fetchSky(std::unique_lock<std::mutex>& lock);
    void fetchRoutes(std::unique_lock<std::mutex>& lock);
    // The queries whose callsign hasn't been asked about within kRouteKeep.
    std::vector<RouteQuery> routesToAsk(Clock::time_point now) const;

    const Options m_options;

    mutable std::mutex m_mutex;  // guards everything below
    std::condition_variable m_wake;
    std::condition_variable m_idle;
    OnlineSnapshot m_snapshot;
    std::optional<adsb::LatLon> m_station;
    bool m_skyWanted = false;
    bool m_skyRequested = false;
    std::optional<Clock::time_point> m_spaceWeatherAttempt;
    std::optional<Clock::time_point> m_catalogAttempt;
    std::optional<Clock::time_point> m_skyAttempt;
    std::vector<RouteQuery> m_routeQueries;
    std::map<std::string, Clock::time_point> m_routeAsked;  // by callsign
    std::optional<Clock::time_point> m_routesAttempt;
    bool m_routesFailed = false;
    // Per feed: something changed (look again now); between two sleeps.
    std::array<bool, kFeedCount> m_poked{true, true, true, true};
    std::array<bool, kFeedCount> m_busy{true, true, true, true};
    bool m_quit = false;
    std::array<std::thread, kFeedCount> m_workers;
};

// The cache files (docs/FORMATS.md): the raw answers plus when they arrived.
struct CachedAnswers {
    Clock::time_point fetched;
    std::map<std::string, std::string> bodies;  // by name ("scales", "59051", …)
};
std::optional<CachedAnswers> readCachedAnswers(const std::filesystem::path& file,
                                               std::string& error);
bool writeCachedAnswers(const std::filesystem::path& file, const CachedAnswers& answers,
                        std::string& error);

}  // namespace zarescope::online
