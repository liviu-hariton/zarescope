// SPDX-License-Identifier: GPL-3.0-or-later

#include "ui/AntennaPanel.h"
#include "ui/Format.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <format>

namespace zarescope::ui {

namespace {

// The panel's content width (as the other popovers').
constexpr float kPanelWidth = 420.0F;
// The tuner range an antenna can be set to, in MHz (R828D and R820T).
constexpr double kMinMHz = 24.0;
constexpr double kMaxMHz = 1766.0;

std::string str(std::string_view text) { return std::string(text); }

// "137.9", "1090", "446.00625": MHz without trailing zeros.
std::string megahertz(int64_t hz) {
    std::string text = std::format("{:.5f}", static_cast<double>(hz) / 1e6);
    while (text.back() == '0') {
        text.pop_back();
    }
    if (text.back() == '.') {
        text.pop_back();
    }
    return text;
}

int64_t toHz(double mhz) { return static_cast<int64_t>(std::llround(mhz * 1e6)); }

StringId polarisationName(device::Polarisation polarisation) {
    switch (polarisation) {
    case device::Polarisation::Vertical: return StringId::PolarisationVertical;
    case device::Polarisation::Horizontal: return StringId::PolarisationHorizontal;
    case device::Polarisation::Circular: return StringId::PolarisationCircular;
    case device::Polarisation::Unknown: break;
    }
    return StringId::PolarisationUnknown;
}

// Inside a Romanian sentence a type name keeps its capital only when it is
// an acronym ("QFH"), so "Dipol în V" reads "dipol în V".
std::string inSentence(const UiKit& ui, std::string name) {
    if (ui.language() == Language::Romanian && name.size() > 1 &&
        std::isupper(static_cast<unsigned char>(name[0])) != 0 &&
        std::islower(static_cast<unsigned char>(name[1])) != 0) {
        name[0] = static_cast<char>(std::tolower(static_cast<unsigned char>(name[0])));
    }
    return name;
}

std::string displayName(const UiKit& ui, std::span<const device::AntennaType> types,
                        const device::Antenna& antenna) {
    return antenna.name.empty() ? antennaTypeName(ui, types, antenna.type) : antenna.name;
}

void secondaryText(const UiKit& ui, const std::string& text, float width) {
    ImGui::PushStyleColor(ImGuiCol_Text, ui.colorVec("text/secondary"));
    ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + width);
    ImGui::TextUnformatted(text.c_str());
    ImGui::PopTextWrapPos();
    ImGui::PopStyleColor();
}

}  // namespace

std::string antennaTypeName(const UiKit& ui, std::span<const device::AntennaType> types,
                            std::string_view typeId) {
    const device::AntennaType* type = device::findAntennaType(types, typeId);
    if (type == nullptr) {
        return std::string(typeId);
    }
    return ui.language() == Language::Romanian ? type->nameRo : type->nameEn;
}

std::string antennaTypeList(const UiKit& ui, std::span<const device::AntennaType> types,
                            std::span<const std::string> typeIds) {
    std::string list;
    for (size_t i = 0; i < typeIds.size(); ++i) {
        if (i > 0) {
            list += i + 1 == typeIds.size() ? str(ui.tr(StringId::AntennaOr)) : ", ";
        }
        list += inSentence(ui, antennaTypeName(ui, types, typeIds[i]));
    }
    return list;
}

std::string antennaSummary(const UiKit& ui, std::span<const device::AntennaType> types,
                           const device::Antenna& antenna) {
    std::string line = antennaTypeName(ui, types, antenna.type) + " · ";
    if (antenna.cutHz > 0) {
        line += megahertz(antenna.cutHz) + " MHz";
    } else {
        line += megahertz(antenna.minHz) + "–" + megahertz(antenna.maxHz) + " MHz";
    }
    line += " · " + str(ui.tr(polarisationName(antenna.polarisation)));
    if (antenna.dcShort) {
        line += " · " + str(ui.tr(StringId::AntennaDcShortTag));
    }
    return line;
}

std::optional<AntennaNotice> passAntennaNotice(const UiKit& ui,
                                               std::span<const device::AntennaType> types,
                                               const device::AntennaProfile& profile,
                                               const sat::Satellite& satellite) {
    if (satellite.downlinks.empty()) {
        return std::nullopt;
    }
    const int64_t frequencyHz = satellite.downlinks.front().frequencyHz;
    const device::AntennaAdvice advice =
        device::adviseFor(profile, satellite.antennaTypes, frequencyHz);
    if (!advice.checked) {
        return std::nullopt;
    }
    AntennaNotice notice;
    for (const device::Antenna* antenna : advice.alternatives) {
        notice.alternatives.push_back(antenna->id);
    }
    // What to switch to: the user's own antennas that suit, by name, or else
    // the kinds that would.
    std::string suggestion;
    if (advice.alternatives.empty()) {
        suggestion = antennaTypeList(ui, types, satellite.antennaTypes);
    } else {
        for (size_t i = 0; i < advice.alternatives.size(); ++i) {
            if (i > 0) {
                suggestion +=
                    i + 1 == advice.alternatives.size() ? str(ui.tr(StringId::AntennaOr)) : ", ";
            }
            suggestion += displayName(ui, types, *advice.alternatives[i]);
        }
    }
    notice.warn = advice.warn();
    if (advice.connected == nullptr) {
        notice.text = ui.trf(StringId::AntennaWarnNone, satellite.name, suggestion);
        return notice;
    }
    const std::string name = displayName(ui, types, *advice.connected);
    switch (*advice.fit) {
    case device::Fit::Suits:
        notice.suits = true;
        notice.text = ui.trf(StringId::AntennaSuits, name, satellite.name);
        break;
    case device::Fit::WrongType:
        notice.text = ui.trf(StringId::AntennaWarnType, name, satellite.name, suggestion);
        break;
    case device::Fit::OutOfRange:
        notice.text = ui.trf(StringId::AntennaWarnRange, name, formatFrequency(frequencyHz),
                             satellite.name, suggestion);
        break;
    case device::Fit::Unknown:
        notice.text = ui.trf(StringId::AntennaUnknownFit, name, satellite.name);
        break;
    }
    return notice;
}

PresetAntennaLine presetAntennaLine(const UiKit& ui, const device::AntennaProfile& profile,
                                    const device::Preset& preset) {
    const device::AntennaAdvice advice =
        device::adviseFor(profile, preset.antennaTypes, preset.frequencyHz);
    if (!advice.checked) {
        return {};
    }
    if (advice.connected != nullptr && advice.fit == device::Fit::Suits) {
        return {.text = ui.trf(StringId::DiscAntennaFits, advice.connected->name), .suits = true};
    }
    if (!advice.alternatives.empty()) {
        return {.text = ui.trf(StringId::DiscAntennaSwitch, advice.alternatives.front()->name),
                .suits = false};
    }
    return {};
}

void AntennaPanel::openSwitch(std::vector<std::string> suggested) {
    m_suggested = std::move(suggested);
    m_openSwitch = true;
}

void AntennaPanel::draw(UiKit& ui, std::span<const device::AntennaType> types,
                        device::AntennaProfile& profile) {
    drawEditor(ui, types, profile);
    drawSwitch(ui, types, profile);
}

void AntennaPanel::drawPicker(UiKit& ui, float width, std::span<const device::AntennaType> types,
                              device::AntennaProfile& profile) {
    ImGui::TextUnformatted(str(ui.tr(StringId::AntennaSection)).c_str());
    UiKit::tooltip(ui.tr(StringId::TipAntenna));
    if (profile.empty()) {
        secondaryText(ui, str(ui.tr(StringId::AntennaSetUpHint)), width);
        if (ImGui::Button(str(ui.tr(StringId::AntennaSetUp)).c_str())) {
            m_openEditor = true;
            ImGui::CloseCurrentPopup();
        }
        return;
    }
    const device::Antenna* connected = profile.connectedAntenna();
    const std::string preview = connected != nullptr ? displayName(ui, types, *connected)
                                                     : str(ui.tr(StringId::AntennaNotSaid));
    ImGui::SetNextItemWidth(width);
    if (ImGui::BeginCombo("##connectedAntenna", preview.c_str())) {
        if (ImGui::Selectable(str(ui.tr(StringId::AntennaNotSaid)).c_str(), connected == nullptr)) {
            profile.connected.clear();
        }
        for (const device::Antenna& antenna : profile.antennas) {
            ImGui::PushID(antenna.id.c_str());
            if (ImGui::Selectable(displayName(ui, types, antenna).c_str(), connected == &antenna)) {
                profile.connected = antenna.id;
            }
            ImGui::PopID();
        }
        ImGui::EndCombo();
    }
    if (const device::Antenna* now = profile.connectedAntenna()) {
        secondaryText(ui, antennaSummary(ui, types, *now), width);
    }
    if (ImGui::Button(str(ui.tr(StringId::AntennaEditAll)).c_str())) {
        m_openEditor = true;
        ImGui::CloseCurrentPopup();
    }
}

void AntennaPanel::drawEditor(UiKit& ui, std::span<const device::AntennaType> types,
                              device::AntennaProfile& profile) {
    if (m_openEditor) {
        ImGui::OpenPopup("##antennas");
        m_openEditor = false;
    }
    const ImGuiViewport* viewport = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(ImVec2(viewport->WorkPos.x + viewport->WorkSize.x * 0.5F,
                                   viewport->WorkPos.y + ui.size("topBar") + ui.spacing("16")),
                            ImGuiCond_Appearing, ImVec2(0.5F, 0.0F));
    ImGui::SetNextWindowSizeConstraints(
        ImVec2(0.0F, 0.0F),
        ImVec2(FLT_MAX, viewport->WorkSize.y - ui.size("topBar") - ui.spacing("32")));
    ImGui::SetNextWindowSize(ImVec2(kPanelWidth + 2.0F * ui.spacing("16"), 0.0F));
    if (!ImGui::BeginPopup("##antennas")) {
        m_editing.clear();
        return;
    }
    ImGui::PushFont(ui.face(TypeRole::Heading).font, ui.face(TypeRole::Heading).sizePx);
    ImGui::TextUnformatted(str(ui.tr(StringId::AntennasTitle)).c_str());
    ImGui::PopFont();
    secondaryText(ui, str(ui.tr(StringId::AntennasIntro)), kPanelWidth);
    ImGui::Separator();

    // One row per antenna: the "connected" choice with its name, Edit, and
    // the summary under it; the fields when it is being edited.
    std::optional<size_t> remove;
    for (size_t i = 0; i < profile.antennas.size(); ++i) {
        device::Antenna& antenna = profile.antennas[i];
        ImGui::PushID(antenna.id.c_str());
        if (ImGui::RadioButton(displayName(ui, types, antenna).c_str(),
                               profile.connected == antenna.id)) {
            profile.connected = antenna.id;
        }
        const bool editing = m_editing == antenna.id;
        const std::string action =
            str(ui.tr(editing ? StringId::AntennaDone : StringId::AntennaEditOne));
        ImGui::SameLine(ImGui::GetCursorPosX() + kPanelWidth -
                        ImGui::CalcTextSize(action.c_str()).x -
                        2.0F * ImGui::GetStyle().FramePadding.x);
        if (ImGui::SmallButton(action.c_str())) {
            m_editing = editing ? std::string() : antenna.id;
        }
        ImGui::Indent(ImGui::GetFrameHeight() + ImGui::GetStyle().ItemInnerSpacing.x);
        secondaryText(ui, antennaSummary(ui, types, antenna), kPanelWidth);
        if (m_editing == antenna.id) {
            drawFields(ui, types, antenna);
            if (ImGui::Button(str(ui.tr(StringId::AntennaRemove)).c_str())) {
                remove = i;
            }
        }
        ImGui::Unindent(ImGui::GetFrameHeight() + ImGui::GetStyle().ItemInnerSpacing.x);
        ImGui::PopID();
    }
    if (remove) {
        if (profile.connected == profile.antennas[*remove].id) {
            profile.connected.clear();
        }
        profile.antennas.erase(profile.antennas.begin() + static_cast<std::ptrdiff_t>(*remove));
        m_editing.clear();
    }
    if (!profile.empty() && ImGui::RadioButton(str(ui.tr(StringId::AntennaNotSaid)).c_str(),
                                               profile.connected.empty())) {
        profile.connected.clear();
    }
    ImGui::Separator();

    // Adding starts from a type's defaults, named after the type; the first
    // antenna is taken as the connected one.
    ImGui::SetNextItemWidth(kPanelWidth);
    if (ImGui::BeginCombo("##addAntenna", str(ui.tr(StringId::AntennaAdd)).c_str())) {
        for (const device::AntennaType& type : types) {
            if (ImGui::Selectable(antennaTypeName(ui, types, type.id).c_str(), false)) {
                const bool first = profile.empty();
                device::Antenna antenna = device::makeAntenna(type, profile.nextId(),
                                                              antennaTypeName(ui, types, type.id));
                m_editing = antenna.id;
                if (first) {
                    profile.connected = antenna.id;
                }
                profile.antennas.push_back(std::move(antenna));
            }
        }
        ImGui::EndCombo();
    }
    ImGui::EndPopup();
}

void AntennaPanel::drawFields(UiKit& ui, std::span<const device::AntennaType> types,
                              device::Antenna& antenna) {
    const float fieldWidth = kPanelWidth * 0.6F;
    // Name.
    std::array<char, 96> name{};
    const size_t length = std::min(antenna.name.size(), name.size() - 1);
    std::copy_n(antenna.name.begin(), length, name.begin());
    ImGui::SetNextItemWidth(fieldWidth);
    if (ImGui::InputText(str(ui.tr(StringId::AntennaName)).c_str(), name.data(), name.size())) {
        antenna.name = name.data();
    }
    // Type: changing it starts again from the new type's defaults, keeping a
    // name the user wrote.
    ImGui::SetNextItemWidth(fieldWidth);
    if (ImGui::BeginCombo(str(ui.tr(StringId::AntennaType)).c_str(),
                          antennaTypeName(ui, types, antenna.type).c_str())) {
        for (const device::AntennaType& type : types) {
            if (ImGui::Selectable(antennaTypeName(ui, types, type.id).c_str(),
                                  type.id == antenna.type) &&
                type.id != antenna.type) {
                const bool defaultName = antenna.name == antennaTypeName(ui, types, antenna.type);
                antenna = device::makeAntenna(
                    type, antenna.id,
                    defaultName ? antennaTypeName(ui, types, type.id) : antenna.name);
            }
        }
        ImGui::EndCombo();
    }
    const device::AntennaType* type = device::findAntennaType(types, antenna.type);
    // The range, or the frequency it is cut for.
    if (type != nullptr && type->isCut()) {
        double cut = static_cast<double>(antenna.cutHz) / 1e6;
        ImGui::SetNextItemWidth(fieldWidth);
        if (ImGui::InputDouble(str(ui.tr(StringId::AntennaCutFor)).c_str(), &cut, 0.0, 0.0,
                               "%.3f")) {
            device::applyCut(antenna, *type, toHz(std::clamp(cut, kMinMHz, kMaxMHz)));
        }
    } else {
        double from = static_cast<double>(antenna.minHz) / 1e6;
        double to = static_cast<double>(antenna.maxHz) / 1e6;
        ImGui::SetNextItemWidth(fieldWidth);
        if (ImGui::InputDouble(str(ui.tr(StringId::AntennaRangeFrom)).c_str(), &from, 0.0, 0.0,
                               "%.3f")) {
            antenna.minHz = toHz(std::clamp(from, kMinMHz, kMaxMHz));
            antenna.maxHz = std::max(antenna.maxHz, antenna.minHz);
        }
        ImGui::SetNextItemWidth(fieldWidth);
        if (ImGui::InputDouble(str(ui.tr(StringId::AntennaRangeTo)).c_str(), &to, 0.0, 0.0,
                               "%.3f")) {
            antenna.maxHz = toHz(std::clamp(to, kMinMHz, kMaxMHz));
            antenna.minHz = std::min(antenna.minHz, antenna.maxHz);
        }
    }
    // Polarisation and the DC short.
    ImGui::SetNextItemWidth(fieldWidth);
    if (ImGui::BeginCombo(str(ui.tr(StringId::AntennaPolarisation)).c_str(),
                          str(ui.tr(polarisationName(antenna.polarisation))).c_str())) {
        for (const device::Polarisation p :
             {device::Polarisation::Vertical, device::Polarisation::Horizontal,
              device::Polarisation::Circular, device::Polarisation::Unknown}) {
            if (ImGui::Selectable(str(ui.tr(polarisationName(p))).c_str(),
                                  p == antenna.polarisation)) {
                antenna.polarisation = p;
            }
        }
        ImGui::EndCombo();
    }
    ImGui::Checkbox(str(ui.tr(StringId::AntennaDcShort)).c_str(), &antenna.dcShort);
    if (type != nullptr) {
        secondaryText(ui, ui.language() == Language::Romanian ? type->noteRo : type->noteEn,
                      kPanelWidth - ImGui::GetFrameHeight());
    }
}

void AntennaPanel::drawSwitch(UiKit& ui, std::span<const device::AntennaType> types,
                              device::AntennaProfile& profile) {
    if (m_openSwitch) {
        ImGui::OpenPopup("##antennaSwitch");
        ImGui::SetNextWindowPos(ImGui::GetIO().MousePos, ImGuiCond_Always);
        m_openSwitch = false;
    }
    if (!ImGui::BeginPopup("##antennaSwitch")) {
        return;
    }
    ImGui::TextUnformatted(str(ui.tr(StringId::AntennaWhichNow)).c_str());
    ImGui::Separator();
    // The suggested ones first, then the rest.
    std::vector<const device::Antenna*> order;
    for (const std::string& id : m_suggested) {
        if (const device::Antenna* antenna = profile.find(id)) {
            order.push_back(antenna);
        }
    }
    for (const device::Antenna& antenna : profile.antennas) {
        if (std::ranges::find(order, &antenna) == order.end()) {
            order.push_back(&antenna);
        }
    }
    for (const device::Antenna* antenna : order) {
        ImGui::PushID(antenna->id.c_str());
        // The type too, unless the name already says it ("QFH", not "QFH · QFH").
        const std::string name = displayName(ui, types, *antenna);
        const std::string typeName = antennaTypeName(ui, types, antenna->type);
        const std::string label = name == typeName ? name : name + "  ·  " + typeName;
        if (ImGui::Selectable(label.c_str(), profile.connected == antenna->id)) {
            profile.connected = antenna->id;
            ImGui::CloseCurrentPopup();
        }
        ImGui::PopID();
    }
    ImGui::Separator();
    if (ImGui::Selectable(str(ui.tr(StringId::AntennaEditAll)).c_str(), false)) {
        m_openEditor = true;
        ImGui::CloseCurrentPopup();
    }
    ImGui::EndPopup();
}

}  // namespace zarescope::ui
