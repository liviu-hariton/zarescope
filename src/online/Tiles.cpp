// SPDX-License-Identifier: GPL-3.0-or-later

#include "online/Tiles.h"

#include <stb_image.h>
#include <nlohmann/json.hpp>

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <format>
#include <fstream>
#include <numbers>
#include <sstream>

namespace zarescope::online {

namespace {

constexpr double kEarthCircumferenceKm = 40075.016686;  // at the equator (WGS 84)
constexpr double kKmPerDegLat = 111.32;
// Web Mercator stops at ±85.0511°, where the map is square.
constexpr double kMaxLatDeg = 85.0511;

double radians(double deg) { return deg * std::numbers::pi / 180.0; }
double degrees(double rad) { return rad * 180.0 / std::numbers::pi; }

std::string lower(std::string text) {
    std::ranges::transform(text, text.begin(),
                           [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return text;
}

std::string trim(const std::string& text) {
    const auto first = text.find_first_not_of(" \t");
    if (first == std::string::npos) {
        return {};
    }
    return text.substr(first, text.find_last_not_of(" \t") - first + 1);
}

std::string isoTime(SysTime t) {
    return std::format("{:%FT%TZ}", std::chrono::floor<std::chrono::seconds>(t));
}

std::optional<SysTime> parseIsoTime(const std::string& text) {
    int year = 0;
    unsigned month = 0;
    unsigned day = 0;
    int hour = 0;
    int minute = 0;
    int second = 0;
    if (std::sscanf(text.c_str(), "%d-%u-%uT%d:%d:%dZ", &year, &month, &day, &hour, &minute,
                    &second) != 6) {
        return std::nullopt;
    }
    const std::chrono::year_month_day date{std::chrono::year{year}, std::chrono::month{month},
                                           std::chrono::day{day}};
    if (!date.ok()) {
        return std::nullopt;
    }
    return std::chrono::sys_days{date} + std::chrono::hours(hour) + std::chrono::minutes(minute) +
           std::chrono::seconds(second);
}

std::optional<std::string> readFile(const std::filesystem::path& path) {
    std::ifstream in(path, std::ios::binary);
    if (!in) {
        return std::nullopt;
    }
    std::ostringstream buffer;
    buffer << in.rdbuf();
    return buffer.str();
}

// Writes through a temporary file and a rename, so a crash never leaves half
// a tile behind.
bool writeFile(const std::filesystem::path& path, const std::string& bytes) {
    std::error_code ec;
    std::filesystem::create_directories(path.parent_path(), ec);
    std::filesystem::path temporary = path;
    temporary += ".part";
    {
        std::ofstream out(temporary, std::ios::binary | std::ios::trunc);
        if (!out) {
            return false;
        }
        out.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
        if (!out) {
            return false;
        }
    }
    std::filesystem::rename(temporary, path, ec);
    return !ec;
}

bool looksLikePng(const std::string& bytes) {
    return bytes.size() > 8 && bytes.compare(0, 8, "\x89PNG\r\n\x1a\n") == 0;
}

}  // namespace

// --- Tile maths ----------------------------------------------------------------
// https://wiki.openstreetmap.org/wiki/Slippy_map_tilenames

std::string tileUrl(const std::string& urlTemplate, const TileKey& key) {
    std::string url = urlTemplate;
    const std::array<std::pair<std::string_view, int>, 3> fields{
        {{"{z}", key.z}, {"{x}", key.x}, {"{y}", key.y}}};
    for (const auto& [name, value] : fields) {
        for (size_t at = url.find(name); at != std::string::npos; at = url.find(name)) {
            url.replace(at, name.size(), std::to_string(value));
        }
    }
    return url;
}

double tileX(double lonDeg, int z) { return (lonDeg + 180.0) / 360.0 * std::exp2(z); }

double tileY(double latDeg, int z) {
    const double lat = radians(std::clamp(latDeg, -kMaxLatDeg, kMaxLatDeg));
    return (1.0 - std::asinh(std::tan(lat)) / std::numbers::pi) / 2.0 * std::exp2(z);
}

adsb::LatLon tilePosition(double x, double y, int z) {
    const double n = std::exp2(z);
    const double lat = std::atan(std::sinh(std::numbers::pi * (1.0 - 2.0 * y / n)));
    return {.latDeg = degrees(lat), .lonDeg = x / n * 360.0 - 180.0};
}

int zoomFor(double latDeg, double kmPerPixel) {
    // A tile pixel at zoom z spans circumference × cos(lat) / (256 × 2^z).
    const double atZero = kEarthCircumferenceKm *
                          std::cos(radians(std::clamp(latDeg, -kMaxLatDeg, kMaxLatDeg))) /
                          kTileSize;
    const double z = std::log2(atZero / std::max(kmPerPixel, 1e-6));
    return std::clamp(static_cast<int>(std::lround(z)), kMinZoom, kMaxZoom);
}

std::vector<TileKey> tilesAround(const adsb::LatLon& centre, double halfWidthKm,
                                 double halfHeightKm, int z) {
    const double dLat = halfHeightKm / kKmPerDegLat;
    const double cosLat = std::max(std::cos(radians(centre.latDeg)), 0.01);
    const double dLon = std::min(halfWidthKm / (kKmPerDegLat * cosLat), 180.0);
    const int last = (1 << z) - 1;
    const auto clampTile = [last](double v) {
        return std::clamp(static_cast<int>(std::floor(v)), 0, last);
    };
    const int x0 = clampTile(tileX(centre.lonDeg - dLon, z));
    const int x1 = clampTile(tileX(centre.lonDeg + dLon, z));
    const int y0 = clampTile(tileY(centre.latDeg + dLat, z));
    const int y1 = clampTile(tileY(centre.latDeg - dLat, z));
    const double cx = tileX(centre.lonDeg, z);
    const double cy = tileY(centre.latDeg, z);
    std::vector<TileKey> tiles;
    for (int x = x0; x <= x1; ++x) {
        for (int y = y0; y <= y1; ++y) {
            tiles.push_back({.z = z, .x = x, .y = y});
        }
    }
    // Nearest the station first: they matter most and arrive first.
    std::ranges::sort(tiles, [cx, cy](const TileKey& a, const TileKey& b) {
        return std::hypot(a.x + 0.5 - cx, a.y + 0.5 - cy) <
               std::hypot(b.x + 0.5 - cx, b.y + 0.5 - cy);
    });
    return tiles;
}

// --- Freshness ---------------------------------------------------------------

std::optional<SysTime> parseHttpDate(const std::string& text) {
    // IMF-fixdate: "Sun, 06 Nov 1994 08:49:37 GMT" (RFC 9110 §5.6.7).
    char weekday[4] = {};
    char monthName[4] = {};
    unsigned day = 0;
    int year = 0;
    int hour = 0;
    int minute = 0;
    int second = 0;
    if (std::sscanf(text.c_str(), "%3s, %u %3s %d %d:%d:%d GMT", weekday, &day, monthName, &year,
                    &hour, &minute, &second) != 7) {
        return std::nullopt;
    }
    static constexpr std::array<std::string_view, 12> kMonths{
        "Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};
    const auto month = std::ranges::find(kMonths, std::string_view(monthName));
    if (month == kMonths.end() || hour > 23 || minute > 59 || second > 60) {
        return std::nullopt;
    }
    const std::chrono::year_month_day date{
        std::chrono::year{year},
        std::chrono::month{static_cast<unsigned>(month - kMonths.begin()) + 1},
        std::chrono::day{day}};
    if (!date.ok()) {
        return std::nullopt;
    }
    return std::chrono::sys_days{date} + std::chrono::hours(hour) + std::chrono::minutes(minute) +
           std::chrono::seconds(second);
}

SysTime freshUntil(const TileHeaders& headers, SysTime now) {
    // Cache-Control wins over Expires (RFC 9111 §5.3).
    std::stringstream directives(lower(headers.cacheControl));
    for (std::string directive; std::getline(directives, directive, ',');) {
        directive = trim(directive);
        if (directive == "no-cache" || directive == "no-store") {
            return now;
        }
        if (directive.starts_with("max-age=")) {
            try {
                const long long seconds = std::stoll(directive.substr(8));
                return now + std::chrono::seconds(std::max(0LL, seconds));
            } catch (const std::exception&) {
                return now;  // a max-age we can't read: treat as stale (RFC 9111 §4.2.1)
            }
        }
    }
    if (!headers.expires.empty()) {
        const auto expires = parseHttpDate(headers.expires);
        if (!expires) {
            return now;  // "0" or other invalid dates mean already expired
        }
        // Measured against the server's clock when it sent one.
        const auto date = parseHttpDate(headers.date);
        return date ? now + (*expires - *date) : *expires;
    }
    return now + kDefaultTileLifetime;
}

// --- The disk cache -----------------------------------------------------------

TileStore::TileStore(std::filesystem::path directory, std::string urlTemplate, TileFetch fetch)
    : m_directory(std::move(directory)),
      m_urlTemplate(std::move(urlTemplate)),
      m_fetch(std::move(fetch)) {}

std::filesystem::path TileStore::pngPath(const TileKey& key) const {
    return m_directory / std::to_string(key.z) / std::to_string(key.x) /
           (std::to_string(key.y) + ".png");
}

std::filesystem::path TileStore::metaPath(const TileKey& key) const {
    return m_directory / std::to_string(key.z) / std::to_string(key.x) /
           (std::to_string(key.y) + ".json");
}

std::optional<TileMeta> TileStore::readMeta(const TileKey& key) const {
    const auto text = readFile(metaPath(key));
    if (!text) {
        return std::nullopt;
    }
    const auto json = nlohmann::json::parse(*text, nullptr, false);
    if (!json.is_object()) {
        return std::nullopt;
    }
    TileMeta meta;
    const auto fetched = parseIsoTime(json.value("fetched", ""));
    const auto fresh = parseIsoTime(json.value("freshUntil", ""));
    if (!fetched || !fresh) {
        return std::nullopt;
    }
    meta.fetched = *fetched;
    meta.freshUntil = *fresh;
    meta.etag = json.value("etag", "");
    meta.lastModified = json.value("lastModified", "");
    return meta;
}

void TileStore::writeMeta(const TileKey& key, const TileMeta& meta) const {
    const nlohmann::json json{{"fetched", isoTime(meta.fetched)},
                              {"freshUntil", isoTime(meta.freshUntil)},
                              {"etag", meta.etag},
                              {"lastModified", meta.lastModified}};
    writeFile(metaPath(key), json.dump(2) + "\n");
}

void TileStore::write(const TileKey& key, const std::string& png, const TileMeta& meta) const {
    if (writeFile(pngPath(key), png)) {
        writeMeta(key, meta);
    }
}

TileResult TileStore::get(const TileKey& key, SysTime now) {
    TileResult result;
    std::optional<std::string> onDisk = readFile(pngPath(key));
    const std::optional<TileMeta> meta = onDisk ? readMeta(key) : std::nullopt;
    if (onDisk && !looksLikePng(*onDisk)) {
        onDisk.reset();
    }
    if (onDisk && meta && now < meta->freshUntil) {
        result.png = std::move(onDisk);
        return result;
    }
    // Stale or missing: ask, conditionally when there's something to keep.
    const bool canRevalidate = onDisk && meta;
    TileAnswer answer = m_fetch(tileUrl(m_urlTemplate, key), canRevalidate ? meta->etag : "",
                                canRevalidate ? meta->lastModified : "");
    result.fetched = true;
    if (answer.status == 200 && looksLikePng(answer.body)) {
        write(key, answer.body,
              {.fetched = now,
               .freshUntil = freshUntil(answer.headers, now),
               .etag = answer.headers.etag,
               .lastModified = answer.headers.lastModified});
        result.png = std::move(answer.body);
        return result;
    }
    if (answer.status == 304 && canRevalidate) {
        // Still current: keep it, for as long as this answer says.
        TileMeta renewed = *meta;
        renewed.fetched = now;
        renewed.freshUntil = freshUntil(answer.headers, now);
        if (!answer.headers.etag.empty()) {
            renewed.etag = answer.headers.etag;
        }
        if (!answer.headers.lastModified.empty()) {
            renewed.lastModified = answer.headers.lastModified;
        }
        writeMeta(key, renewed);
        result.png = std::move(onDisk);
        return result;
    }
    result.error = answer.status == 200   ? "the answer isn't a PNG"
                   : answer.error.empty() ? "unexpected answer"
                                          : answer.error;
    // Offline or refused: an old tile is better than none.
    result.png = std::move(onDisk);
    return result;
}

// --- Decoding ------------------------------------------------------------------

std::optional<RgbaImage> decodePng(const std::string& png) {
    int width = 0;
    int height = 0;
    int channels = 0;
    stbi_uc* pixels =
        stbi_load_from_memory(reinterpret_cast<const stbi_uc*>(png.data()),
                              static_cast<int>(png.size()), &width, &height, &channels, 4);
    if (pixels == nullptr) {
        return std::nullopt;
    }
    RgbaImage image{.width = width, .height = height, .pixels = {}};
    image.pixels.assign(pixels, pixels + static_cast<size_t>(width) * height * 4);
    stbi_image_free(pixels);
    return image;
}

}  // namespace zarescope::online
