// SPDX-License-Identifier: GPL-3.0-or-later
//
// The antenna profile (M5): the antenna types file, the rule that says
// whether an antenna suits a satellite or a preset, bias-tee refused on an
// antenna that shorts DC, and the profile kept in settings.json and in a
// recording's sidecar.

#include "app/Settings.h"
#include "device/Antenna.h"
#include "device/IqMetadata.h"
#include "device/Presets.h"
#include "sat/SatCatalog.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <string>
#include <vector>

using namespace zarescope;
using device::Antenna;
using device::AntennaProfile;
using device::Fit;

namespace {

std::vector<device::AntennaType> shippedTypes() {
    std::string error;
    auto types = device::loadAntennaTypes(ZARESCOPE_ANTENNA_TYPES_FILE, error);
    INFO(error);
    REQUIRE(types);
    return *types;
}

const device::AntennaType& type(const std::vector<device::AntennaType>& types,
                                std::string_view id) {
    const device::AntennaType* found = device::findAntennaType(types, id);
    REQUIRE(found != nullptr);
    return *found;
}

sat::Satellite shippedMeteor() {
    std::string error;
    const auto catalog = sat::loadCatalog(ZARESCOPE_SAT_CATALOG_FILE, error);
    INFO(error);
    REQUIRE(catalog);
    const auto it = std::ranges::find(*catalog, 59051U, &sat::Satellite::noradId);
    REQUIRE(it != catalog->end());
    return *it;
}

// A profile with one antenna of each listed type, ids a1, a2, …
AntennaProfile profileOf(const std::vector<device::AntennaType>& types,
                         std::initializer_list<std::string_view> ids) {
    AntennaProfile profile;
    for (const std::string_view id : ids) {
        const device::AntennaType& t = type(types, id);
        profile.antennas.push_back(device::makeAntenna(t, profile.nextId(), t.nameEn));
    }
    return profile;
}

}  // namespace

TEST_CASE("antenna types: the shipped file parses, with EN and RO names") {
    const auto types = shippedTypes();
    for (const char* id : {"discone", "qfh", "v-dipole", "ground-plane", "kit-dipole", "other"}) {
        CAPTURE(id);
        const device::AntennaType& t = type(types, id);
        CHECK_FALSE(t.nameEn.empty());
        CHECK_FALSE(t.nameRo.empty());
        CHECK_FALSE(t.noteEn.empty());
        CHECK_FALSE(t.noteRo.empty());
    }
    // Only the QFH shorts DC (each loop joins the centre conductor to the braid).
    for (const auto& t : types) {
        CAPTURE(t.id);
        CHECK(t.dcShort == (t.id == "qfh"));
    }
    CHECK(type(types, "qfh").polarisation == device::Polarisation::Circular);
    CHECK(type(types, "discone").polarisation == device::Polarisation::Vertical);
    // The ground plane is cut for a frequency (1090 MHz by default).
    CHECK(type(types, "ground-plane").isCut());
    CHECK(type(types, "ground-plane").cutHz == 1'090'000'000);
}

TEST_CASE("antenna types: broken files are refused with a reason") {
    std::string error;
    CHECK_FALSE(device::parseAntennaTypes("not json", error));
    CHECK_FALSE(error.empty());
    error.clear();
    CHECK_FALSE(device::parseAntennaTypes(R"({"zarescopeAntennaTypes": 2, "types": []})", error));
    CHECK(error.find("version") != std::string::npos);
    const auto entry = [](std::string_view id, std::string_view extra) {
        return std::string(R"({"id": ")") + std::string(id) +
               R"(", "name": {"en": "A", "ro": "A"}, "note": {"en": "n", "ro": "n"},
                   "polarisation": "vertical", "dcShort": false, )" +
               std::string(extra) + "}";
    };
    const auto file = [](const std::vector<std::string>& entries) {
        std::string text = R"({"zarescopeAntennaTypes": 1, "types": [)";
        for (size_t i = 0; i < entries.size(); ++i) {
            text += (i > 0 ? "," : "") + entries[i];
        }
        return text + "]}";
    };
    const std::string other = entry("other", R"("minHz": 24000000, "maxHz": 1766000000)");
    // Without "other" there's no type that gets no verdict.
    CHECK_FALSE(
        device::parseAntennaTypes(file({entry("discone", R"("minHz": 1, "maxHz": 2)")}), error));
    CHECK(error.find("other") != std::string::npos);
    // A duplicate id, an empty range, a cut type without a spread.
    CHECK_FALSE(device::parseAntennaTypes(file({other, other}), error));
    CHECK_FALSE(
        device::parseAntennaTypes(file({other, entry("x", R"("minHz": 5, "maxHz": 5)")}), error));
    CHECK_FALSE(device::parseAntennaTypes(file({other, entry("gp", R"("cutHz": 100)")}), error));
    CHECK(device::parseAntennaTypes(
        file({other, entry("gp", R"("cutHz": 100000000, "cutSpread": 0.1)")}), error));
}

TEST_CASE("antenna: a new one starts from its type; a ground plane from its cut") {
    const auto types = shippedTypes();
    const Antenna qfh = device::makeAntenna(type(types, "qfh"), "a1", "Roof QFH");
    CHECK(qfh.type == "qfh");
    CHECK(qfh.dcShort);
    CHECK(qfh.minHz <= 137'900'000);
    CHECK(qfh.maxHz >= 137'900'000);

    const device::AntennaType& gpType = type(types, "ground-plane");
    Antenna gp = device::makeAntenna(gpType, "a2", "GP");
    CHECK(gp.cutHz == 1'090'000'000);
    CHECK(gp.minHz == 981'000'000);  // 10 % either side
    CHECK(gp.maxHz == 1'199'000'000);
    device::applyCut(gp, gpType, 125'000'000);  // cut for air traffic instead
    CHECK(gp.minHz == 112'500'000);
    CHECK(gp.maxHz == 137'500'000);
}

TEST_CASE("compatibility: Meteor suits a QFH or a V-dipole, not a vertical antenna") {
    const auto types = shippedTypes();
    const sat::Satellite meteor = shippedMeteor();
    const auto suits = meteor.antennaTypes;
    REQUIRE(suits == std::vector<std::string>{"qfh", "v-dipole"});
    const int64_t f = meteor.downlinks.front().frequencyHz;

    const auto fitOf = [&](std::string_view id) {
        return device::fitFor(device::makeAntenna(type(types, id), "a1", "x"), suits, f);
    };
    CHECK(fitOf("qfh") == Fit::Suits);
    CHECK(fitOf("v-dipole") == Fit::Suits);
    // Vertical antennas hear least overhead, where the best passes are.
    CHECK(fitOf("discone") == Fit::WrongType);
    CHECK(fitOf("ground-plane") == Fit::WrongType);
    CHECK(fitOf("kit-dipole") == Fit::WrongType);
    // "other": no verdict, so never a warning.
    CHECK(fitOf("other") == Fit::Unknown);

    // The right type, but cut for somewhere else.
    Antenna wrongBand = device::makeAntenna(type(types, "v-dipole"), "a1", "x");
    wrongBand.minHz = 400'000'000;
    wrongBand.maxHz = 470'000'000;
    CHECK(device::fitFor(wrongBand, suits, f) == Fit::OutOfRange);

    // A satellite that names no types: any type goes, the range still counts.
    CHECK(device::fitFor(device::makeAntenna(type(types, "discone"), "a1", "x"), {}, f) ==
          Fit::Suits);
    CHECK(device::fitFor(wrongBand, {}, f) == Fit::OutOfRange);
}

TEST_CASE("advice: who is warned before a pass, and what they can switch to") {
    const auto types = shippedTypes();
    const sat::Satellite meteor = shippedMeteor();
    const int64_t f = meteor.downlinks.front().frequencyHz;

    // No antennas listed: the profile is off, nothing is checked.
    CHECK_FALSE(device::adviseFor({}, meteor.antennaTypes, f).checked);
    CHECK_FALSE(device::adviseFor({}, meteor.antennaTypes, f).warn());

    AntennaProfile profile = profileOf(types, {"discone", "qfh", "v-dipole", "other"});
    // None said: warned, with every antenna that suits to pick from.
    auto advice = device::adviseFor(profile, meteor.antennaTypes, f);
    CHECK(advice.checked);
    CHECK(advice.warn());
    CHECK(advice.connected == nullptr);
    REQUIRE(advice.alternatives.size() == 2);
    CHECK(advice.alternatives[0]->type == "qfh");
    CHECK(advice.alternatives[1]->type == "v-dipole");

    // The discone connected: warned (wrong type), the QFH and V-dipole offered.
    profile.connected = "a1";
    advice = device::adviseFor(profile, meteor.antennaTypes, f);
    CHECK(advice.warn());
    CHECK(advice.fit == Fit::WrongType);
    CHECK(advice.alternatives.size() == 2);

    // The QFH connected: no warning; the V-dipole is the other that suits.
    profile.connected = "a2";
    advice = device::adviseFor(profile, meteor.antennaTypes, f);
    CHECK_FALSE(advice.warn());
    CHECK(advice.fit == Fit::Suits);
    REQUIRE(advice.alternatives.size() == 1);
    CHECK(advice.alternatives[0]->type == "v-dipole");

    // "other" connected: a line, never a warning.
    profile.connected = "a4";
    advice = device::adviseFor(profile, meteor.antennaTypes, f);
    CHECK(advice.fit == Fit::Unknown);
    CHECK_FALSE(advice.warn());

    // A stale id counts as none said.
    profile.connected = "a9";
    CHECK(device::adviseFor(profile, meteor.antennaTypes, f).connected == nullptr);
}

TEST_CASE("advice: Discover's presets name the antennas that suit them") {
    const auto types = shippedTypes();
    std::string error;
    const auto presets = device::loadPresets(ZARESCOPE_PRESETS_FILE, error);
    INFO(error);
    REQUIRE(presets);
    const auto preset = [&](std::string_view id) {
        const auto it = std::ranges::find(*presets, id, &device::Preset::id);
        REQUIRE(it != presets->end());
        return *it;
    };
    for (const auto& p : *presets) {
        CAPTURE(p.id);
        CHECK_FALSE(p.antennaTypes.empty());
        for (const std::string& id : p.antennaTypes) {
            CHECK(device::findAntennaType(types, id) != nullptr);
        }
    }
    AntennaProfile profile = profileOf(types, {"qfh", "discone", "ground-plane"});
    profile.connected = "a1";  // the QFH
    // FM with the QFH connected: the discone is the one to connect.
    const auto fm = preset("fm-broadcast");
    auto advice = device::adviseFor(profile, fm.antennaTypes, fm.frequencyHz);
    CHECK(advice.fit == Fit::WrongType);
    REQUIRE_FALSE(advice.alternatives.empty());
    CHECK(advice.alternatives.front()->type == "discone");
    // ADS-B: the 1090 MHz ground plane and the discone both suit.
    const auto adsb = preset("adsb");
    advice = device::adviseFor(profile, adsb.antennaTypes, adsb.frequencyHz);
    CHECK(advice.alternatives.size() == 2);
    // Meteor with the QFH connected: it suits.
    const auto meteor = preset("meteor");
    CHECK(device::adviseFor(profile, meteor.antennaTypes, meteor.frequencyHz).fit == Fit::Suits);
}

TEST_CASE("bias-tee: refused while an antenna that shorts DC is connected") {
    const auto types = shippedTypes();
    AntennaProfile profile = profileOf(types, {"qfh", "discone"});
    CHECK(device::biasTeeAllowed(profile));  // none said: the usual warning applies
    profile.connected = "a1";
    CHECK_FALSE(device::biasTeeAllowed(profile));  // the QFH
    profile.connected = "a2";
    CHECK(device::biasTeeAllowed(profile));  // the discone
    // The user's own word counts: an "other" antenna marked as a DC short.
    Antenna mine = device::makeAntenna(type(types, "other"), "a3", "Loop");
    mine.dcShort = true;
    profile.antennas.push_back(mine);
    profile.connected = "a3";
    CHECK_FALSE(device::biasTeeAllowed(profile));
    CHECK(device::biasTeeAllowed({}));
}

TEST_CASE("settings: the antenna profile round-trips, and bad entries are dropped") {
    const auto types = shippedTypes();
    app::Settings settings;
    settings.antennas = profileOf(types, {"qfh", "ground-plane"});
    settings.antennas.antennas[0].name = "QFH pe acoperiș";
    settings.antennas.connected = "a2";
    std::string warning;
    const app::Settings back = app::parseSettings(app::settingsToJson(settings), warning);
    CHECK(warning.empty());
    CHECK(back.antennas == settings.antennas);
    CHECK(back == settings);

    // An entry without a range, a duplicate id, a stale connected id.
    const std::string text = R"({"antennas": [
        {"id": "a1", "name": "ok", "type": "discone", "minHz": 88000000, "maxHz": 1300000000},
        {"id": "a2", "name": "no range", "type": "qfh"},
        {"id": "a1", "name": "twice", "type": "qfh", "minHz": 1, "maxHz": 2},
        "not an object"
    ], "connectedAntenna": "a2"})";
    const app::Settings partial = app::parseSettings(text, warning);
    REQUIRE(partial.antennas.antennas.size() == 1);
    CHECK(partial.antennas.antennas[0].name == "ok");
    CHECK(partial.antennas.connected.empty());
    CHECK(warning.find("antennas") != std::string::npos);

    // Older settings files have no profile: it is off.
    CHECK(app::parseSettings(R"({"theme": "light"})", warning).antennas.empty());
}

TEST_CASE("sidecar: the connected antenna is kept with the recording") {
    device::IqMetadata metadata;
    metadata.centerFrequencyHz = 137'900'000;
    metadata.sampleRateSps = 1'024'000;
    metadata.antenna = device::AntennaLabel{.name = "Roof QFH", .type = "qfh"};
    std::string error;
    const auto back = device::metadataFromJson(device::toJson(metadata), error);
    INFO(error);
    REQUIRE(back);
    REQUIRE(back->antenna);
    CHECK(*back->antenna == *metadata.antenna);
    // None said: no key at all, and none read back.
    metadata.antenna.reset();
    const std::string json = device::toJson(metadata);
    CHECK(json.find("antenna") == std::string::npos);
    CHECK_FALSE(device::metadataFromJson(json, error)->antenna);
}

TEST_CASE("catalog: antennaTypes is optional") {
    std::string error;
    const auto catalog = sat::parseCatalog(R"({"zarescopeCatalog": 1, "satellites": [
        {"noradId": 1, "name": "A", "downlinks": [{"frequencyHz": 137100000, "mode": "lrpt"}]},
        {"noradId": 2, "name": "B", "downlinks": [{"frequencyHz": 137100000, "mode": "lrpt"}],
         "antennaTypes": ["qfh"]}]})",
                                           error);
    INFO(error);
    REQUIRE(catalog);
    CHECK((*catalog)[0].antennaTypes.empty());
    CHECK((*catalog)[1].antennaTypes == std::vector<std::string>{"qfh"});
}
