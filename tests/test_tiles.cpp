// SPDX-License-Identifier: GPL-3.0-or-later
//
// The radar's map tiles (online/Tiles.h, online/TileService.h): tile maths,
// cache freshness from HTTP headers, the disk cache's rules (fresh, stale and
// revalidated, offline) and the worker service, all without a network.

#include "online/TileService.h"
#include "online/Tiles.h"
#include "ui/MapLayer.h"

#include <doctest/doctest.h>

#include <array>
#include <filesystem>
#include <fstream>
#include <random>
#include <sstream>
#include <thread>

using namespace zarescope;
using namespace zarescope::online;
using namespace std::chrono_literals;
namespace fs = std::filesystem;

namespace {

struct TempDir {
    fs::path path;
    TempDir() {
        std::random_device random;
        path = fs::temp_directory_path() /
               ("zarescope-tiles-" + std::to_string(random()) + std::to_string(random()));
        fs::create_directories(path);
    }
    ~TempDir() {
        std::error_code ignored;
        fs::remove_all(path, ignored);
    }
    TempDir(const TempDir&) = delete;
    TempDir& operator=(const TempDir&) = delete;
    TempDir(TempDir&&) = delete;
    TempDir& operator=(TempDir&&) = delete;
};

// A 2×2 RGBA PNG: red, green / blue, white.
std::string testPng() {
    std::ifstream in(fs::path(ZARESCOPE_TEST_DATA_DIR) / "tile_2x2.png", std::ios::binary);
    std::ostringstream bytes;
    bytes << in.rdbuf();
    return bytes.str();
}

SysTime at(int day, int hour = 12) {
    return std::chrono::sys_days{std::chrono::year{2026} / std::chrono::December /
                                 std::chrono::day{static_cast<unsigned>(day)}} +
           std::chrono::hours(hour);
}

// A fake tile server: answers from a script and remembers what it was asked.
struct FakeServer {
    struct Call {
        std::string url, etag, lastModified;
    };
    std::vector<Call> calls;
    TileAnswer next;
    TileFetch fetch() {
        return [this](const std::string& url, const std::string& etag,
                      const std::string& lastModified) {
            calls.push_back({url, etag, lastModified});
            return next;
        };
    }
};

TileAnswer ok(std::string body, std::string cacheControl = "max-age=86400") {
    TileAnswer answer;
    answer.status = 200;
    answer.body = std::move(body);
    answer.headers.etag = "\"v1\"";
    answer.headers.cacheControl = std::move(cacheControl);
    return answer;
}

}  // namespace

TEST_CASE("tiles: slippy map numbers") {
    // Zoom 0 is one tile; its corner is the map's north-west corner.
    CHECK(tileX(-180.0, 0) == doctest::Approx(0.0));
    CHECK(tileX(180.0, 0) == doctest::Approx(1.0));
    CHECK(tileY(0.0, 1) == doctest::Approx(1.0));
    const adsb::LatLon corner = tilePosition(0, 0, 1);
    CHECK(corner.latDeg == doctest::Approx(85.0511).epsilon(1e-5));
    CHECK(corner.lonDeg == doctest::Approx(-180.0));
    // Bucharest at zoom 10: tile 586/370.
    CHECK(static_cast<int>(tileX(26.1025, 10)) == 586);
    CHECK(static_cast<int>(tileY(44.4268, 10)) == 370);
    // There and back.
    const adsb::LatLon back = tilePosition(tileX(26.1025, 9), tileY(44.4268, 9), 9);
    CHECK(back.latDeg == doctest::Approx(44.4268));
    CHECK(back.lonDeg == doctest::Approx(26.1025));
    CHECK(tileUrl(kDefaultTileUrl, {.z = 9, .x = 293, .y = 186}) ==
          "https://tile.openstreetmap.org/9/293/186.png");
}

TEST_CASE("tiles: zoom and coverage") {
    // A zoom-10 pixel is 156.5 km / 1024 at the equator, half that at 60°.
    CHECK(zoomFor(0.0, 156.543 / 1024.0) == 10);
    CHECK(zoomFor(60.0, 156.543 / 2048.0) == 10);
    CHECK(zoomFor(45.0, 100.0) == kMinZoom);
    CHECK(zoomFor(45.0, 1e-5) == kMaxZoom);

    const adsb::LatLon station{.latDeg = 44.4268, .lonDeg = 26.1025};
    const auto tiles = tilesAround(station, 100.0, 100.0, 8);
    REQUIRE_FALSE(tiles.empty());
    // The station's own tile comes first; 200 km at zoom 8 (~111 km a tile
    // here) needs 3 × 3 or 3 × 4.
    CHECK(tiles.front().x == static_cast<int>(tileX(station.lonDeg, 8)));
    CHECK(tiles.front().y == static_cast<int>(tileY(station.latDeg, 8)));
    CHECK(tiles.size() >= 9);
    CHECK(tiles.size() <= 16);
    // Near the date line and the pole, it stays on the map.
    for (const TileKey& key : tilesAround({.latDeg = 84.0, .lonDeg = 179.9}, 500.0, 500.0, 4)) {
        CHECK(key.x >= 0);
        CHECK(key.x < 16);
        CHECK(key.y >= 0);
    }
}

TEST_CASE("tiles: freshness from the answer's headers") {
    const SysTime now = at(11);
    CHECK(parseHttpDate("Sun, 06 Nov 1994 08:49:37 GMT")->time_since_epoch() ==
          std::chrono::seconds(784111777));
    CHECK_FALSE(parseHttpDate("0").has_value());

    TileHeaders headers;
    CHECK(freshUntil(headers, now) == now + kDefaultTileLifetime);  // says nothing
    headers.cacheControl = "public, max-age=3600";
    CHECK(freshUntil(headers, now) == now + 1h);
    headers.cacheControl = "no-cache";
    CHECK(freshUntil(headers, now) == now);
    headers.cacheControl = "";
    headers.date = "Fri, 11 Dec 2026 10:00:00 GMT";
    headers.expires = "Sat, 12 Dec 2026 10:00:00 GMT";
    CHECK(freshUntil(headers, now) == now + 24h);  // measured from Date, not our clock
    headers.expires = "0";
    CHECK(freshUntil(headers, now) == now);
    headers.expires = "Sat, 12 Dec 2026 10:00:00 GMT";
    headers.cacheControl = "max-age=60";  // wins over Expires
    CHECK(freshUntil(headers, now) == now + 60s);
}

TEST_CASE("tiles: the disk cache") {
    TempDir dir;
    FakeServer server;
    TileStore store(dir.path, kDefaultTileUrl, server.fetch());
    const TileKey key{.z = 9, .x = 293, .y = 186};
    const std::string png = testPng();
    REQUIRE(png.size() > 8);

    SUBCASE("fetched once, then from disk while fresh") {
        server.next = ok(png);
        TileResult first = store.get(key, at(11));
        CHECK(first.fetched);
        CHECK(first.png == png);
        CHECK(server.calls.at(0).url == "https://tile.openstreetmap.org/9/293/186.png");
        CHECK(server.calls.at(0).etag.empty());
        CHECK(fs::exists(store.pngPath(key)));
        CHECK(store.readMeta(key)->freshUntil == at(12));
        TileResult second = store.get(key, at(11, 20));
        CHECK_FALSE(second.fetched);
        CHECK(second.png == png);
        CHECK(server.calls.size() == 1);
    }
    SUBCASE("stale: asked conditionally, and 304 keeps it") {
        server.next = ok(png);
        store.get(key, at(11));
        server.next = TileAnswer{.status = 304, .body = {}, .headers = {}, .error = {}};
        server.next.headers.cacheControl = "max-age=172800";
        TileResult result = store.get(key, at(13));
        CHECK(result.fetched);
        CHECK(result.png == png);
        CHECK(server.calls.at(1).etag == "\"v1\"");
        CHECK(store.readMeta(key)->freshUntil == at(15));
        CHECK(store.readMeta(key)->etag == "\"v1\"");  // a 304 without one keeps the old
    }
    SUBCASE("stale and offline: the old tile, with the error") {
        server.next = ok(png);
        store.get(key, at(11));
        server.next = TileAnswer{.status = 0, .body = {}, .headers = {}, .error = "offline"};
        TileResult result = store.get(key, at(20));
        CHECK(result.png == png);
        CHECK(result.error == "offline");
    }
    SUBCASE("missing and offline: nothing") {
        server.next = TileAnswer{.status = 0, .body = {}, .headers = {}, .error = "offline"};
        TileResult result = store.get(key, at(11));
        CHECK_FALSE(result.png.has_value());
        CHECK(result.error == "offline");
    }
    SUBCASE("an answer that isn't a PNG is not kept") {
        server.next = ok("<html>blocked</html>");
        TileResult result = store.get(key, at(11));
        CHECK_FALSE(result.png.has_value());
        CHECK_FALSE(result.error.empty());
        CHECK_FALSE(fs::exists(store.pngPath(key)));
    }
}

TEST_CASE("tiles: decoding") {
    const auto image = decodePng(testPng());
    REQUIRE(image.has_value());
    CHECK(image->width == 2);
    CHECK(image->height == 2);
    const std::vector<uint8_t> expected{255, 0, 0,   255, 0,   255, 0,   255,
                                        0,   0, 255, 255, 255, 255, 255, 255};
    CHECK(image->pixels == expected);
    CHECK_FALSE(decodePng("not a png").has_value());
}

TEST_CASE("tiles: the service fetches what is wanted, once") {
    TempDir dir;
    std::mutex mutex;
    std::vector<std::string> asked;
    const std::string png = testPng();
    SysTime now = at(11);
    TileService service(
        {.directory = dir.path,
         .urlTemplate = kDefaultTileUrl,
         .fetch =
             [&](const std::string& url, const std::string&, const std::string&) {
                 const std::scoped_lock lock(mutex);
                 asked.push_back(url);
                 // Tile x = 1 is "offline".
                 if (url.find("/9/1/") != std::string::npos) {
                     return TileAnswer{.status = 0, .body = {}, .headers = {}, .error = "offline"};
                 }
                 return ok(png);
             },
         .workers = 2,
         .now = [&] { return now; }});
    const std::vector<TileKey> keys{{9, 0, 0}, {9, 1, 0}, {9, 2, 0}};
    service.want(keys);
    std::vector<std::pair<TileKey, RgbaImage>> got;
    for (int i = 0; i < 200 && got.size() < 2; ++i) {
        auto ready = service.takeReady();
        got.insert(got.end(), std::make_move_iterator(ready.begin()),
                   std::make_move_iterator(ready.end()));
        std::this_thread::sleep_for(5ms);
    }
    REQUIRE(got.size() == 2);
    for (const auto& [key, image] : got) {
        CHECK(key.x != 1);
        CHECK(image.width == 2);
    }
    // Wait for the failed one to be counted, then ask again: not retried yet.
    const auto askedCount = [&] {
        const std::scoped_lock lock(mutex);
        return asked.size();
    };
    for (int i = 0; i < 200 && askedCount() < 3; ++i) {
        std::this_thread::sleep_for(5ms);
    }
    std::this_thread::sleep_for(20ms);
    service.want({{9, 1, 0}});
    std::this_thread::sleep_for(30ms);
    CHECK(askedCount() == 3);
    CHECK(service.takeReady().empty());
    // Five minutes later it is.
    now += 6min;
    service.want({{9, 1, 0}});
    for (int i = 0; i < 200 && askedCount() < 4; ++i) {
        std::this_thread::sleep_for(5ms);
    }
    CHECK(askedCount() == 4);
    for (int i = 0; i < 200 && service.lastError().empty(); ++i) {
        std::this_thread::sleep_for(5ms);
    }
    CHECK(service.lastError() == "offline");
}

TEST_CASE("tiles: recoloured to the theme") {
    // White (OSM's land) stays the paper; black (labels) goes 80 % of the way
    // to the ink; the result is opaque.
    const ImU32 paper = IM_COL32(14, 19, 32, 255);
    const ImU32 ink = IM_COL32(92, 100, 121, 255);
    const std::vector<uint8_t> rgba{255, 255, 255, 255, 0, 0, 0, 255};
    std::array<uint32_t, 2> out{};
    ui::tintTile(rgba, out.data(), 2, paper, ink);
    CHECK(out[0] == paper);
    CHECK(out[1] == IM_COL32(14 + 62, 19 + 65, 32 + 71, 255));
}
