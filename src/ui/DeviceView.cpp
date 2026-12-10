// SPDX-License-Identifier: GPL-3.0-or-later

#include "ui/DeviceView.h"

#include "ui/Format.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <format>

namespace zarescope::ui {

namespace {

// The two bands sensors use in Europe (ETSI EN 300 220): 433.05–434.79 MHz
// and 868–868.6 MHz; most devices sit at these frequencies.
constexpr std::array<int64_t, 2> kBandsHz{433'920'000, 868'300'000};
constexpr std::array<std::string_view, 2> kBandIds{"433", "868"};
// A device heard this recently gets the live dot.
constexpr auto kFresh = std::chrono::seconds(10);

std::string number(double value, int decimals) {
    return decimals == 0 ? std::format("{:.0f}", value) : std::format("{:.{}f}", value, decimals);
}

// A field rtl_433 gives with -C si, as "<value> <unit>".
struct Unit {
    std::string_view key;
    std::string_view unit;
    int decimals;
};
constexpr std::array<Unit, 16> kUnits{{
    {"temperature_C", " °C", 1},
    {"temperature_1_C", " °C", 1},
    {"temperature_2_C", " °C", 1},
    {"humidity", " %", 0},
    {"moisture", " %", 0},
    {"pressure_kPa", " kPa", 0},
    {"pressure_hPa", " hPa", 1},
    {"wind_avg_km_h", " km/h", 1},
    {"wind_max_km_h", " km/h max", 1},
    {"wind_dir_deg", "°", 0},
    {"rain_mm", " mm", 1},
    {"rain_rate_mm_h", " mm/h", 1},
    {"light_lux", " lx", 0},
    {"uv", " UV", 1},
    {"power_W", " W", 0},
    {"energy_kWh", " kWh", 2},
}};

}  // namespace

std::vector<std::string> formatReadings(const nlohmann::ordered_json& fields,
                                        std::string_view batteryOk, std::string_view batteryLow) {
    std::vector<std::string> parts;
    std::string battery;
    for (const auto& [key, value] : fields.items()) {
        if (key == "battery_ok" && (value.is_number() || value.is_boolean())) {
            const bool ok = value.is_boolean() ? value.get<bool>() : value.get<double>() > 0.0;
            battery = std::string(ok ? batteryOk : batteryLow);
            continue;
        }
        if (value.is_array() || value.is_object() || value.is_null()) {
            continue;  // raw rows, codes: not readings
        }
        const auto unit = std::ranges::find(kUnits, std::string_view(key), &Unit::key);
        if (unit != kUnits.end() && value.is_number()) {
            parts.push_back(number(value.get<double>(), unit->decimals) + std::string(unit->unit));
            continue;
        }
        std::string text;
        if (value.is_string()) {
            text = value.get<std::string>();
        } else if (value.is_number_integer()) {
            text = std::to_string(value.get<int64_t>());
        } else if (value.is_number()) {
            text = std::format("{:g}", value.get<double>());
        } else {
            text = value.dump();
        }
        std::string name = key;
        std::ranges::replace(name, '_', ' ');
        parts.push_back(name + " " + text);
    }
    if (!battery.empty()) {
        parts.push_back(battery);
    }
    return parts;
}

const integrations::Rtl433Devices::Device& DeviceView::add(const integrations::Rtl433Event& event) {
    ++m_messages;
    m_lastMessage = event.time;
    return m_devices.add(event);
}

bool DeviceView::selectBand(std::string_view id) {
    for (size_t i = 0; i < kBandIds.size(); ++i) {
        if (kBandIds[i] == id) {
            m_band = static_cast<int>(i);
            return true;
        }
    }
    return false;
}

int64_t DeviceView::selectedHz() const { return kBandsHz[static_cast<size_t>(m_band)]; }

DeviceActions DeviceView::draw(UiKit& ui, ImVec2 pos, ImVec2 size, float controlsX,
                               const device::ReceiverStatus& status,
                               const integrations::Rtl433Status& rtl433, bool allowed) {
    DeviceActions actions;
    ImDrawList& drawList = *ImGui::GetWindowDrawList();
    const float pad = ui.spacing("16");
    const float width = size.x - 2.0F * pad;
    float y = pos.y + ui.spacing("8");
    drawControls(ui, ImVec2(controlsX, y), pos.x + size.x - pad, status, rtl433, allowed, actions);
    y += ui.size("control") + ui.spacing("12");

    // Status line: the frequency and rtl_433's version; while listening, the
    // note and the counts on the right.
    const ImU32 secondary = ui.color("text/secondary");
    const float lineHeight = ui.textSize(TypeRole::MonoSmall, "0").y;
    const int64_t shownHz = m_listeningHz != 0 ? m_listeningHz : selectedHz();
    std::string summary = formatFrequency(shownHz);
    if (!rtl433.version.empty()) {
        summary += " · rtl_433 " + rtl433.version;
    }
    ui.drawText(drawList, TypeRole::MonoSmall, ImVec2(pos.x + pad, y), secondary, summary);
    if (m_listeningHz != 0 || deviceCount() > 0) {
        const std::string counts = ui.trf(StringId::DevicesCounts, deviceCount(), m_messages);
        const float right = pos.x + size.x - pad;
        const float countsWidth = ui.textSize(TypeRole::MonoSmall, counts).x;
        ui.drawText(drawList, TypeRole::MonoSmall, ImVec2(right - countsWidth, y),
                    ui.color("text/primary"), counts);
        if (m_listeningHz != 0) {
            const std::string_view note = ui.tr(StringId::DevicesWhile);
            const float noteWidth = ui.textSize(TypeRole::MonoSmall, note).x;
            const float noteX = right - countsWidth - ui.spacing("24") - noteWidth;
            if (noteX >
                pos.x + pad + ui.textSize(TypeRole::MonoSmall, summary).x + ui.spacing("24")) {
                ui.drawText(drawList, TypeRole::MonoSmall, ImVec2(noteX, y), secondary, note);
            }
        }
    }
    y += lineHeight + ui.spacing("12");

    const float before = y;
    drawState(ui, ImVec2(pos.x + pad, y), width, status, rtl433, actions);
    y = ImGui::GetCursorScreenPos().y;
    y = std::max(y, before + ui.size("control")) + ui.spacing("16");

    if (deviceCount() > 0) {
        // As tall as its rows, up to the page's bottom (then it scrolls).
        const float rows = static_cast<float>(deviceCount() + 1);
        const float height = std::min(pos.y + size.y - y - pad,
                                      rows * ui.size("tableRowCompact") + ui.spacing("4"));
        drawDevices(ui, ImVec2(pos.x + pad, y), ImVec2(width, height));
    }
    return actions;
}

void DeviceView::drawControls(UiKit& ui, ImVec2 pos, float right,
                              const device::ReceiverStatus& status,
                              const integrations::Rtl433Status& rtl433, bool allowed,
                              DeviceActions& actions) {
    const std::array<std::string, 2> names{
        std::format("{:g} MHz", static_cast<double>(kBandsHz[0]) / 1e6),
        std::format("{:g} MHz", static_cast<double>(kBandsHz[1]) / 1e6)};
    const std::array<std::string_view, 2> labels{names[0], names[1]};
    const int before = m_band;
    ui.segmented("##deviceBand", pos, labels.data(), static_cast<int>(labels.size()), m_band,
                 ui.tr(StringId::TipDevicesBand));
    // While listening, the other frequency is listened to at once.
    if (m_band != before && m_listeningHz != 0 && allowed) {
        actions.start = selectedHz();
    }

    if (m_listeningHz != 0) {
        const std::string_view stop = ui.tr(StringId::DevicesStop);
        if (ui.button("##devicesStop", ImVec2(right - ui.buttonWidth(stop, Icon::Stop), pos.y),
                      stop, ButtonKind::Secondary, Icon::Stop)) {
            actions.stop = true;
        }
        return;
    }
    const bool running = status.state == device::ReceiverState::Running;
    const bool covered =
        running && (status.tunable || device::tapFits(selectedHz(), status.source.centerFrequencyHz,
                                                      status.source.sampleRateSps));
    const bool installed = rtl433.executable.has_value();
    const std::string_view start = ui.tr(StringId::DevicesStart);
    if (ui.button("##devicesStart", ImVec2(right - ui.buttonWidth(start), pos.y), start,
                  ButtonKind::Primary, Icon::None, allowed && covered && installed)) {
        actions.start = selectedHz();
    }
    StringId tip = StringId::TipDevicesStart;
    if (!installed) {
        tip = StringId::DevicesMissingShort;
    } else if (!allowed) {
        tip = StringId::ScanBlocked;
    } else if (!running) {
        tip = StringId::DevicesNoSource;
    } else if (!covered) {
        tip = StringId::DevicesNotCovered;
    }
    UiKit::tooltip(ui.tr(tip));
}

void DeviceView::drawState(UiKit& ui, ImVec2 pos, float width, const device::ReceiverStatus& status,
                           const integrations::Rtl433Status& rtl433, DeviceActions& actions) {
    ImDrawList& drawList = *ImGui::GetWindowDrawList();
    const float height = ui.size("control");
    const float dot = ui.spacing("4");
    const float measure = std::min(width, 720.0F);
    const ImU32 secondary = ui.color("text/secondary");
    ImGui::SetCursorScreenPos(ImVec2(pos.x, pos.y + height));

    // rtl_433 isn't installed: how to get it.
    if (rtl433.probed && !rtl433.executable) {
        const std::string_view message = ui.tr(StringId::DevicesMissing);
        ui.drawText(drawList, TypeRole::Body, pos, ui.color("text/primary"), message, measure);
        const float y = pos.y + ui.textSize(TypeRole::Body, message, measure).y + ui.spacing("12");
        const std::string_view command = "brew install rtl_433";
        const ImVec2 commandSize = ui.textSize(TypeRole::MonoData, command);
        const float boxPad = ui.spacing("8");
        drawList.AddRectFilled(ImVec2(pos.x, y),
                               ImVec2(pos.x + commandSize.x + 2.0F * boxPad, y + height),
                               ui.color("bg/raised"), ui.radius("xs"));
        ui.drawTextCentered(drawList, TypeRole::MonoData, pos.x + boxPad, y, height,
                            ui.color("text/primary"), command);
        const std::string_view again = ui.tr(StringId::DevicesLookAgain);
        if (ui.button("##devicesProbe",
                      ImVec2(pos.x + commandSize.x + 2.0F * boxPad + ui.spacing("12"), y), again,
                      ButtonKind::Secondary)) {
            actions.probe = true;
        }
        UiKit::tooltip(ui.tr(StringId::TipDevicesLookAgain));
        ImGui::SetCursorScreenPos(ImVec2(pos.x, y + height));
        return;
    }

    // Not listening: what the page does.
    if (m_listeningHz == 0) {
        ui.drawText(drawList, TypeRole::Body, pos, secondary, ui.tr(StringId::DevicesIdle),
                    measure);
        ImGui::SetCursorScreenPos(ImVec2(
            pos.x, pos.y + ui.textSize(TypeRole::Body, ui.tr(StringId::DevicesIdle), measure).y));
        return;
    }

    // rtl_433 stopped by itself, or couldn't start.
    if (!rtl433.error.empty()) {
        const std::string message = ui.trf(StringId::DevicesFailed, rtl433.error);
        ui.drawText(drawList, TypeRole::Body, pos, ui.color("error"), message, measure);
        ImGui::SetCursorScreenPos(
            ImVec2(pos.x, pos.y + ui.textSize(TypeRole::Body, message, measure).y));
        return;
    }

    // Paused: the frequency is outside what the receiver captures.
    if (!status.tapActive) {
        drawList.AddCircleFilled(ImVec2(pos.x + dot, pos.y + height * 0.5F), dot,
                                 ui.color("text/disabled"));
        const float x = pos.x + 2.0F * dot + ui.spacing("8");
        const bool running = status.state == device::ReceiverState::Running;
        std::string message(ui.tr(StringId::DevicesNoSource));
        if (running) {
            message = status.tunable
                          ? ui.trf(StringId::DevicesPaused, formatFrequency(m_listeningHz))
                          : std::string(ui.tr(StringId::DevicesNotCovered));
        }
        const float textWidth = ui.drawTextCentered(drawList, TypeRole::Heading, x, pos.y, height,
                                                    ui.color("warning"), message);
        if (running && status.tunable && !status.surveying) {
            const std::string_view tune = ui.tr(StringId::DevicesTuneThere);
            if (ui.button("##devicesTune", ImVec2(x + textWidth + ui.spacing("16"), pos.y), tune,
                          ButtonKind::Secondary)) {
                actions.tuneTo = m_listeningHz;
            }
        }
        return;
    }

    // Listening.
    drawList.AddCircleFilled(ImVec2(pos.x + dot, pos.y + height * 0.5F), dot, ui.color("live"));
    float x = pos.x + 2.0F * dot + ui.spacing("8");
    x += ui.drawTextCentered(drawList, TypeRole::Heading, x, pos.y, height,
                             ui.color("text/primary"), ui.tr(StringId::DevicesListening));
    x += ui.spacing("16");
    const std::string detail = m_lastMessage
                                   ? ui.trf(StringId::DevicesLastMessage, ui.ago(*m_lastMessage))
                                   : std::string(ui.tr(StringId::DevicesWaiting));
    ui.drawTextCentered(drawList, TypeRole::Body, x, pos.y, height, secondary, detail);
}

void DeviceView::drawDevices(UiKit& ui, ImVec2 pos, ImVec2 size) {
    ImGui::SetCursorScreenPos(pos);
    constexpr ImGuiTableFlags kFlags = ImGuiTableFlags_ScrollY | ImGuiTableFlags_RowBg |
                                       ImGuiTableFlags_BordersInnerH |
                                       ImGuiTableFlags_SizingStretchProp;
    constexpr int kColumns = 6;
    if (!ImGui::BeginTable("##devices", kColumns, kFlags, size)) {
        return;
    }
    const float rowHeight = ui.size("tableRowCompact");
    ImGui::TableSetupScrollFreeze(0, 1);
    ImGui::TableSetupColumn(std::string(ui.tr(StringId::ColDevice)).c_str(),
                            ImGuiTableColumnFlags_WidthStretch, 1.5F);
    ImGui::TableSetupColumn(std::string(ui.tr(StringId::ColDeviceId)).c_str(),
                            ImGuiTableColumnFlags_WidthStretch, 0.9F);
    ImGui::TableSetupColumn(std::string(ui.tr(StringId::ColReadings)).c_str(),
                            ImGuiTableColumnFlags_WidthStretch, 3.0F);
    ImGui::TableSetupColumn(std::string(ui.tr(StringId::ColSnr)).c_str(),
                            ImGuiTableColumnFlags_WidthStretch, 0.6F);
    ImGui::TableSetupColumn(std::string(ui.tr(StringId::ColHeard)).c_str(),
                            ImGuiTableColumnFlags_WidthStretch, 0.6F);
    ImGui::TableSetupColumn(std::string(ui.tr(StringId::ColLastHeard)).c_str(),
                            ImGuiTableColumnFlags_WidthStretch, 1.0F);

    // Header: captions in secondary; the numeric columns right-aligned.
    ImGui::TableNextRow(ImGuiTableRowFlags_Headers, rowHeight);
    const std::array<StringId, kColumns> headerTips{
        StringId::TipDevicesModel, StringId::TipDevicesId,    StringId::TipDevicesReadings,
        StringId::TipDevicesSnr,   StringId::TipDevicesHeard, StringId::TipDevicesLastHeard};
    for (int column = 0; column < kColumns; ++column) {
        ImGui::TableSetColumnIndex(column);
        ImGui::PushFont(ui.face(TypeRole::Caption).font, ui.face(TypeRole::Caption).sizePx);
        ImGui::PushStyleColor(ImGuiCol_Text, ui.colorVec("text/secondary"));
        const std::string caption = upperCase(ImGui::TableGetColumnName(column));
        if (column == 3 || column == 4) {
            const float textWidth = ImGui::CalcTextSize(caption.c_str()).x;
            ImGui::SetCursorPosX(ImGui::GetCursorPosX() + ImGui::GetContentRegionAvail().x -
                                 textWidth);
        }
        UiKit::centreInRow(rowHeight);
        ImGui::TextUnformatted(caption.c_str());
        UiKit::tooltip(ui.tr(headerTips[static_cast<size_t>(column)]));
        ImGui::PopStyleColor();
        ImGui::PopFont();
    }

    const auto& mono = ui.face(TypeRole::MonoData);
    const float monoHeight = ui.textSize(TypeRole::MonoData, "0").y;
    const float bodyHeight = ui.textSize(TypeRole::Body, "0").y;
    auto monoCell = [&](const std::string& text, ImU32 color, bool right) {
        const ImVec2 cursor = ImGui::GetCursorScreenPos();
        const float textWidth = ui.textSize(TypeRole::MonoData, text).x;
        const float x = right ? cursor.x + ImGui::GetContentRegionAvail().x - textWidth : cursor.x;
        ImGui::GetWindowDrawList()->AddText(
            mono.font, mono.sizePx,
            ImVec2(x, cursor.y + UiKit::rowTextOffset(rowHeight, monoHeight)), color, text.c_str());
    };
    // Body text clipped to its cell, with the whole text on hover when cut.
    auto bodyCell = [&](const std::string& text, ImU32 color, const std::string& hover) {
        const ImVec2 cursor = ImGui::GetCursorScreenPos();
        const float avail = ImGui::GetContentRegionAvail().x;
        const float inner = rowHeight - 2.0F * ImGui::GetStyle().CellPadding.y;
        ImDrawList& list = *ImGui::GetWindowDrawList();
        list.PushClipRect(cursor, ImVec2(cursor.x + avail, cursor.y + inner), true);
        ui.drawText(list, TypeRole::Body,
                    ImVec2(cursor.x, cursor.y + UiKit::rowTextOffset(rowHeight, bodyHeight)), color,
                    text);
        list.PopClipRect();
        if (!hover.empty() &&
            ImGui::IsMouseHoveringRect(cursor, ImVec2(cursor.x + avail, cursor.y + inner))) {
            ImGui::SetTooltip("%s", hover.c_str());
        }
    };

    const ImU32 primary = ui.color("text/primary");
    const ImU32 secondary = ui.color("text/secondary");
    const auto now = integrations::Clock::now();
    int row = 0;
    for (const integrations::Rtl433Devices::Device* device : m_devices.byLastHeard()) {
        ImGui::TableNextRow(ImGuiTableRowFlags_None, rowHeight);
        ImGui::PushID(row++);

        ImGui::TableSetColumnIndex(0);
        bodyCell(device->model, primary, device->model);

        ImGui::TableSetColumnIndex(1);
        std::string id = device->id.empty() ? std::string("—") : device->id;
        if (!device->channel.empty()) {
            id += " · " + ui.trf(StringId::DevicesChannel, device->channel);
        }
        monoCell(id, device->id.empty() ? secondary : primary, false);

        ImGui::TableSetColumnIndex(2);
        const std::vector<std::string> readings = formatReadings(
            device->fields, ui.tr(StringId::DevicesBatteryOk), ui.tr(StringId::DevicesBatteryLow));
        std::string line;
        std::string all;
        for (const std::string& reading : readings) {
            line += (line.empty() ? "" : " · ") + reading;
            all += (all.empty() ? "" : "\n") + reading;
        }
        bodyCell(line.empty() ? std::string("—") : line, line.empty() ? secondary : primary, all);

        ImGui::TableSetColumnIndex(3);
        monoCell(device->snrDb ? std::format("{:.0f} dB", *device->snrDb) : std::string("—"),
                 device->snrDb ? primary : secondary, true);
        ImGui::TableSetColumnIndex(4);
        monoCell(std::format("{}×", device->messages), primary, true);

        ImGui::TableSetColumnIndex(5);
        const ImVec2 at = ImGui::GetCursorScreenPos();
        const float textY = at.y + UiKit::rowTextOffset(rowHeight, bodyHeight);
        if (now - device->lastHeard < kFresh) {
            const float dot = ui.spacing("4");
            ImGui::GetWindowDrawList()->AddCircleFilled(
                ImVec2(at.x + dot, textY + bodyHeight * 0.5F), dot, ui.color("live"));
            ui.drawText(*ImGui::GetWindowDrawList(), TypeRole::Body,
                        ImVec2(at.x + 2.0F * dot + ui.spacing("8"), textY), ui.color("live"),
                        ui.tr(StringId::DevicesJustNow));
        } else {
            ui.drawText(*ImGui::GetWindowDrawList(), TypeRole::Body, ImVec2(at.x, textY), secondary,
                        ui.ago(device->lastHeard));
        }
        ImGui::PopID();
    }
    ImGui::EndTable();
}

}  // namespace zarescope::ui
