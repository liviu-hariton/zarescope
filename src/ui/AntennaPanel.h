// SPDX-License-Identifier: GPL-3.0-or-later
//
// AntennaPanel: the antenna profile on screen (M5).
//
//   Antennas panel   Settings › Antennas: the user's antennas (name, type,
//                    useful range or cut frequency, polarisation, DC short),
//                    adding, editing and removing them, and which one is
//                    connected now. A new antenna starts from its type's
//                    defaults (resources/antenna_types.json).
//   picker           the receiver popover's "Antenna" row: which one is
//                    connected, or a button to set them up.
//   switch list      "Which antenna is connected now?", opened from a pass
//                    warning: the antennas that suit first.
//
// And the words the rest of the UI shows about the profile: the warning
// before a satellite pass, the line on the next-pass card, the line on a
// Discover entry. The rules themselves are in device/Antenna.h.
//
// The panel and the switch list are popups drawn at the window's top level
// (call draw() every frame, outside other popups); asking for one from
// inside another popup opens it on the next frame.

#pragma once

#include "device/Antenna.h"
#include "device/Presets.h"
#include "sat/SatCatalog.h"
#include "ui/UiKit.h"

#include <imgui.h>

#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace zarescope::ui {

// A type's name in the UI's language ("V-dipole" / "Dipol în V"); the id
// itself if the type is unknown.
std::string antennaTypeName(const UiKit& ui, std::span<const device::AntennaType> types,
                            std::string_view typeId);
// "QFH or V-dipole" / "QFH sau dipol în V": the names of `typeIds`, joined,
// for the middle of a sentence.
std::string antennaTypeList(const UiKit& ui, std::span<const device::AntennaType> types,
                            std::span<const std::string> typeIds);
// One line about an antenna: "QFH · 130–145 MHz · circular · DC short".
std::string antennaSummary(const UiKit& ui, std::span<const device::AntennaType> types,
                           const device::Antenna& antenna);

// What to say about the connected antenna before a pass of `satellite`.
struct AntennaNotice {
    std::string text;
    bool warn = false;                      // it doesn't suit, or none is said: the user should act
    bool suits = false;                     // it suits
    std::vector<std::string> alternatives;  // ids of the user's antennas that suit
};
// Nullopt when there's nothing to say: no profile, or the satellite names no
// antenna types.
std::optional<AntennaNotice> passAntennaNotice(const UiKit& ui,
                                               std::span<const device::AntennaType> types,
                                               const device::AntennaProfile& profile,
                                               const sat::Satellite& satellite);

// Discover's personal line for a preset: empty text keeps the general advice.
struct PresetAntennaLine {
    std::string text;
    bool suits = false;  // the connected antenna suits; else one to connect
};
PresetAntennaLine presetAntennaLine(const UiKit& ui, const device::AntennaProfile& profile,
                                    const device::Preset& preset);

class AntennaPanel {
public:
    // The popups; edits `profile` when the user changes something.
    void draw(UiKit& ui, std::span<const device::AntennaType> types,
              device::AntennaProfile& profile);
    // The receiver popover's row, drawn inside that popover, `width` wide.
    void drawPicker(UiKit& ui, float width, std::span<const device::AntennaType> types,
                    device::AntennaProfile& profile);

    void openEditor() { m_openEditor = true; }
    // The switch list, with `suggested` (antenna ids) first.
    void openSwitch(std::vector<std::string> suggested);

private:
    void drawEditor(UiKit& ui, std::span<const device::AntennaType> types,
                    device::AntennaProfile& profile);
    void drawSwitch(UiKit& ui, std::span<const device::AntennaType> types,
                    device::AntennaProfile& profile);
    // The fields of the antenna being edited.
    void drawFields(UiKit& ui, std::span<const device::AntennaType> types,
                    device::Antenna& antenna);

    bool m_openEditor = false;
    bool m_openSwitch = false;
    std::vector<std::string> m_suggested;
    std::string m_editing;  // the id of the antenna whose fields are open
};

}  // namespace zarescope::ui
