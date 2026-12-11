// SPDX-License-Identifier: GPL-3.0-or-later
//
// RdsView: what the FM station being listened to says about itself (RDS),
// as one row over the spectrum while the mode is wideband FM
// (docs/DECISIONS.md, 2026-12-11, RDS).
//
//   left    the station's name (Heading), its programme type (Label,
//           secondary), its radiotext (Body, secondary, clipped; the whole
//           text in the tooltip)
//   right   a chip while a traffic report is on air (live) or an alarm is
//           announced (warning), then the station's clock (mono/small)
//   before  "listening for the station's name"; after 15 s on one station
//           without RDS, why none may come
//   tooltip what RDS is, the station's code and its other frequencies
//
// MainWindow hands it every group the receiver decodes (add) and reads what
// changed to write the journal.

#pragma once

#include "decoders/rds/Station.h"
#include "device/Receiver.h"
#include "ui/UiKit.h"

#include <chrono>
#include <optional>
#include <string>

namespace zarescope::ui {

// The station's own time, "16:05": its clock's UTC plus the local offset it
// sends.
std::string stationClockText(const rds::ClockTime& clock);

class RdsView {
public:
    // The frequency being listened to, every frame (0 when not in wideband
    // FM): a new one forgets the station.
    void tunedTo(int64_t frequencyHz);
    // A group from the receiver. Groups for another frequency (still queued
    // from before a retune) are ignored. Returns true when the name or
    // radiotext changed (a journal update).
    bool add(const device::RdsMessage& message);

    // Draws the row at `origin`, `width` wide; returns the height used.
    float draw(UiKit& ui, ImVec2 origin, float width);

    [[nodiscard]] const rds::Station& station() const { return m_station; }
    [[nodiscard]] int64_t frequencyHz() const { return m_frequencyHz; }

private:
    rds::Station m_station;
    int64_t m_frequencyHz = 0;
    std::chrono::steady_clock::time_point m_since = std::chrono::steady_clock::now();
};

}  // namespace zarescope::ui
