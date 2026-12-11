// SPDX-License-Identifier: GPL-3.0-or-later

#include "decoders/rds/Station.h"

#include <algorithm>
#include <array>

namespace zarescope::rds {

namespace {

std::string trimmed(std::string s) {
    while (!s.empty() && s.back() == ' ') {
        s.pop_back();
    }
    size_t start = 0;
    while (start < s.size() && s[start] == ' ') {
        ++start;
    }
    return s.substr(start);
}

}  // namespace

void Station::reset() { *this = Station{}; }

bool Station::add(const Group& g) {
    bool changed = false;
    // The station's code: block A, or C' in a version B group. A new code
    // means another station: start over.
    std::optional<uint16_t> pi;
    if (g.ok(0)) {
        pi = g.blocks[0];
    } else if (g.ok(2) && g.cPrime) {
        pi = g.blocks[2];
    }
    if (pi) {
        if (*pi != m_pi) {
            const bool wasHeard = heard();
            reset();
            m_pi = *pi;
            changed = wasHeard;
        }
        m_piCount = std::min(m_piCount + 1, 1000);
        changed = changed || m_piCount == 2;
    }
    if (!g.ok(1)) {
        return changed && heard();
    }
    ++m_groups;
    const uint16_t b = g.blocks[1];
    const int type = b >> 12;
    const bool versionB = (b >> 11 & 1U) != 0;
    const bool tp = (b >> 10 & 1U) != 0;
    const int pty = b >> 5 & 31;
    if (tp != m_tp || pty != m_pty) {
        m_tp = tp;
        m_pty = pty;
        changed = true;
    }
    switch (type) {
    case 0:
        addName(g, changed);
        if (!versionB && g.ok(2)) {
            addAlternatives(g.blocks[2], changed);
        }
        break;
    case 2: addRadiotext(g, versionB, changed); break;
    case 4:
        if (!versionB) {
            addClock(g, changed);
        }
        break;
    default: break;  // other groups (and TMC in 8A) are not read
    }
    return changed && heard();  // nothing shows before the station is heard
}

void Station::addName(const Group& g, bool& changed) {
    const uint16_t b = g.blocks[1];
    const bool ta = (b >> 4 & 1U) != 0;
    if (ta != m_ta) {
        m_ta = ta;
        changed = true;
    }
    if (!g.ok(3)) {
        return;
    }
    const size_t segment = b & 3U;
    m_nameChars[segment * 2] = static_cast<uint8_t>(g.blocks[3] >> 8);
    m_nameChars[segment * 2 + 1] = static_cast<uint8_t>(g.blocks[3] & 0xFF);
    m_nameSegments = static_cast<uint8_t>(m_nameSegments | 1U << segment);
    if (m_nameSegments == 0xF) {
        m_nameSegments = 0;
        std::string name = trimmed(toUtf8(m_nameChars));
        if (name != m_name) {
            m_name = std::move(name);
            changed = true;
        }
    }
}

void Station::addRadiotext(const Group& g, bool versionB, bool& changed) {
    const uint16_t b = g.blocks[1];
    const int ab = b >> 4 & 1;
    const size_t segment = b & 15U;
    if (ab != m_abFlag || versionB != m_textB) {
        // A new text: forget the segments of the old one (keep showing it
        // until the new one is complete).
        m_abFlag = ab;
        m_textB = versionB;
        m_textSegments = 0;
        m_textChars.fill(0x20);
    }
    const size_t perGroup = versionB ? 2 : 4;
    const size_t at = segment * perGroup;
    if (versionB) {
        if (!g.ok(3)) {
            return;
        }
        m_textChars[at] = static_cast<uint8_t>(g.blocks[3] >> 8);
        m_textChars[at + 1] = static_cast<uint8_t>(g.blocks[3] & 0xFF);
    } else {
        if (!g.ok(2) || !g.ok(3)) {
            return;
        }
        m_textChars[at] = static_cast<uint8_t>(g.blocks[2] >> 8);
        m_textChars[at + 1] = static_cast<uint8_t>(g.blocks[2] & 0xFF);
        m_textChars[at + 2] = static_cast<uint8_t>(g.blocks[3] >> 8);
        m_textChars[at + 3] = static_cast<uint8_t>(g.blocks[3] & 0xFF);
    }
    m_textSegments = static_cast<uint16_t>(m_textSegments | 1U << segment);

    // Complete when every segment up to the one with the end mark (or all
    // of them) has been heard.
    const size_t capacity = versionB ? 32 : 64;
    size_t length = capacity;
    for (size_t i = 0; i < capacity; ++i) {
        if (m_textChars[i] == 0x0D) {
            length = i;
            break;
        }
    }
    const size_t needed = std::max<size_t>(1, (length + perGroup - 1) / perGroup);
    const uint32_t neededMask = needed >= 16 ? 0xFFFFU : (1U << needed) - 1U;
    if ((m_textSegments & neededMask) != neededMask) {
        return;
    }
    std::string text = trimmed(toUtf8(std::span<const uint8_t>(m_textChars.data(), length)));
    if (text != m_text) {
        m_text = std::move(text);
        changed = true;
    }
}

void Station::addClock(const Group& g, bool& changed) {
    if (!g.ok(2) || !g.ok(3)) {
        return;
    }
    const uint16_t b = g.blocks[1];
    const uint16_t c = g.blocks[2];
    const uint16_t d = g.blocks[3];
    const int64_t mjd = static_cast<int64_t>(b & 3U) << 15 | (c >> 1);
    const int hour = (c & 1) << 4 | d >> 12;
    const int minute = d >> 6 & 63;
    const int halfHours = d & 31;
    const int offsetMinutes = ((d >> 5 & 1U) != 0 ? -30 : 30) * halfHours;
    if (hour > 23 || minute > 59 || halfHours > 28) {
        return;  // not a valid time (some stations send zeros)
    }
    // MJD 0 is 1858-11-17.
    using namespace std::chrono;
    const sys_days day = sys_days{year{1858} / November / 17} + days{mjd};
    const ClockTime clock{day + hours{hour} + minutes{minute}, offsetMinutes};
    if (!m_clock || m_clock->utc != clock.utc || m_clock->localOffsetMinutes != offsetMinutes) {
        m_clock = clock;
        changed = true;
    }
}

void Station::addAlternatives(uint16_t codes, bool& changed) {
    for (const int code : {codes >> 8, codes & 0xFF}) {
        if (m_afSkipNext) {
            m_afSkipNext = false;
            continue;
        }
        if (code == 250) {
            m_afSkipNext = true;  // the next code is an LF/MF frequency
        } else if (code >= 1 && code <= 204) {
            const int64_t hz = 87'500'000 + int64_t{100'000} * code;
            if (std::find(m_af.begin(), m_af.end(), hz) == m_af.end() && m_af.size() < 25) {
                m_af.insert(std::upper_bound(m_af.begin(), m_af.end(), hz), hz);
                changed = true;
            }
        }
        // 205 is a filler, 224 "no alternatives", 225…249 the count.
    }
}

const char* ptyName(int pty) {
    static constexpr std::array<const char*, 32> kNames{"No programme type",
                                                        "News",
                                                        "Current affairs",
                                                        "Information",
                                                        "Sport",
                                                        "Education",
                                                        "Drama",
                                                        "Culture",
                                                        "Science",
                                                        "Varied",
                                                        "Pop music",
                                                        "Rock music",
                                                        "Easy listening",
                                                        "Light classical",
                                                        "Serious classical",
                                                        "Other music",
                                                        "Weather",
                                                        "Finance",
                                                        "Children's programmes",
                                                        "Social affairs",
                                                        "Religion",
                                                        "Phone-in",
                                                        "Travel",
                                                        "Leisure",
                                                        "Jazz music",
                                                        "Country music",
                                                        "National music",
                                                        "Oldies music",
                                                        "Folk music",
                                                        "Documentary",
                                                        "Alarm test",
                                                        "Alarm"};
    return pty >= 0 && pty < 32 ? kNames[static_cast<size_t>(pty)] : "";
}

}  // namespace zarescope::rds
