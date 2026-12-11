// SPDX-License-Identifier: GPL-3.0-or-later
//
// Tiles: the map under the Aircraft tab's radar, from OpenStreetMap's
// standard tile server (docs/DECISIONS.md, 2026-12-11, map). This file holds
// what needs no thread and no network, so the tests can check all of it:
//
//   tile maths   Web Mercator ("slippy map") tile numbers, from the OSM wiki's
//                Slippy_map_tilenames page: which tiles cover the radar, at
//                which zoom
//   freshness    how long a tile may be used before asking again, from the
//                answer's Cache-Control, Expires and Date headers (RFC 9111),
//                at least 7 days when they say nothing (the OSM tile usage
//                policy)
//   TileStore    the disk cache (online_cache/tiles/<z>/<x>/<y>.png, with
//                <y>.json beside it, docs/FORMATS.md) and the rules for using
//                it: a fresh tile comes from disk; a stale one is shown at
//                once and checked with a conditional request (304 keeps it);
//                one that can't be checked (offline) is still shown
//   decodePng    a tile's PNG as RGBA (stb_image)
//
// OSM's policy forbids bulk downloads and prefetching: the service only ever
// asks for the tiles on screen (TileService).

#pragma once

#include "decoders/adsb/Cpr.h"

#include <chrono>
#include <compare>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <optional>
#include <string>
#include <vector>

namespace zarescope::online {

using SysTime = std::chrono::system_clock::time_point;

inline constexpr int kTileSize = 256;  // pixels, OSM's standard tiles
inline constexpr int kMinZoom = 3;
inline constexpr int kMaxZoom = 14;
// The OSM tile server, as its usage policy asks (no a/b/c subdomains). Kept in
// the settings (mapTileUrl), not only here, so it can change without a release.
inline constexpr const char* kDefaultTileUrl = "https://tile.openstreetmap.org/{z}/{x}/{y}.png";
// When the answer says nothing about freshness: the policy's minimum.
inline constexpr auto kDefaultTileLifetime = std::chrono::days(7);

struct TileKey {
    int z = 0;
    int x = 0;
    int y = 0;
    auto operator<=>(const TileKey&) const = default;
};

// {z}, {x} and {y} in `urlTemplate` replaced.
std::string tileUrl(const std::string& urlTemplate, const TileKey& key);

// Web Mercator: fractional tile coordinates of a position, and back (the
// north-west corner of tile (x, y) is position(x, y)).
double tileX(double lonDeg, int z);
double tileY(double latDeg, int z);
adsb::LatLon tilePosition(double x, double y, int z);

// The zoom whose tile pixels are closest to `kmPerPixel` on screen at this
// latitude, within [kMinZoom, kMaxZoom].
int zoomFor(double latDeg, double kmPerPixel);

// The tiles covering a box `halfWidthKm` × `halfHeightKm` around `centre`
// (clamped to the map's edges), the ones nearest the centre first.
std::vector<TileKey> tilesAround(const adsb::LatLon& centre, double halfWidthKm,
                                 double halfHeightKm, int z);

// --- Freshness ---------------------------------------------------------------

// What an answer said about itself.
struct TileHeaders {
    std::string etag;
    std::string lastModified;
    std::string cacheControl;
    std::string expires;
    std::string date;
};

// An HTTP date ("Sun, 06 Nov 1994 08:49:37 GMT", RFC 9110's IMF-fixdate).
std::optional<SysTime> parseHttpDate(const std::string& text);
// Until when an answer received at `now` may be used without asking again:
// Cache-Control max-age, else Expires (measured from Date when there is
// one), else kDefaultTileLifetime. no-cache, no-store and max-age=0 mean
// "ask every time" (now).
SysTime freshUntil(const TileHeaders& headers, SysTime now);

// --- The disk cache -----------------------------------------------------------

// What the cache keeps beside each tile.
struct TileMeta {
    SysTime fetched{};
    SysTime freshUntil{};
    std::string etag;
    std::string lastModified;
};

// One fetch: 200 (with a body), 304 (not modified) or a failure.
struct TileAnswer {
    int status = 0;  // 200 or 304; 0 when it failed
    std::string body;
    TileHeaders headers;
    std::string error;
};
// Downloads a tile, conditionally when `etag` or `lastModified` is set.
using TileFetch = std::function<TileAnswer(const std::string& url, const std::string& etag,
                                           const std::string& lastModified)>;

// The answer to "this tile, please".
struct TileResult {
    std::optional<std::string> png;  // the tile, fresh or not
    bool fetched = false;            // the network was asked
    std::string error;               // why it couldn't be had or checked
};

class TileStore {
public:
    TileStore(std::filesystem::path directory, std::string urlTemplate, TileFetch fetch);

    // The tile, from disk when fresh, else from the network (see above).
    // Blocking: call it from a worker.
    TileResult get(const TileKey& key, SysTime now);

    [[nodiscard]] std::filesystem::path pngPath(const TileKey& key) const;
    [[nodiscard]] std::filesystem::path metaPath(const TileKey& key) const;
    [[nodiscard]] std::optional<TileMeta> readMeta(const TileKey& key) const;

private:
    void write(const TileKey& key, const std::string& png, const TileMeta& meta) const;
    void writeMeta(const TileKey& key, const TileMeta& meta) const;

    std::filesystem::path m_directory;
    std::string m_urlTemplate;
    TileFetch m_fetch;
};

// --- Decoding ------------------------------------------------------------------

struct RgbaImage {
    int width = 0;
    int height = 0;
    std::vector<uint8_t> pixels;  // width × height × 4, rows top to bottom
};
std::optional<RgbaImage> decodePng(const std::string& png);

}  // namespace zarescope::online
