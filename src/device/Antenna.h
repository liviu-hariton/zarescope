// SPDX-License-Identifier: GPL-3.0-or-later
//
// Antenna: the user's antennas and which one is connected now (M5).
//
// With one stick, one antenna is connected at a time, and an automatic pass
// recording on the wrong one comes out poor. The user lists their antennas
// (Settings) and says which is connected; this file holds the rules the app
// applies to that list, with no UI and no device in sight:
//
//   fitFor / adviseFor   does the connected antenna suit a satellite (or a
//                        preset)? The catalog names the antenna types that
//                        suit each satellite; an antenna suits when its
//                        type is one of them and the frequency lies in its
//                        useful range. "other" gets no verdict: Zarescope
//                        can't tell, so it never warns about it.
//   biasTeeAllowed       bias-tee is refused while the connected antenna is
//                        a short circuit for direct current (a QFH): its
//                        power would go straight into the short.
//
// The antenna types (names in EN and RO, default range, polarisation, DC
// short) come from resources/antenna_types.json (docs/FORMATS.md).

#pragma once

#include <cstdint>
#include <filesystem>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace zarescope::device {

// The type id that never gets a verdict (DECISIONS.md, 2026-12-11).
inline constexpr std::string_view kOtherAntennaType = "other";

enum class Polarisation { Vertical, Horizontal, Circular, Unknown };

std::string_view polarisationKey(Polarisation polarisation);  // "vertical", …
std::optional<Polarisation> parsePolarisation(std::string_view key);

struct AntennaType {
    std::string id;  // e.g. "qfh"
    std::string nameEn, nameRo;
    std::string noteEn, noteRo;
    // The useful range a new antenna of this type starts with. A type cut
    // for one frequency (a ground plane) has cutHz instead, and its range
    // is cutHz ± cutSpread.
    int64_t minHz = 0;
    int64_t maxHz = 0;
    int64_t cutHz = 0;
    double cutSpread = 0.0;
    Polarisation polarisation = Polarisation::Unknown;
    bool dcShort = false;

    [[nodiscard]] bool isCut() const { return cutHz > 0; }
};

std::optional<std::vector<AntennaType>> parseAntennaTypes(std::string_view json,
                                                          std::string& error);
std::optional<std::vector<AntennaType>> loadAntennaTypes(const std::filesystem::path& path,
                                                         std::string& error);
const AntennaType* findAntennaType(std::span<const AntennaType> types, std::string_view id);

struct Antenna {
    std::string id;    // stable within the profile, e.g. "a3"
    std::string name;  // the user's, e.g. "QFH on the roof"
    std::string type;  // an AntennaType id
    int64_t minHz = 0;
    int64_t maxHz = 0;
    int64_t cutHz = 0;  // types cut for one frequency; 0 otherwise
    Polarisation polarisation = Polarisation::Unknown;
    bool dcShort = false;
    bool operator==(const Antenna&) const = default;
};

// A new antenna of `type`, with the type's defaults. `cutHz` (0 = the
// type's) only matters for a type cut for one frequency.
Antenna makeAntenna(const AntennaType& type, std::string id, std::string name, int64_t cutHz = 0);
// The range for a cut type around `cutHz`.
void applyCut(Antenna& antenna, const AntennaType& type, int64_t cutHz);

struct AntennaProfile {
    std::vector<Antenna> antennas;
    std::string connected;  // an antenna id; empty = none said

    // Nullptr when nothing is connected (or the id is stale).
    [[nodiscard]] const Antenna* connectedAntenna() const;
    [[nodiscard]] const Antenna* find(std::string_view id) const;
    // An id not used yet: "a1", "a2", …
    [[nodiscard]] std::string nextId() const;
    // Off: no antennas listed, so nothing is checked.
    [[nodiscard]] bool empty() const { return antennas.empty(); }
    bool operator==(const AntennaProfile&) const = default;
};

// How an antenna fits something to receive.
enum class Fit {
    Suits,       // its type is listed and the frequency is in its range
    WrongType,   // its type isn't one of the listed ones
    OutOfRange,  // the right type, but the frequency is outside its range
    Unknown,     // "other": no verdict
};

// `types`: the antenna types that suit (the catalog's, or a preset's).
// An empty list means anything goes: Suits.
Fit fitFor(const Antenna& antenna, std::span<const std::string> types, int64_t frequencyHz);

struct AntennaAdvice {
    bool checked = false;                // false: no profile, or nothing to check against
    const Antenna* connected = nullptr;  // nullptr: the user hasn't said
    std::optional<Fit> fit;              // the connected antenna's
    // The user's antennas that would suit, best first (in their order).
    std::vector<const Antenna*> alternatives;
    // True when the user should hear about it: an antenna is connected and
    // it doesn't suit (WrongType or OutOfRange), or none is said.
    [[nodiscard]] bool warn() const {
        return checked && (connected == nullptr ||
                           (fit && (*fit == Fit::WrongType || *fit == Fit::OutOfRange)));
    }
};

// What to tell the user before receiving `frequencyHz` with `types`
// suiting. Pointers point into `profile`.
AntennaAdvice adviseFor(const AntennaProfile& profile, std::span<const std::string> types,
                        int64_t frequencyHz);

// Bias-tee may be turned on: false while the connected antenna is a DC short.
bool biasTeeAllowed(const AntennaProfile& profile);

// The antenna written with a recording, a pass and its journal row.
struct AntennaLabel {
    std::string name;
    std::string type;
    bool operator==(const AntennaLabel&) const = default;
};
std::optional<AntennaLabel> connectedLabel(const AntennaProfile& profile);

}  // namespace zarescope::device
