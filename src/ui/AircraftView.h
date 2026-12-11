// SPDX-License-Identifier: GPL-3.0-or-later
//
// AircraftView: the Aircraft tab (M3). A table on the left and a radar on
// the right, centred on the station (design/docs/DESIGN.md §5, aircraft row).
//
//   table  heading arrow, callsign (or the ICAO address), altitude, speed,
//          distance, seconds since last heard. Numbers are
//          right-aligned mono, units in text/secondary; rows not heard for
//          30 s are dimmed; the selected row uses accent/soft
//   radar  north up, range rings that grow with the farthest aircraft,
//          short trails, arrows along each track, callsign and altitude
//
// Selecting an aircraft in either highlights it in both. Altitude, speed and
// distance are in the units chosen in Settings (ui/Units.h).
//
// With the sky check on (online/OnlineService.h), received aircraft that
// adsb.lol also knows show their type after the callsign and their
// registration in the tooltip, and aircraft adsb.lol sees but this station
// doesn't receive are drawn on the radar as small grey rings: never
// selectable, never in the table, so the two never mix.
//
// With the map on (Settings › Online services), OpenStreetMap lies under the
// radar (MapLayer), credited in its bottom-right corner.

#pragma once

#include "decoders/adsb/AircraftStore.h"
#include "online/OnlineData.h"
#include "online/TileService.h"
#include "ui/MapLayer.h"
#include "ui/UiKit.h"
#include "ui/Units.h"

#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

namespace zarescope::ui {

class AircraftView {
public:
    // Draws into [pos, pos + size].
    // `online` is the sky check's answer, `routes` adsb.im's routes by
    // callsign; null when there are none.
    void draw(UiKit& ui, ImVec2 pos, ImVec2 size, const adsb::AircraftStore& store,
              UnitSystem units, const std::vector<online::NearbyAircraft>* online = nullptr,
              const std::map<std::string, online::Route>* routes = nullptr,
              online::TileService* tiles = nullptr);
    // True once after the map's credit was clicked (open the licence page).
    bool takeCreditClick() { return std::exchange(m_creditClicked, false); }

private:
    void drawTable(UiKit& ui, ImVec2 pos, ImVec2 size, const adsb::AircraftStore& store,
                   UnitSystem units);
    void drawRadar(UiKit& ui, ImVec2 pos, ImVec2 size, const adsb::AircraftStore& store,
                   UnitSystem units);

    std::optional<uint32_t> m_selected;
    MapLayer m_map;
    online::TileService* m_tiles = nullptr;  // this frame's; null with the map off
    bool m_creditClicked = false;
    // This frame's sky check, by ICAO address (empty without one).
    std::unordered_map<uint32_t, const online::NearbyAircraft*> m_online;
    const std::map<std::string, online::Route>* m_routes = nullptr;  // this frame's
    // A known route for this callsign, or null.
    const online::Route* routeOf(const std::string& callsign) const;
    // The tooltip's route lines ("" without a known route).
    std::string routeTip(UiKit& ui, const std::string& callsign) const;
};

}  // namespace zarescope::ui
