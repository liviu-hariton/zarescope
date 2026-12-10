// SPDX-License-Identifier: GPL-3.0-or-later

#include "online/OnlineService.h"

#include "device/IqMetadata.h"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <fstream>
#include <sstream>

namespace zarescope::online {

namespace {

constexpr int kCacheFormat = 1;
constexpr auto kSpaceWeatherFile = "space_weather.json";
constexpr auto kCatalogFile = "satnogs.json";
constexpr auto kScalesUrl = "https://services.swpc.noaa.gov/products/noaa-scales.json";
constexpr auto kKpUrl = "https://services.swpc.noaa.gov/products/noaa-planetary-k-index.json";
// The worker looks again at least this often, for the periodic requests.
constexpr auto kTick = std::chrono::seconds(20);

}  // namespace

bool requestDue(std::optional<Clock::time_point> lastSuccess,
                std::optional<Clock::time_point> lastAttempt, Clock::duration every,
                Clock::duration retry, Clock::time_point now) {
    if (lastAttempt && now >= *lastAttempt && now - *lastAttempt < retry) {
        return false;
    }
    if (!lastSuccess) {
        return true;
    }
    if (*lastSuccess - now > retry) {
        return true;  // the clock went back
    }
    return now - *lastSuccess >= every;
}

std::optional<CachedAnswers> readCachedAnswers(const std::filesystem::path& file,
                                               std::string& error) {
    std::ifstream in(file, std::ios::binary);
    if (!in) {
        error = "no cache";
        return std::nullopt;
    }
    std::ostringstream text;
    text << in.rdbuf();
    try {
        const nlohmann::json json = nlohmann::json::parse(text.str());
        if (json.value("zarescopeOnlineCache", 0) != kCacheFormat) {
            error = "unknown cache format";
            return std::nullopt;
        }
        const auto fetched = device::parseUtcTimestamp(json.at("fetchedUtc").get<std::string>());
        if (!fetched) {
            error = "bad fetchedUtc";
            return std::nullopt;
        }
        CachedAnswers answers;
        answers.fetched = *fetched;
        for (const auto& [name, body] : json.at("bodies").items()) {
            answers.bodies[name] = body.get<std::string>();
        }
        return answers;
    } catch (const nlohmann::json::exception& e) {
        error = e.what();
        return std::nullopt;
    }
}

bool writeCachedAnswers(const std::filesystem::path& file, const CachedAnswers& answers,
                        std::string& error) {
    nlohmann::ordered_json json;
    json["zarescopeOnlineCache"] = kCacheFormat;
    json["fetchedUtc"] = device::formatUtcTimestamp(answers.fetched);
    json["bodies"] = nlohmann::ordered_json::object();
    for (const auto& [name, body] : answers.bodies) {
        json["bodies"][name] = body;
    }
    std::error_code ec;
    std::filesystem::create_directories(file.parent_path(), ec);
    // Written next to the file, then renamed over it: never half a file.
    std::filesystem::path temporary = file;
    temporary += ".tmp";
    {
        std::ofstream out(temporary, std::ios::binary | std::ios::trunc);
        out << json.dump(1);
        if (!out) {
            error = "cannot write " + temporary.string();
            return false;
        }
    }
    std::filesystem::rename(temporary, file, ec);
    if (ec) {
        error = ec.message();
        return false;
    }
    return true;
}

OnlineService::OnlineService(Options options) : m_options(std::move(options)) {
    m_snapshot.switches = m_options.switches;
    m_snapshot.sky.radiusNm = kSkyRadiusNm;
    loadCache();
    for (int feed = 0; feed < kFeedCount; ++feed) {
        m_workers[static_cast<size_t>(feed)] =
            std::thread([this, feed] { run(static_cast<Feed>(feed)); });
    }
}

OnlineService::~OnlineService() {
    {
        const std::scoped_lock lock(m_mutex);
        m_quit = true;
    }
    m_wake.notify_all();
    for (std::thread& worker : m_workers) {
        worker.join();
    }
}

void OnlineService::poke() {
    m_poked.fill(true);
    m_busy.fill(true);
}

void OnlineService::loadCache() {
    std::string error;
    if (const auto cached = readCachedAnswers(m_options.cacheDir / kSpaceWeatherFile, error)) {
        const auto scales = cached->bodies.find("scales");
        const auto kp = cached->bodies.find("kp");
        if (scales != cached->bodies.end() && kp != cached->bodies.end()) {
            if (auto weather = parseSpaceWeather(scales->second, kp->second, error)) {
                m_snapshot.spaceWeather.weather = *weather;
                m_snapshot.spaceWeather.fetched = cached->fetched;
            }
        }
    }
    if (const auto cached = readCachedAnswers(m_options.cacheDir / kCatalogFile, error)) {
        for (const auto& [name, body] : cached->bodies) {
            uint32_t id = 0;
            try {
                id = static_cast<uint32_t>(std::stoul(name));
            } catch (const std::exception&) {
                continue;
            }
            if (auto transmitters = parseTransmitters(body, error)) {
                m_snapshot.catalog.transmitters[id] = std::move(*transmitters);
            }
        }
        m_snapshot.catalog.fetched = cached->fetched;
    }
}

void OnlineService::setSwitches(const OnlineSwitches& switches) {
    {
        const std::scoped_lock lock(m_mutex);
        if (m_snapshot.switches == switches) {
            return;
        }
        if (!switches.skyCheck) {
            m_snapshot.sky = SkyState{};  // nothing about the sky kept once off
            m_snapshot.sky.radiusNm = kSkyRadiusNm;
            m_skyAttempt.reset();
            m_skyRequested = false;
        }
        if (!switches.routes) {
            m_snapshot.routes = RoutesState{};
            m_routeAsked.clear();
            m_routesAttempt.reset();
            m_routesFailed = false;
        }
        m_snapshot.switches = switches;
        poke();
    }
    m_wake.notify_all();
}

void OnlineService::setStation(std::optional<adsb::LatLon> station) {
    {
        const std::scoped_lock lock(m_mutex);
        const bool same = station.has_value() == m_station.has_value() &&
                          (!station || (station->latDeg == m_station->latDeg &&
                                        station->lonDeg == m_station->lonDeg));
        if (same) {
            return;
        }
        m_station = station;
        // An answer for another place would mislead.
        m_snapshot.sky.aircraft.reset();
        m_snapshot.sky.fetched.reset();
        m_skyAttempt.reset();
        poke();
    }
    m_wake.notify_all();
}

void OnlineService::setSkyWanted(bool wanted) {
    {
        const std::scoped_lock lock(m_mutex);
        if (m_skyWanted == wanted) {
            return;
        }
        m_skyWanted = wanted;
        poke();
    }
    m_wake.notify_all();
}

void OnlineService::checkSkyNow() {
    {
        const std::scoped_lock lock(m_mutex);
        m_skyRequested = true;
        poke();
    }
    m_wake.notify_all();
}

void OnlineService::setRouteQueries(std::vector<RouteQuery> queries) {
    bool fresh = false;
    {
        const std::scoped_lock lock(m_mutex);
        // Wake the worker only for a callsign it hasn't seen: positions
        // change every frame, callsigns rarely.
        for (const RouteQuery& query : queries) {
            if (!m_routeAsked.contains(query.callsign)) {
                fresh = true;
                break;
            }
        }
        m_routeQueries = std::move(queries);
        if (fresh) {
            m_poked[kRoutesFeed] = true;
            m_busy[kRoutesFeed] = true;
        }
    }
    if (fresh) {
        m_wake.notify_all();
    }
}

std::vector<RouteQuery> OnlineService::routesToAsk(Clock::time_point now) const {
    std::vector<RouteQuery> ask;
    for (const RouteQuery& query : m_routeQueries) {
        if (query.callsign.empty()) {
            continue;
        }
        const auto asked = m_routeAsked.find(query.callsign);
        const bool recent =
            asked != m_routeAsked.end() && now >= asked->second && now - asked->second < kRouteKeep;
        const bool queued = std::ranges::any_of(
            ask, [&](const RouteQuery& q) { return q.callsign == query.callsign; });
        if (!recent && !queued) {
            ask.push_back(query);
            if (ask.size() == kRoutesPerBatch) {
                break;
            }
        }
    }
    return ask;
}

OnlineSnapshot OnlineService::snapshot() const {
    const std::scoped_lock lock(m_mutex);
    return m_snapshot;
}

void OnlineService::waitIdle() {
    std::unique_lock lock(m_mutex);
    m_idle.wait(lock, [this] {
        return m_quit || std::none_of(m_busy.begin(), m_busy.end(), [](bool b) { return b; });
    });
}

void OnlineService::fetchSpaceWeather(std::unique_lock<std::mutex>& lock) {
    m_spaceWeatherAttempt = Clock::now();
    m_snapshot.spaceWeather.fetching = true;
    lock.unlock();

    std::string error;
    std::optional<SpaceWeather> weather;
    std::optional<std::string> scales = m_options.fetch(kScalesUrl, error);
    std::optional<std::string> kp;
    if (scales) {
        kp = m_options.fetch(kKpUrl, error);
    }
    if (scales && kp) {
        weather = parseSpaceWeather(*scales, *kp, error);
    }
    const auto now = Clock::now();
    if (weather) {
        std::string ignored;  // a cache that can't be written costs a fetch, no more
        writeCachedAnswers(
            m_options.cacheDir / kSpaceWeatherFile,
            CachedAnswers{.fetched = now, .bodies = {{"scales", *scales}, {"kp", *kp}}}, ignored);
    }

    lock.lock();
    m_snapshot.spaceWeather.fetching = false;
    if (weather) {
        m_snapshot.spaceWeather.weather = *weather;
        m_snapshot.spaceWeather.fetched = now;
        m_snapshot.spaceWeather.error.clear();
    } else {
        m_snapshot.spaceWeather.error = error;
    }
}

void OnlineService::fetchCatalog(std::unique_lock<std::mutex>& lock) {
    m_catalogAttempt = Clock::now();
    m_snapshot.catalog.fetching = true;
    lock.unlock();

    std::string error;
    CachedAnswers answers;
    std::map<uint32_t, std::vector<Transmitter>> transmitters;
    bool ok = true;
    for (const uint32_t id : m_options.noradIds) {
        const auto body = m_options.fetch(transmittersUrl(id), error);
        if (!body) {
            ok = false;
            break;
        }
        auto parsed = parseTransmitters(*body, error);
        if (!parsed) {
            ok = false;
            break;
        }
        transmitters[id] = std::move(*parsed);
        answers.bodies[std::to_string(id)] = *body;
    }
    answers.fetched = Clock::now();
    if (ok) {
        std::string ignored;
        writeCachedAnswers(m_options.cacheDir / kCatalogFile, answers, ignored);
    }

    lock.lock();
    m_snapshot.catalog.fetching = false;
    if (ok) {
        m_snapshot.catalog.transmitters = std::move(transmitters);
        m_snapshot.catalog.fetched = answers.fetched;
        m_snapshot.catalog.error.clear();
    } else {
        m_snapshot.catalog.error = error;
    }
}

void OnlineService::fetchSky(std::unique_lock<std::mutex>& lock) {
    m_skyAttempt = Clock::now();
    m_skyRequested = false;
    m_snapshot.sky.checking = true;
    const adsb::LatLon station = *m_station;
    lock.unlock();

    // Only the rounded point leaves the computer.
    const std::string url = nearbyAircraftUrl(roundForPrivacy(station.latDeg),
                                              roundForPrivacy(station.lonDeg), kSkyRadiusNm);
    std::string error;
    std::optional<std::vector<NearbyAircraft>> aircraft;
    if (const auto body = m_options.fetch(url, error)) {
        aircraft = parseNearbyAircraft(*body, error);
    }

    lock.lock();
    m_snapshot.sky.checking = false;
    // Switched off, or moved, while the request was out: drop the answer.
    const bool stillWanted = m_snapshot.switches.skyCheck && m_station &&
                             m_station->latDeg == station.latDeg &&
                             m_station->lonDeg == station.lonDeg;
    if (!stillWanted) {
        return;
    }
    if (aircraft) {
        m_snapshot.sky.aircraft = std::move(*aircraft);
        m_snapshot.sky.fetched = Clock::now();
        m_snapshot.sky.error.clear();
    } else {
        m_snapshot.sky.error = error;
    }
}

void OnlineService::fetchRoutes(std::unique_lock<std::mutex>& lock) {
    const auto started = Clock::now();
    const std::vector<RouteQuery> ask = routesToAsk(started);
    m_routesAttempt = started;
    m_snapshot.routes.fetching = true;
    lock.unlock();

    std::string error;
    std::optional<std::vector<Route>> routes;
    if (const auto body = m_options.post(std::string(kRoutesUrl), routesetBody(ask), error)) {
        routes = parseRoutes(*body, error);
    }

    lock.lock();
    m_snapshot.routes.fetching = false;
    if (!m_snapshot.switches.routes) {
        return;  // switched off meanwhile
    }
    if (!routes) {
        m_snapshot.routes.error = error;
        m_routesFailed = true;
        return;
    }
    m_routesFailed = false;
    m_snapshot.routes.error.clear();
    const auto now = Clock::now();
    // Forget what is over an hour old, so the map doesn't grow all day.
    std::erase_if(m_routeAsked, [&](const auto& entry) {
        return now < entry.second || now - entry.second >= kRouteKeep;
    });
    std::erase_if(m_snapshot.routes.byCallsign,
                  [&](const auto& entry) { return !m_routeAsked.contains(entry.first); });
    for (const RouteQuery& query : ask) {
        m_routeAsked[query.callsign] = now;
        // Unknown unless the answer says otherwise.
        m_snapshot.routes.byCallsign[query.callsign] = Route{.callsign = query.callsign};
    }
    for (Route& route : *routes) {
        if (m_routeAsked.contains(route.callsign)) {
            m_snapshot.routes.byCallsign[route.callsign] = std::move(route);
        }
    }
}

bool OnlineService::due(Feed feed, bool warm) const {
    const auto now = Clock::now();
    const OnlineSwitches& on = m_snapshot.switches;
    switch (feed) {
    case kSpaceWeatherFeed:
        return warm && on.spaceWeather && !m_snapshot.spaceWeather.fetching &&
               requestDue(m_snapshot.spaceWeather.fetched, m_spaceWeatherAttempt,
                          kSpaceWeatherEvery, kRetryAfter, now);
    case kCatalogFeed:
        return warm && on.catalogCheck && !m_options.noradIds.empty() &&
               !m_snapshot.catalog.fetching &&
               requestDue(m_snapshot.catalog.fetched, m_catalogAttempt, kCatalogEvery, kRetryAfter,
                          now);
    case kSkyFeed: {
        if (!on.skyCheck || !m_station || m_snapshot.sky.checking) {
            return false;
        }
        // Asked for: at most every 30 s. On screen: every 5 minutes,
        // retrying a failure after 15.
        const bool gapOk =
            !m_skyAttempt || now < *m_skyAttempt || now - *m_skyAttempt >= kSkyMinGap;
        const bool asked = m_skyRequested && gapOk;
        const bool periodic =
            warm && m_skyWanted &&
            requestDue(m_snapshot.sky.fetched, m_skyAttempt, kSkyEvery,
                       m_snapshot.sky.error.empty() ? kSkyMinGap : kRetryAfter, now);
        return asked || periodic;
    }
    case kRoutesFeed: {
        if (!warm || !on.routes || !m_options.post || m_snapshot.routes.fetching) {
            return false;
        }
        // At most one batch every 30 s (adsb.im asks for that); after a
        // failure, wait 15 minutes.
        const auto gap =
            m_routesFailed ? Clock::duration(kRetryAfter) : Clock::duration(kRoutesMinGap);
        if (m_routesAttempt && now >= *m_routesAttempt && now - *m_routesAttempt < gap) {
            return false;
        }
        return !routesToAsk(now).empty();
    }
    case kFeedCount: break;
    }
    return false;
}

void OnlineService::run(Feed feed) {
    const auto index = static_cast<size_t>(feed);
    const auto started = std::chrono::steady_clock::now();
    std::unique_lock lock(m_mutex);
    while (!m_quit) {
        m_poked[index] = false;
        const bool warm = std::chrono::steady_clock::now() - started >= m_options.startDelay;
        if (due(feed, warm)) {
            switch (feed) {
            case kSpaceWeatherFeed: fetchSpaceWeather(lock); break;
            case kCatalogFeed: fetchCatalog(lock); break;
            case kSkyFeed: fetchSky(lock); break;
            case kRoutesFeed: fetchRoutes(lock); break;
            case kFeedCount: break;
            }
            continue;  // something may have changed meanwhile
        }
        m_busy[index] = false;
        m_idle.notify_all();
        const auto wait =
            warm ? std::chrono::duration_cast<std::chrono::milliseconds>(kTick)
                 : m_options.startDelay - std::chrono::duration_cast<std::chrono::milliseconds>(
                                              std::chrono::steady_clock::now() - started);
        m_wake.wait_for(lock, std::max(wait, std::chrono::milliseconds(1)),
                        [this, index] { return m_quit || m_poked[index]; });
        m_busy[index] = true;
    }
    m_busy[index] = false;
    m_idle.notify_all();
}

}  // namespace zarescope::online
