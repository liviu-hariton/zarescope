// SPDX-License-Identifier: GPL-3.0-or-later
//
// rds::Station: what one FM station says about itself, built up from its
// RDS groups. Pure (no threads, no clock), so tests feed it groups directly.
//
// Read here (EN 50067 / IEC 62106 section 3; layouts checked against redsea's
// src/station.cc):
//   every group   PI (block A, or C' in version B), programme type, TP
//   0A / 0B       the station name (PS): 2 characters a group, 4 segments;
//                 TA, music/speech; 0A also carries alternative frequencies
//   2A / 2B       radiotext: 4 (2A) or 2 (2B) characters a group, 16
//                 segments, up to 64 (32) characters ending at 0x0D; a new
//                 text flips the A/B flag
//   4A            clock time: Modified Julian Day, UTC hour and minute, the
//                 local offset in half hours
// Traffic messages (TMC, group 8A) are left alone: some countries encrypt
// them, and Zarescope never decodes encrypted data.
//
// The name and radiotext are only shown once every segment of them has
// been heard, so a half-received text never appears; a station that
// changes its name every few seconds ("scrolling PS") shows each in turn.

#pragma once

#include "decoders/rds/Rds.h"

#include <chrono>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace zarescope::rds {

struct ClockTime {
    std::chrono::sys_seconds utc;  // whole minutes
    int localOffsetMinutes = 0;
};

class Station {
public:
    // Feeds one group. Returns true when something shown changed (nothing
    // shows until the station's code has been heard twice).
    bool add(const Group& group);
    void reset();

    [[nodiscard]] bool heard() const { return m_piCount >= 2; }  // PI seen twice
    [[nodiscard]] uint16_t pi() const { return m_pi; }
    [[nodiscard]] int pty() const { return m_pty; }  // 0…31, European list
    [[nodiscard]] bool trafficProgramme() const { return m_tp; }
    [[nodiscard]] bool trafficAnnouncement() const { return m_ta; }
    [[nodiscard]] const std::string& name() const { return m_name; }       // UTF-8, trimmed
    [[nodiscard]] const std::string& radiotext() const { return m_text; }  // UTF-8, trimmed
    [[nodiscard]] const std::optional<ClockTime>& clock() const { return m_clock; }
    [[nodiscard]] const std::vector<int64_t>& alternativeFrequencies() const { return m_af; }
    [[nodiscard]] uint64_t groups() const { return m_groups; }

private:
    void addName(const Group& g, bool& changed);
    void addRadiotext(const Group& g, bool versionB, bool& changed);
    void addClock(const Group& g, bool& changed);
    void addAlternatives(uint16_t codes, bool& changed);

    uint16_t m_pi = 0;
    int m_piCount = 0;
    int m_pty = 0;
    bool m_tp = false;
    bool m_ta = false;
    uint64_t m_groups = 0;

    std::array<uint8_t, 8> m_nameChars{};
    uint8_t m_nameSegments = 0;  // bit per segment heard since the last complete name
    std::string m_name;

    std::array<uint8_t, 64> m_textChars{};
    uint16_t m_textSegments = 0;
    int m_abFlag = -1;
    bool m_textB = false;  // the text being built came in 2B groups
    std::string m_text;

    std::optional<ClockTime> m_clock;
    std::vector<int64_t> m_af;
    bool m_afSkipNext = false;  // an LF/MF frequency follows: not FM, skip it
};

// The European programme-type names (EN 50067 annex F), in English: 0 is
// "No programme type". The UI translates them; this is for logs and tests.
const char* ptyName(int pty);

}  // namespace zarescope::rds
