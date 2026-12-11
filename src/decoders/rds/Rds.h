// SPDX-License-Identifier: GPL-3.0-or-later
//
// RDS (Radio Data System) data link: blocks, checkwords, block sync and the
// character set, plus an encoder for test signals.
//
// An FM station sends RDS at 1187.5 bit/s on a 57 kHz subcarrier. The bits
// come in groups of four 26-bit blocks: 16 data bits and a 10-bit checkword,
// to which one of five offset words (A, B, C, C', D) is added. The offset
// tells a receiver where a block sits in its group, so it can find the group
// boundaries in a bare bit stream (block sync) and check every block.
//
// Sources:
// - IEC 62106 / EN 50067:1998, annex B (checkword, offset words, error
//   correction) and annex E (the basic character table, "G0").
// - redsea by Oona Räisänen (MIT), src/block_sync.cc and src/text/
//   rdsstring.cc: offset words, syndromes, the 1–2 bit burst correction,
//   the three-detection sync rule and the character table were checked
//   against it. Our checkword uses the generator polynomial
//   g(x) = x¹⁰ + x⁸ + x⁷ + x⁵ + x⁴ + x³ + 1; a test checks that its blocks
//   pass redsea's parity-check matrix and give its syndromes.
//
// Receive only: the encoder exists to make test signals and demo recordings.

#pragma once

#include <array>
#include <cstdint>
#include <span>
#include <string>
#include <vector>

namespace zarescope::rds {

inline constexpr double kBitRate = 1187.5;         // bit/s
inline constexpr double kSubcarrierHz = 57'000.0;  // 3 × the 19 kHz pilot
inline constexpr int kBlockBits = 26;
inline constexpr int kGroupBits = 4 * kBlockBits;

// The offset words of EN 50067 table B.1, by position.
enum class Offset : uint8_t { A, B, C, CPrime, D };
inline constexpr std::array<uint16_t, 5> kOffsetWords{0x0FC, 0x198, 0x168, 0x350, 0x1B4};

// The 10-bit checkword of `data` before the offset: data · x¹⁰ mod g(x).
uint16_t checkword(uint16_t data);
// A whole block: data in bits 25…10, checkword + offset in bits 9…0.
uint32_t encodeBlock(uint16_t data, Offset offset);
// The remainder of a 26-bit block mod g(x): the offset word for an
// error-free block, anything else when bits are wrong.
uint16_t syndrome(uint32_t block);

// One group as received: four data words, which of them passed their
// check (bit i = block i), and whether block 3 carried C' (version B).
struct Group {
    std::array<uint16_t, 4> blocks{};
    uint8_t okMask = 0;
    bool cPrime = false;
    [[nodiscard]] bool ok(int block) const { return (okMask >> block & 1U) != 0; }
};

// Finds the group boundaries in the bit stream and checks each block. Bits
// go in one at a time; complete groups come out through `push`. Never
// allocates.
//
// Unsynced, every bit position is tried; sync is declared after three
// blocks whose offsets and distances agree (each a whole number of blocks
// after the one before, at most six apart). Synced, it checks a block every
// 26 bits, corrects a burst of one or two wrong bits, and drops sync when
// more than 42 of the last 50 blocks failed (redsea's limit).
class BlockSync {
public:
    BlockSync();

    // Feeds one bit. Returns true and fills `out` when a group ends.
    bool push(bool bit, Group& out);
    void reset();

    [[nodiscard]] bool synced() const { return m_synced; }
    [[nodiscard]] uint64_t blocksOk() const { return m_blocksOk; }
    [[nodiscard]] uint64_t blocksCorrected() const { return m_blocksCorrected; }
    [[nodiscard]] uint64_t blocksFailed() const { return m_blocksFailed; }

private:
    struct Pulse {
        uint64_t bit = 0;
        int block = 0;  // 0…3
    };
    void acceptBlock(int block, bool ok, uint16_t data, bool cPrime, Group& group, bool& done);

    std::array<uint32_t, 1024> m_corrections{};  // error syndrome → burst pattern
    uint32_t m_register = 0;
    uint64_t m_bits = 0;
    bool m_synced = false;
    uint64_t m_nextBlockBit = 0;  // synced: where the next block ends
    int m_nextBlock = 0;
    std::array<Pulse, 4> m_pulses{};
    size_t m_pulseCount = 0;
    std::array<bool, 50> m_recentFailed{};
    size_t m_recentPos = 0;
    int m_recentFailures = 0;
    Group m_group;
    bool m_groupStarted = false;
    uint64_t m_blocksOk = 0;
    uint64_t m_blocksCorrected = 0;
    uint64_t m_blocksFailed = 0;
};

// RDS characters (EN 50067 annex E, table G0) as UTF-8. Control codes and
// unassigned codes become spaces.
std::string toUtf8(std::span<const uint8_t> rdsChars);
// The RDS code for a character, for the encoder: ASCII as is (except the
// few G0 changes), the table's letters by their code, '?' otherwise.
std::vector<uint8_t> fromUtf8(std::string_view text);

// --- Encoder (test signals) --------------------------------------------------

struct StationInfo {
    uint16_t pi = 0;
    int pty = 0;
    bool tp = false;
    bool ta = false;
    std::string ps;  // up to 8 characters
    std::string rt;  // up to 64 characters
};

// Group 0A, segment 0…3: two characters of the station name.
Group psGroup(const StationInfo& station, int segment);
// Group 2A, segment 0…15: four characters of the radiotext; `abFlag`
// changes when the text does.
Group radiotextGroup(const StationInfo& station, int segment, bool abFlag);
// Group 4A: the clock, as UTC minutes and the local offset in half hours.
Group clockGroup(const StationInfo& station, int64_t mjd, int hour, int minute,
                 int offsetHalfHours);

// The 104 bits of a group, first bit first.
std::vector<uint8_t> groupBits(const Group& group);

// A repeating transmission for a test station: the name (4 groups), then
// the radiotext up to its end (with a carriage return), over and over.
// Returned differentially encoded (each bit is the previous one XOR the
// data bit), as the subcarrier carries it, and long enough to repeat
// seamlessly.
std::vector<uint8_t> demoTransmission(const StationInfo& station);

}  // namespace zarescope::rds
