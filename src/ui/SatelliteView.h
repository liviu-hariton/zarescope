// SPDX-License-Identifier: GPL-3.0-or-later
//
// SatelliteView: the Satellites tab (M4, DESIGN.md §5).
//
//   next-pass card   "NEXT PASS" caption in pass-imminent violet, the
//                    satellite, frequency and mode, a T−MM:SS countdown, a
//                    progress bar for the last 15 minutes before AOS, and
//                    three tiles: max elevation, AOS (time · azimuth), LOS
//   pass list        the next 48 hours: satellite, start (local time), max
//                    elevation, duration, direction
//   polar plot       the selected pass over the sky: rings at 0°, 30°, 60°,
//                    north up, east right; the track solid where flown and
//                    dotted where predicted; the satellite while it's up
//   TLE line         where the orbits came from and how old they are
//   SatNOGS line     (catalog check on) above it: whether SatNOGS DB lists the
//                    catalog's downlinks as active; a warning with its icon
//                    when one isn't, the other listed frequencies on hover
//   automation       (M5) above the list: the "record and decode passes
//                    automatically" switch, what it does, and whether
//                    SatDump is installed (with the install command if not)
//   antenna line     (antenna profile) at the foot of the card: whether the
//                    connected antenna suits the pass's satellite, and when
//                    it doesn't, the next step and "I've switched…"

#pragma once

#include "app/PassAutomation.h"
#include "online/OnlineService.h"
#include "sat/Orbit.h"
#include "sat/SatelliteService.h"
#include "ui/AntennaPanel.h"
#include "ui/UiKit.h"

#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace zarescope::ui {

// What the user asked for in the Satellites tab this frame.
struct SatelliteViewActions {
    std::optional<bool> autoRecord;  // the switch was flipped to this
    bool checkSatDump = false;
    // "I've switched…" on the card: the antennas that suit, to list first.
    std::optional<std::vector<std::string>> switchAntenna;
};

// What to say about the connected antenna for a satellite (by NORAD id).
using AntennaNoticeFor = std::function<std::optional<AntennaNotice>(uint32_t noradId)>;

class SatelliteView {
public:
    // `automation` is null when the app runs without pass automation.
    SatelliteViewActions draw(UiKit& ui, ImVec2 pos, ImVec2 size,
                              const sat::SatelliteSnapshot& snapshot,
                              const std::vector<sat::Satellite>& catalog,
                              const app::AutomationStatus* automation,
                              const online::CatalogState* catalogCheck = nullptr,
                              const AntennaNoticeFor& antennaNotice = {});

private:
    // Returns the height used.
    float drawAutomation(UiKit& ui, ImVec2 pos, float width, const app::AutomationStatus& status,
                         SatelliteViewActions& actions);
    void drawCard(UiKit& ui, ImVec2 pos, float width, const sat::PlannedPass& next,
                  const std::vector<sat::Satellite>& catalog, bool willRecord,
                  const std::optional<AntennaNotice>& antenna, SatelliteViewActions& actions);
    void drawPassList(UiKit& ui, ImVec2 pos, ImVec2 size, const sat::SatelliteSnapshot& snapshot);
    void drawPolar(UiKit& ui, ImVec2 pos, ImVec2 size, const sat::SatelliteSnapshot& snapshot);
    // The SatNOGS comparison, one line at `pos`.
    void drawCatalogCheck(UiKit& ui, ImVec2 pos, float width);

    // The selected pass (by satellite and AOS), and the propagator and
    // track computed for it.
    std::optional<std::pair<uint32_t, sat::Clock::time_point>> m_selected;
    std::unique_ptr<sat::Propagator> m_propagator;
    std::string m_propagatorLine1;
    std::vector<sat::LookAngle> m_track;
    std::optional<std::pair<uint32_t, sat::Clock::time_point>> m_trackFor;
    float m_cardHeight = 0.0F;  // measured when the card is drawn
    // This frame's catalog and SatNOGS answer (null when the check is off).
    const std::vector<sat::Satellite>* m_catalog = nullptr;
    const online::CatalogState* m_catalogCheck = nullptr;
};

// "T−04:32", or "T−1:04:32" from an hour; "T+…" once the time has passed.
std::string formatCountdown(std::chrono::seconds remaining);

}  // namespace zarescope::ui
