// SPDX-License-Identifier: GPL-3.0-or-later

#include "decoders/rds/Rds.h"

#include <algorithm>
#include <cstdlib>

namespace zarescope::rds {

namespace {

constexpr uint32_t kPolynomial = 0x5B9;  // x¹⁰ + x⁸ + x⁷ + x⁵ + x⁴ + x³ + 1
constexpr uint32_t kBlockMask = (1U << kBlockBits) - 1;
constexpr int kMaxFailuresIn50 = 42;

// Reduces a value of up to 26 bits mod g(x).
uint16_t reduce(uint32_t value) {
    for (int bit = kBlockBits - 1; bit >= 10; --bit) {
        if ((value >> bit & 1U) != 0) {
            value ^= kPolynomial << (bit - 10);
        }
    }
    return static_cast<uint16_t>(value & 0x3FF);
}

uint16_t offsetWord(Offset offset) { return kOffsetWords[static_cast<size_t>(offset)]; }

// EN 50067 annex E, table G0, codes 0x80…0xFF (checked against redsea).
constexpr std::array<const char*, 128> kUpperHalf{
    "á", "à", "é", "è", "í", "ì", "ó", "ò", "ú", "ù", "Ñ", "Ç", "Ş", "β", "¡", "Ĳ", "â", "ä", "ê",
    "ë", "î", "ï", "ô", "ö", "û", "ü", "ñ", "ç", "ş", "ǧ", "ı", "ĳ", "ª", "α", "©", "‰", "Ǧ", "ě",
    "ň", "ő", "π", "€", "£", "$", "←", "↑", "→", "↓", "º", "¹", "²", "³", "±", "İ", "ń", "ű", "µ",
    "¿", "÷", "°", "¼", "½", "¾", "§", "Á", "À", "É", "È", "Í", "Ì", "Ó", "Ò", "Ú", "Ù", "Ř", "Č",
    "Š", "Ž", "Ð", "Ŀ", "Â", "Ä", "Ê", "Ë", "Î", "Ï", "Ô", "Ö", "Û", "Ü", "ř", "č", "š", "ž", "đ",
    "ŀ", "Ã", "Å", "Æ", "Œ", "ŷ", "Ý", "Õ", "Ø", "Þ", "Ŋ", "Ŕ", "Ć", "Ś", "Ź", "Ŧ", "ð", "ã", "å",
    "æ", "œ", "ŵ", "ý", "õ", "ø", "þ", "ŋ", "ŕ", "ć", "ś", "ź", "ŧ", " ",
};

// The lower half's differences from ASCII.
const char* lowerHalf(uint8_t code) {
    switch (code) {
    case 0x24: return "¤";
    case 0x5E: return "―";
    case 0x60: return "‖";
    case 0x7E: return "¯";
    default: return nullptr;
    }
}

}  // namespace

uint16_t checkword(uint16_t data) { return reduce(static_cast<uint32_t>(data) << 10); }

uint32_t encodeBlock(uint16_t data, Offset offset) {
    return static_cast<uint32_t>(data) << 10 | (checkword(data) ^ offsetWord(offset));
}

uint16_t syndrome(uint32_t block) { return reduce(block & kBlockMask); }

// --- Block sync -----------------------------------------------------------------

BlockSync::BlockSync() {
    // Bursts of one or two bits anywhere in a block (EN 50067 B.2.2; redsea
    // corrects the same). Each has its own syndrome: the code corrects any
    // burst up to 10 bits uniquely.
    for (const uint32_t pattern : {1U, 3U}) {
        for (int shift = 0; shift < kBlockBits; ++shift) {
            const uint32_t error = (pattern << shift) & kBlockMask;
            if (error == 0 || (pattern == 3U && shift == kBlockBits - 1)) {
                continue;
            }
            m_corrections[syndrome(error)] = error;
        }
    }
}

void BlockSync::reset() {
    m_register = 0;
    m_bits = 0;
    m_synced = false;
    m_pulseCount = 0;
    m_recentFailed.fill(false);
    m_recentPos = 0;
    m_recentFailures = 0;
    m_groupStarted = false;
}

bool BlockSync::push(bool bit, Group& out) {
    m_register = ((m_register << 1) | (bit ? 1U : 0U)) & kBlockMask;
    ++m_bits;
    bool done = false;

    if (!m_synced) {
        if (m_bits < static_cast<uint64_t>(kBlockBits)) {
            return false;
        }
        const uint16_t s = syndrome(m_register);
        int block = -1;
        bool cPrime = false;
        for (size_t o = 0; o < kOffsetWords.size(); ++o) {
            if (s == kOffsetWords[o]) {
                const auto offset = static_cast<Offset>(o);
                block = offset == Offset::A   ? 0
                        : offset == Offset::B ? 1
                        : offset == Offset::D ? 3
                                              : 2;
                cPrime = offset == Offset::CPrime;
                break;
            }
        }
        if (block < 0) {
            return false;
        }
        // Can `b` be a block that follows `a` in the same stream?
        const auto follows = [](const Pulse& a, const Pulse& b) {
            if (b.bit <= a.bit) {
                return false;
            }
            const uint64_t distance = b.bit - a.bit;
            if (distance % kBlockBits != 0 || distance / kBlockBits > 6) {
                return false;
            }
            return static_cast<int>((a.block + distance / kBlockBits) % 4) == b.block;
        };
        const Pulse pulse{m_bits, block};
        bool found = false;
        const size_t count = std::min(m_pulseCount, m_pulses.size());
        for (size_t i = 0; i < count && !found; ++i) {
            if (!follows(m_pulses[i], pulse)) {
                continue;
            }
            for (size_t j = 0; j < count; ++j) {
                if (j != i && follows(m_pulses[j], m_pulses[i])) {
                    found = true;
                    break;
                }
            }
        }
        m_pulses[m_pulseCount % m_pulses.size()] = pulse;
        ++m_pulseCount;
        if (found) {
            m_synced = true;
            m_nextBlockBit = m_bits + kBlockBits;
            m_nextBlock = (block + 1) % 4;
            m_recentFailed.fill(false);
            m_recentFailures = 0;
            m_groupStarted = false;
            acceptBlock(block, true, static_cast<uint16_t>(m_register >> 10), cPrime, out, done);
        }
        return done;
    }

    if (m_bits != m_nextBlockBit) {
        return false;
    }
    const int block = m_nextBlock;
    m_nextBlockBit += kBlockBits;
    m_nextBlock = (block + 1) % 4;

    // The offsets this position may carry: C or C' for the third block.
    std::array<Offset, 2> candidates{};
    size_t candidateCount = 1;
    switch (block) {
    case 0: candidates[0] = Offset::A; break;
    case 1: candidates[0] = Offset::B; break;
    case 2:
        // Block B's version bit says which: C (version A) or C' (B). Only
        // without a good block B are both tried, which doubles the chance
        // of taking a damaged block for a correctable one.
        if (m_groupStarted && m_group.ok(1)) {
            candidates[0] = (m_group.blocks[1] >> 11 & 1U) != 0 ? Offset::CPrime : Offset::C;
        } else {
            candidates = {Offset::C, Offset::CPrime};
            candidateCount = 2;
        }
        break;
    default: candidates[0] = Offset::D; break;
    }
    const uint16_t s = syndrome(m_register);
    bool ok = false;
    bool corrected = false;
    bool cPrime = false;
    uint32_t value = m_register;
    for (size_t c = 0; c < candidateCount && !ok; ++c) {
        if (s == offsetWord(candidates[c])) {
            ok = true;
            cPrime = candidates[c] == Offset::CPrime;
        }
    }
    for (size_t c = 0; c < candidateCount && !ok; ++c) {
        const uint32_t error = m_corrections[s ^ offsetWord(candidates[c])];
        if (error != 0) {
            value ^= error;
            ok = true;
            corrected = true;
            cPrime = candidates[c] == Offset::CPrime;
        }
    }
    if (ok) {
        ++(corrected ? m_blocksCorrected : m_blocksOk);
    } else {
        ++m_blocksFailed;
    }
    // The failure window: too many failures means the sync was false or lost.
    m_recentFailures += (ok ? 0 : 1) - (m_recentFailed[m_recentPos] ? 1 : 0);
    m_recentFailed[m_recentPos] = !ok;
    m_recentPos = (m_recentPos + 1) % m_recentFailed.size();
    acceptBlock(block, ok, static_cast<uint16_t>(value >> 10), cPrime, out, done);
    if (m_recentFailures > kMaxFailuresIn50) {
        m_synced = false;
        m_pulseCount = 0;
        m_groupStarted = false;
    }
    return done;
}

void BlockSync::acceptBlock(int block, bool ok, uint16_t data, bool cPrime, Group& group,
                            bool& done) {
    if (block == 0) {
        m_group = Group{};
        m_groupStarted = true;
    }
    if (!m_groupStarted) {
        return;
    }
    if (ok) {
        m_group.blocks[static_cast<size_t>(block)] = data;
        m_group.okMask = static_cast<uint8_t>(m_group.okMask | (1U << block));
        if (block == 2) {
            m_group.cPrime = cPrime;
        }
    }
    if (block == 3) {
        group = m_group;
        done = true;
        m_groupStarted = false;
    }
}

// --- Characters -----------------------------------------------------------------

std::string toUtf8(std::span<const uint8_t> rdsChars) {
    std::string out;
    out.reserve(rdsChars.size());
    for (const uint8_t code : rdsChars) {
        if (code >= 0x80) {
            out += kUpperHalf[code - 0x80];
        } else if (const char* special = lowerHalf(code)) {
            out += special;
        } else if (code < 0x20 || code == 0x7F) {
            out += ' ';
        } else {
            out += static_cast<char>(code);
        }
    }
    return out;
}

std::vector<uint8_t> fromUtf8(std::string_view text) {
    std::vector<uint8_t> out;
    size_t i = 0;
    while (i < text.size()) {
        const auto lead = static_cast<uint8_t>(text[i]);
        const size_t length = lead < 0x80 ? 1 : lead < 0xE0 ? 2 : lead < 0xF0 ? 3 : 4;
        const std::string_view ch = text.substr(i, length);
        i += length;
        if (length == 1) {
            // ASCII, except the four codes G0 gives other characters; '$'
            // has its own code in the upper half.
            out.push_back(lowerHalf(lead) != nullptr ? static_cast<uint8_t>('?') : lead);
            if (lead == '$') {
                out.back() = 0xAB;
            }
            continue;
        }
        uint8_t code = '?';
        for (size_t c = 0; c < kUpperHalf.size(); ++c) {
            if (ch == kUpperHalf[c]) {
                code = static_cast<uint8_t>(0x80 + c);
                break;
            }
        }
        out.push_back(code);
    }
    return out;
}

// --- Encoder ----------------------------------------------------------------------

namespace {

uint16_t blockB(const StationInfo& station, int groupType, int low5) {
    return static_cast<uint16_t>(groupType << 12 | (station.tp ? 1 : 0) << 10 |
                                 (station.pty & 31) << 5 | (low5 & 31));
}

uint16_t charPair(const std::vector<uint8_t>& chars, size_t at) {
    const auto get = [&](size_t i) -> uint16_t { return i < chars.size() ? chars[i] : 0x20; };
    return static_cast<uint16_t>(get(at) << 8 | get(at + 1));
}

}  // namespace

Group psGroup(const StationInfo& station, int segment) {
    std::vector<uint8_t> chars = fromUtf8(station.ps);
    chars.resize(8, 0x20);
    Group g;
    // Block B: TA, music (1), decoder-information bit 0, the segment.
    g.blocks = {station.pi, blockB(station, 0, (station.ta ? 1 : 0) << 4 | 1 << 3 | (segment & 3)),
                0xE0CD,  // alternative frequencies: "none" and a filler
                charPair(chars, static_cast<size_t>(segment & 3) * 2)};
    g.okMask = 0xF;
    return g;
}

Group radiotextGroup(const StationInfo& station, int segment, bool abFlag) {
    std::vector<uint8_t> chars = fromUtf8(station.rt);
    if (chars.size() > 64) {
        chars.resize(64);
    }
    if (chars.size() < 64) {
        chars.push_back(0x0D);  // end of text
    }
    const size_t at = static_cast<size_t>(segment & 15) * 4;
    Group g;
    g.blocks = {station.pi, blockB(station, 2, (abFlag ? 1 : 0) << 4 | (segment & 15)),
                charPair(chars, at), charPair(chars, at + 2)};
    g.okMask = 0xF;
    return g;
}

Group clockGroup(const StationInfo& station, int64_t mjd, int hour, int minute,
                 int offsetHalfHours) {
    Group g;
    g.blocks = {station.pi, blockB(station, 4, static_cast<int>(mjd >> 15 & 3)),
                static_cast<uint16_t>((mjd & 0x7FFF) << 1 | (hour >> 4 & 1)),
                static_cast<uint16_t>((hour & 15) << 12 | (minute & 63) << 6 |
                                      (offsetHalfHours < 0 ? 1 : 0) << 5 |
                                      (std::abs(offsetHalfHours) & 31))};
    g.okMask = 0xF;
    return g;
}

std::vector<uint8_t> groupBits(const Group& group) {
    std::vector<uint8_t> bits;
    bits.reserve(kGroupBits);
    const std::array<Offset, 4> offsets{Offset::A, Offset::B,
                                        group.cPrime ? Offset::CPrime : Offset::C, Offset::D};
    for (size_t b = 0; b < 4; ++b) {
        const uint32_t block = encodeBlock(group.blocks[b], offsets[b]);
        for (int bit = kBlockBits - 1; bit >= 0; --bit) {
            bits.push_back(static_cast<uint8_t>(block >> bit & 1U));
        }
    }
    return bits;
}

std::vector<uint8_t> demoTransmission(const StationInfo& station) {
    std::vector<Group> groups;
    for (int segment = 0; segment < 4; ++segment) {
        groups.push_back(psGroup(station, segment));
    }
    const size_t rtChars = std::min<size_t>(fromUtf8(station.rt).size() + 1, 64);
    const int rtSegments = static_cast<int>((rtChars + 3) / 4);
    for (int segment = 0; segment < rtSegments; ++segment) {
        groups.push_back(radiotextGroup(station, segment, false));
    }
    std::vector<uint8_t> data;
    for (const Group& g : groups) {
        const std::vector<uint8_t> bits = groupBits(g);
        data.insert(data.end(), bits.begin(), bits.end());
    }
    // Differential encoding carries a state from bit to bit: with an odd
    // number of ones the state flips each cycle, so two cycles repeat.
    if (std::count(data.begin(), data.end(), uint8_t{1}) % 2 != 0) {
        const std::vector<uint8_t> once = data;
        data.insert(data.end(), once.begin(), once.end());
    }
    std::vector<uint8_t> encoded(data.size());
    uint8_t state = 0;
    for (size_t i = 0; i < data.size(); ++i) {
        state ^= data[i];
        encoded[i] = state;
    }
    return encoded;
}

}  // namespace zarescope::rds
