// SPDX-License-Identifier: GPL-3.0-or-later
//
// TileService: fetches the map tiles the radar shows (Tiles.h) on two worker
// threads, so the UI thread never waits on the disk or the network. The UI
// says which tiles it is missing (want); the workers take them nearest-first
// from the disk cache or the tile server, decode them, and leave them for the
// UI (takeReady).
//
// Only what is on screen is ever asked for: want() replaces the list, so
// tiles the radar no longer shows are dropped before they're fetched. Two
// workers at most talk to the server at once. A tile that couldn't be had is
// not asked for again for 5 minutes.
//
// The download is a function (TileFetch), so the tests run without a network.

#pragma once

#include "online/Tiles.h"

#include <condition_variable>
#include <deque>
#include <functional>
#include <map>
#include <mutex>
#include <set>
#include <string>
#include <thread>
#include <utility>
#include <vector>

namespace zarescope::online {

class TileService {
public:
    struct Options {
        std::filesystem::path directory;  // online_cache/tiles
        std::string urlTemplate = kDefaultTileUrl;
        TileFetch fetch;
        int workers = 2;
        std::function<SysTime()> now = [] { return std::chrono::system_clock::now(); };
    };

    explicit TileService(Options options);
    ~TileService();
    TileService(const TileService&) = delete;
    TileService& operator=(const TileService&) = delete;

    // The tiles the UI lacks, most wanted first. Replaces the previous list;
    // tiles being fetched, ready or failed recently are skipped.
    void want(const std::vector<TileKey>& keys);
    // Tiles fetched and decoded since the last call.
    std::vector<std::pair<TileKey, RgbaImage>> takeReady();
    // The last problem, "" once a tile arrives again (for the map's tooltip).
    [[nodiscard]] std::string lastError() const;

private:
    void work();

    TileStore m_store;
    std::function<SysTime()> m_now;
    mutable std::mutex m_mutex;
    std::condition_variable m_wake;
    bool m_stop = false;
    std::deque<TileKey> m_pending;
    std::set<TileKey> m_inFlight;
    std::map<TileKey, SysTime> m_failedUntil;
    std::vector<std::pair<TileKey, RgbaImage>> m_ready;
    std::string m_error;
    std::vector<std::thread> m_workers;
};

}  // namespace zarescope::online
