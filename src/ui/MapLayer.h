// SPDX-License-Identifier: GPL-3.0-or-later
//
// MapLayer: OpenStreetMap under the Aircraft tab's radar (docs/DECISIONS.md,
// 2026-12-11, map; DESIGN.md §17). It asks online::TileService for the tiles
// the radar covers, keeps up to 64 of them as ImGui textures, and draws them
// with the radar's own projection, so coastlines meet the rings and aircraft
// exactly.
//
//   zoom      the tile zoom whose pixels are closest to the radar's scale;
//             it follows the radar's automatic range (no panning or zooming
//             of its own: only the tiles on screen are ever asked for)
//   drawing   each tile in 4 × 4 pieces, every corner projected by distance
//             and bearing from the station (the radar is azimuthal, the
//             tiles Web Mercator; small pieces keep the two in step)
//   colour    every tile recoloured to the theme: its lightness mixes
//             bg/surface (paper) with text/disabled (ink), so the map stays a
//             quiet layer under the rings and aircraft in both themes
//   credit    "© OpenStreetMap contributors" in the radar's bottom-right
//             corner, always visible, a link to the licence (the tile usage
//             policy and the attribution guidelines)

#pragma once

#include "decoders/adsb/Cpr.h"
#include "online/TileService.h"
#include "ui/UiKit.h"

#include <chrono>
#include <cstdint>
#include <functional>
#include <memory>
#include <vector>

struct ImTextureData;

namespace zarescope::ui {

// Recolours a tile: each pixel's darkness (1 − lightness) moves it from
// `paper` towards `ink`. Both colours and the result are ImU32 (RGBA bytes).
void tintTile(const std::vector<uint8_t>& rgba, uint32_t* out, size_t pixelCount, ImU32 paper,
              ImU32 ink);

class MapLayer {
public:
    MapLayer();
    ~MapLayer();
    MapLayer(const MapLayer&) = delete;
    MapLayer& operator=(const MapLayer&) = delete;
    MapLayer(MapLayer&&) = delete;
    MapLayer& operator=(MapLayer&&) = delete;

    using Projection = std::function<ImVec2(const adsb::LatLon&)>;
    // Draws the tiles covering [min, max] around `centre`, at `kmPerPixel`,
    // placed by `project`; asks `service` for the missing ones.
    void draw(UiKit& ui, online::TileService& service, ImVec2 min, ImVec2 max,
              const adsb::LatLon& centre, double kmPerPixel, const Projection& project);
    // The credit in the bottom-right corner, at `max`. Returns true when
    // clicked (open the licence page). `error` (the service's last problem)
    // goes in its tooltip. Draw it before the item under it, so it gets the
    // mouse first.
    bool drawCredit(UiKit& ui, ImVec2 max, const std::string& error);

private:
    struct Slot {
        std::unique_ptr<ImTextureData> texture;
        online::TileKey key{};
        bool filled = false;
        uint64_t lastUsed = 0;
        std::vector<uint8_t> source;  // the tile as decoded, to recolour on a theme change
        ImU32 paper = 0;
        ImU32 ink = 0;
    };

    Slot* slotFor(const online::TileKey& key);
    Slot& freeSlot(const std::vector<online::TileKey>& onScreen);
    void paint(Slot& slot, ImU32 paper, ImU32 ink);

    std::vector<Slot> m_slots;
    uint64_t m_frame = 0;
    std::vector<online::TileKey> m_asked;  // the last list given to want()
    std::chrono::steady_clock::time_point m_askedAt{};
};

}  // namespace zarescope::ui
