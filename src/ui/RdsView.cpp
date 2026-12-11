// SPDX-License-Identifier: GPL-3.0-or-later

#include "ui/RdsView.h"

#include "ui/Format.h"

#include <imgui.h>
#include <format>

namespace zarescope::ui {

namespace {

// After this long on one station without its name, say why it may not come.
constexpr auto kPatience = std::chrono::seconds(15);

StringId ptyString(int pty) {
    return static_cast<StringId>(static_cast<int>(StringId::Pty1) + pty - 1);
}

}  // namespace

std::string stationClockText(const rds::ClockTime& clock) {
    using namespace std::chrono;
    const auto local = clock.utc + minutes(clock.localOffsetMinutes);
    const auto day = floor<days>(local);
    const hh_mm_ss time(floor<minutes>(local - day));
    return std::format("{:02}:{:02}", time.hours().count(), time.minutes().count());
}

bool RdsView::add(const device::RdsMessage& message) {
    if (message.frequencyHz != m_frequencyHz) {
        return false;  // queued before the last retune: another station
    }
    const std::string name = m_station.name();
    const std::string text = m_station.radiotext();
    m_station.add(message.group);
    return m_station.heard() && !m_station.name().empty() &&
           (m_station.name() != name || m_station.radiotext() != text);
}

void RdsView::tunedTo(int64_t frequencyHz) {
    if (frequencyHz == m_frequencyHz) {
        return;
    }
    m_frequencyHz = frequencyHz;
    m_station.reset();
    m_since = std::chrono::steady_clock::now();
}

float RdsView::draw(UiKit& ui, ImVec2 origin, float width) {
    ImDrawList& drawList = *ImGui::GetWindowDrawList();
    const float rowHeight = ui.size("control");
    const float gap = ui.spacing("12");
    const rds::Station& s = m_station;
    const bool named = s.heard() && !s.name().empty();

    // Right side first, so the text knows how much room it has.
    float right = origin.x + width;
    if (named && s.clock()) {
        const std::string clock = ui.trf(StringId::RdsClock, stationClockText(*s.clock()));
        right -= ui.textSize(TypeRole::MonoSmall, clock).x;
        ui.drawTextCentered(drawList, TypeRole::MonoSmall, right, origin.y, rowHeight,
                            ui.color("text/secondary"), clock);
        right -= gap;
    }
    if (named && (s.trafficAnnouncement() || s.pty() >= 30)) {
        // An alarm (or its test) is announced; or a traffic report is on air.
        const bool alarm = s.pty() >= 30;
        const std::string_view label =
            alarm ? ui.tr(ptyString(s.pty())) : ui.tr(StringId::RdsTrafficReport);
        right -= ui.chipWidth(label, true);
        const float chipTop = origin.y + (rowHeight - ui.size("controlCompact")) * 0.5F;
        ui.chip("##rdsChip", ImVec2(right, chipTop), label, alarm ? Status::Warning : Status::Live,
                false, true);
        right -= gap;
    }

    float x = origin.x;
    drawList.PushClipRect(ImVec2(x, origin.y), ImVec2(right, origin.y + rowHeight), true);
    if (named) {
        x += ui.drawTextCentered(drawList, TypeRole::Heading, x, origin.y, rowHeight,
                                 ui.color("text/primary"), s.name()) +
             gap;
        if (s.pty() > 0 && s.pty() < 30) {
            x += ui.drawTextCentered(drawList, TypeRole::Label, x, origin.y, rowHeight,
                                     ui.color("text/secondary"), ui.tr(ptyString(s.pty()))) +
                 gap;
        }
        if (!s.radiotext().empty()) {
            ui.drawTextCentered(drawList, TypeRole::Body, x, origin.y, rowHeight,
                                ui.color("text/secondary"), s.radiotext());
        }
    } else {
        const bool waited = std::chrono::steady_clock::now() - m_since > kPatience;
        ui.drawTextCentered(drawList, TypeRole::Body, x, origin.y, rowHeight,
                            ui.color("text/secondary"),
                            ui.tr(waited ? StringId::RdsNone : StringId::RdsWaiting));
    }
    drawList.PopClipRect();

    // The tooltip: what RDS is, and the details that don't fit the row.
    ImGui::SetCursorScreenPos(origin);
    ImGui::InvisibleButton("##rdsRow", ImVec2(std::max(1.0F, right - origin.x), rowHeight));
    if (ImGui::IsItemHovered()) {
        std::string tip(ui.tr(StringId::TipRds));
        if (named) {
            if (!s.radiotext().empty()) {
                tip = s.radiotext() + "\n\n" + tip;
            }
            tip += "\n" + ui.trf(StringId::RdsCode, std::format("{:04X}", s.pi()));
            if (s.trafficProgramme()) {
                tip += "\n" + std::string(ui.tr(StringId::RdsTrafficProgramme));
            }
            if (!s.alternativeFrequencies().empty()) {
                std::string list;
                for (const int64_t hz : s.alternativeFrequencies()) {
                    list += (list.empty() ? "" : ", ") + std::format("{:.1f}", hz / 1e6);
                }
                tip += "\n" + ui.trf(StringId::RdsAlsoOn, list);
            }
        }
        UiKit::tooltip(tip);
    }
    return rowHeight + ui.spacing("8");
}

}  // namespace zarescope::ui
