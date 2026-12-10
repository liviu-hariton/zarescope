// SPDX-License-Identifier: GPL-3.0-or-later

#include "ui/ChannelView.h"

#include "ui/Format.h"

#include <algorithm>
#include <cmath>
#include <format>
#include <string>

namespace zarescope::ui {

namespace {

// The list Found: the sweep's voice signals (not in channels.json).
constexpr std::string_view kFoundId = "found";
// The level bar's range over the channel's noise floor: from a little over
// it (so the noise's wobble doesn't show) to full.
constexpr float kBarStartDb = 3.0F;
constexpr float kBarFullDb = 30.0F;
// The share of the capture each side of the centre a recording must cover
// for a list to be watched on it (it can't be retuned to fit).
constexpr double kRecordingUsableHalf = 0.45;

StringId listName(std::string_view id) {
    if (id == "pmr446") {
        return StringId::WatchListPmr446;
    }
    if (id == "lpd433") {
        return StringId::WatchListLpd433;
    }
    if (id == "marine") {
        return StringId::WatchListMarine;
    }
    return StringId::WatchListFound;
}

std::string_view modeName(dsp::DemodMode mode) { return mode == dsp::DemodMode::Am ? "AM" : "NFM"; }

std::pair<int64_t, int64_t> span(const device::ChannelList& list) {
    const auto [low, high] =
        std::ranges::minmax_element(list.channels, {}, &dsp::WatchChannel::frequencyHz);
    return {low->frequencyHz, high->frequencyHz};
}

}  // namespace

std::string_view channelListName(const UiKit& ui, std::string_view id) {
    return ui.tr(listName(id));
}

bool ChannelView::selectList(std::string_view id) {
    if (id == kFoundId) {
        m_list = static_cast<int>(m_lists->size());
        return true;
    }
    for (size_t i = 0; i < m_lists->size(); ++i) {
        if ((*m_lists)[i].id == id) {
            m_list = static_cast<int>(i);
            return true;
        }
    }
    return false;
}

std::optional<device::ChannelList> ChannelView::selectedList() const {
    if (m_list >= 0 && static_cast<size_t>(m_list) < m_lists->size()) {
        return (*m_lists)[static_cast<size_t>(m_list)];
    }
    return m_found;
}

void ChannelView::start(const device::ChannelList& list, int64_t centreHz) {
    m_watched = list;
    m_centreHz = centreHz;
    dsp::WatchConfig config;
    config.channels = list.channels;
    config.bandwidthHz = list.bandwidthHz;
    m_watch = std::make_unique<dsp::ChannelWatch>(std::move(config));
    m_levels.assign(list.channels.size(), dsp::kNoLevel);
}

void ChannelView::stop() { m_watch.reset(); }

void ChannelView::addRow(const device::SpectrumRow& row) {
    if (!m_watch || row.centerFrequencyHz != m_centreHz || row.dbfs.empty()) {
        return;
    }
    dsp::measureChannels(row.dbfs, row.centerFrequencyHz, row.sampleRateSps, m_watched.channels,
                         m_watched.bandwidthHz, m_levels);
    m_watch->update(m_levels, row.timeUtc);
}

bool ChannelView::covers(const device::ChannelList& list,
                         const device::ReceiverStatus& status) const {
    const uint32_t rate = status.source.sampleRateSps;
    if (status.tunable) {
        return dsp::watchCentre(list.channels, list.bandwidthHz, rate).has_value();
    }
    // A recording: the channels must already lie inside what it captured.
    const auto centre = static_cast<double>(status.source.centerFrequencyHz);
    return std::ranges::all_of(list.channels, [&](const dsp::WatchChannel& channel) {
        return std::abs(static_cast<double>(channel.frequencyHz) - centre) +
                   list.bandwidthHz / 2.0 <=
               kRecordingUsableHalf * rate;
    });
}

ChannelActions ChannelView::draw(UiKit& ui, ImVec2 pos, ImVec2 size, float controlsX,
                                 const device::ReceiverStatus& status, bool allowed) {
    ChannelActions actions;
    ImDrawList& drawList = *ImGui::GetWindowDrawList();
    const float pad = ui.spacing("16");
    const float width = size.x - 2.0F * pad;
    float y = pos.y + ui.spacing("8");
    drawControls(ui, ImVec2(controlsX, y), pos.x + size.x - pad, status, allowed, actions);
    y += ui.size("control") + ui.spacing("12");

    const std::optional<device::ChannelList> list =
        m_watch ? std::optional<device::ChannelList>(m_watched) : selectedList();
    const ImU32 secondary = ui.color("text/secondary");
    const float bodyWidth = std::min(width, 720.0F);
    if (!list) {
        ui.drawText(drawList, TypeRole::Body, ImVec2(pos.x + pad, y), secondary,
                    ui.tr(StringId::WatchFoundNone), bodyWidth);
        return actions;
    }

    // Status line: the list's span, size, mode and width; while watching,
    // how many are on air.
    const float lineHeight = ui.textSize(TypeRole::MonoSmall, "0").y;
    const auto [low, high] = span(*list);
    const std::string summary =
        std::format("{:.3f} – {:.3f} MHz · ", static_cast<double>(low) / 1e6,
                    static_cast<double>(high) / 1e6) +
        ui.trf(StringId::WatchSummary, list->channels.size(), modeName(list->mode),
               std::format("{:g}", list->bandwidthHz / 1000.0));
    ui.drawText(drawList, TypeRole::MonoSmall, ImVec2(pos.x + pad, y), secondary, summary);
    if (m_watch) {
        const size_t onAir = m_watch->onAirCount();
        const std::string count = ui.trf(StringId::WatchOnAirCount, onAir);
        const float right = pos.x + size.x - pad;
        const float countWidth = ui.textSize(TypeRole::MonoSmall, count).x;
        ui.drawText(drawList, TypeRole::MonoSmall, ImVec2(right - countWidth, y),
                    onAir > 0 ? ui.color("live") : ui.color("text/primary"), count);
        const std::string_view note = ui.tr(StringId::WatchWhile);
        const float noteWidth = ui.textSize(TypeRole::MonoSmall, note).x;
        const float noteX = right - countWidth - ui.spacing("24") - noteWidth;
        if (noteX > pos.x + pad + ui.textSize(TypeRole::MonoSmall, summary).x + ui.spacing("24")) {
            ui.drawText(drawList, TypeRole::MonoSmall, ImVec2(noteX, y), secondary, note);
        }
    }
    y += lineHeight + ui.spacing("12");

    // What is playing, or what the page does.
    if (m_watch) {
        drawNowPlaying(ui, ImVec2(pos.x + pad, y), width);
    } else {
        const bool covered = covers(*list, status);
        const std::string_view message =
            ui.tr(covered ? StringId::WatchIdle : StringId::WatchNotCovered);
        ui.drawTextCentered(drawList, TypeRole::Body, pos.x + pad, y, ui.size("control"),
                            covered ? secondary : ui.color("warning"), message);
    }
    y += ui.size("control") + ui.spacing("16");

    drawTiles(ui, ImVec2(pos.x + pad, y), ImVec2(width, pos.y + size.y - y - pad), *list);
    return actions;
}

void ChannelView::drawControls(UiKit& ui, ImVec2 pos, float right,
                               const device::ReceiverStatus& status, bool allowed,
                               ChannelActions& actions) {
    std::vector<std::string_view> labels;
    for (const device::ChannelList& list : *m_lists) {
        labels.push_back(ui.tr(listName(list.id)));
    }
    labels.push_back(ui.tr(StringId::WatchListFound));
    const int before = m_list;
    ui.segmented("##watchList", pos, labels.data(), static_cast<int>(labels.size()), m_list,
                 ui.tr(StringId::TipWatchList));
    const std::optional<device::ChannelList> list = selectedList();
    const bool covered = list && covers(*list, status);
    if (m_list != before && m_watch) {
        // While watching, the watch moves to the new list (or ends).
        if (covered && allowed) {
            actions.start = list;
        } else {
            actions.stop = true;
        }
    }

    if (m_watch) {
        const std::string_view stop = ui.tr(StringId::WatchStop);
        if (ui.button("##watchStop", ImVec2(right - ui.buttonWidth(stop, Icon::Stop), pos.y), stop,
                      ButtonKind::Secondary, Icon::Stop)) {
            actions.stop = true;
        }
        return;
    }
    const std::string_view start = ui.tr(StringId::WatchStart);
    if (ui.button("##watchStart", ImVec2(right - ui.buttonWidth(start), pos.y), start,
                  ButtonKind::Primary, Icon::None, allowed && covered)) {
        actions.start = list;
    }
    StringId tip = StringId::TipWatchStart;
    if (!allowed) {
        tip = StringId::ScanBlocked;
    } else if (!list) {
        tip = StringId::WatchFoundNone;
    } else if (!covered) {
        tip = StringId::WatchNotCovered;
    }
    UiKit::tooltip(ui.tr(tip));
}

void ChannelView::drawNowPlaying(UiKit& ui, ImVec2 pos, float width) {
    ImDrawList& drawList = *ImGui::GetWindowDrawList();
    const float height = ui.size("control");
    const float dot = ui.spacing("4");
    const auto current = m_watch->current();
    if (!current) {
        drawList.AddCircleFilled(ImVec2(pos.x + dot, pos.y + height * 0.5F), dot,
                                 ui.color("text/disabled"));
        ui.drawTextCentered(drawList, TypeRole::Heading, pos.x + 2.0F * dot + ui.spacing("8"),
                            pos.y, height, ui.color("text/secondary"),
                            ui.tr(StringId::WatchWaiting));
        return;
    }
    const dsp::WatchChannel& channel = m_watched.channels[*current];
    const dsp::ChannelWatch::Channel& state = m_watch->channels()[*current];
    const bool playing = m_watch->playing();
    drawList.AddCircleFilled(ImVec2(pos.x + dot, pos.y + height * 0.5F), dot,
                             playing ? ui.color("live") : ui.color("text/disabled"));
    float x = pos.x + 2.0F * dot + ui.spacing("8");
    const bool found = m_watched.id == kFoundId;
    if (!found) {
        x += ui.drawTextCentered(drawList, TypeRole::Heading, x, pos.y, height,
                                 ui.color("text/primary"),
                                 ui.trf(StringId::WatchChannel, channel.label)) +
             ui.spacing("16");
    }
    x += ui.drawTextCentered(drawList, TypeRole::MonoData, x, pos.y, height,
                             found ? ui.color("text/primary") : ui.color("text/secondary"),
                             formatFrequency(channel.frequencyHz)) +
         ui.spacing("16");
    if (playing) {
        const auto seconds = std::chrono::duration_cast<std::chrono::seconds>(
                                 std::chrono::system_clock::now() - state.since)
                                 .count();
        ui.drawTextCentered(
            drawList, TypeRole::Body, x, pos.y, height, ui.color("live"),
            ui.trf(StringId::WatchOnAirFor, formatDuration(std::max<int64_t>(seconds, 0))));
    } else if (state.lastHeard) {
        ui.drawTextCentered(drawList, TypeRole::Body, x, pos.y, height, ui.color("text/secondary"),
                            ui.trf(StringId::WatchLastHeard, ui.ago(*state.lastHeard)));
    }

    // Right: Hold (or Watch all), then Skip.
    const float right = pos.x + width;
    const bool held = m_watch->held().has_value();
    const std::string_view skip =
        ui.tr(state.skipped ? StringId::WatchUnskip : StringId::WatchSkip);
    const ImVec2 skipAt(right - ui.buttonWidth(skip), pos.y);
    if (ui.button("##watchSkip", skipAt, skip, ButtonKind::Secondary)) {
        m_watch->setSkipped(*current, !state.skipped);
    }
    UiKit::tooltip(ui.tr(StringId::TipWatchSkip));
    const std::string_view hold = ui.tr(held ? StringId::WatchRelease : StringId::WatchHold);
    const ImVec2 holdAt(skipAt.x - ui.spacing("8") - ui.buttonWidth(hold), pos.y);
    if (ui.button("##watchHold", holdAt, hold, ButtonKind::Secondary, Icon::None,
                  held || (channel.listenable && !state.skipped))) {
        m_watch->hold(held ? std::nullopt : current);
    }
    UiKit::tooltip(ui.tr(StringId::TipWatchHold));
}

void ChannelView::drawTiles(UiKit& ui, ImVec2 pos, ImVec2 size, const device::ChannelList& list) {
    if (size.x <= 0.0F || size.y <= 0.0F) {
        return;
    }
    const bool found = list.id == kFoundId;
    const TypeRole labelRole = found ? TypeRole::MonoData : TypeRole::Heading;
    const float inner = ui.spacing("12");
    const float gap = ui.spacing("8");
    const float bar = ui.spacing("4");
    const float labelHeight = ui.textSize(labelRole, "0").y;
    const float smallHeight = ui.textSize(TypeRole::MonoSmall, "0").y;
    // Wide enough for the longest frequency, or the label and a count.
    float minWidth = ui.textSize(labelRole, "888").x + ui.textSize(TypeRole::MonoSmall, "999×").x +
                     ui.spacing("8");
    for (const dsp::WatchChannel& channel : list.channels) {
        minWidth =
            std::max({minWidth,
                      ui.textSize(TypeRole::MonoSmall, formatShortFrequency(channel.frequencyHz)).x,
                      ui.textSize(labelRole, channel.label).x +
                          ui.textSize(TypeRole::MonoSmall, "999×").x + ui.spacing("8")});
    }
    minWidth += 2.0F * inner;
    const int columns = std::max(1, static_cast<int>((size.x + gap) / (minWidth + gap)));
    const float tileWidth =
        (size.x - gap * static_cast<float>(columns - 1)) / static_cast<float>(columns);
    const float tileHeight =
        inner + labelHeight + ui.spacing("2") + smallHeight + ui.spacing("8") + bar + inner;

    ImGui::SetCursorScreenPos(pos);
    if (!ImGui::BeginChild("##watchTiles", size, ImGuiChildFlags_None,
                           ImGuiWindowFlags_NoBackground)) {
        ImGui::EndChild();
        return;
    }
    ImDrawList& drawList = *ImGui::GetWindowDrawList();
    const ImVec2 origin = ImGui::GetCursorScreenPos();
    const float rounding = ui.radius("sm");
    const bool watching = m_watch && m_watched.id == list.id;
    const auto current = watching ? m_watch->current() : std::nullopt;
    const auto held = watching ? m_watch->held() : std::nullopt;
    const bool playing = watching && m_watch->playing();
    for (size_t i = 0; i < list.channels.size(); ++i) {
        const dsp::WatchChannel& channel = list.channels[i];
        const auto column = static_cast<float>(i % static_cast<size_t>(columns));
        const auto row = static_cast<float>(i / static_cast<size_t>(columns));  // whole rows
        const ImVec2 min(origin.x + column * (tileWidth + gap),
                         origin.y + row * (tileHeight + gap));
        const ImVec2 max(min.x + tileWidth, min.y + tileHeight);
        ImGui::SetCursorScreenPos(min);
        ImGui::PushID(static_cast<int>(i));
        ImGui::InvisibleButton(
            "##tile", ImVec2(tileWidth, tileHeight),
            ImGuiButtonFlags_MouseButtonLeft | ImGuiButtonFlags_MouseButtonRight);
        const bool hovered = ImGui::IsItemHovered();
        const dsp::ChannelWatch::Channel* state = watching ? &m_watch->channels()[i] : nullptr;
        const bool skipped = state != nullptr && state->skipped;
        if (watching && channel.listenable) {
            if (ImGui::IsItemClicked(ImGuiMouseButton_Left) && !skipped) {
                m_watch->hold(held == i ? std::nullopt : std::optional<size_t>(i));
            } else if (ImGui::IsItemClicked(ImGuiMouseButton_Right)) {
                m_watch->setSkipped(i, !skipped);
            }
        }

        // Ground and edge: held on accent/soft; playing, the accent edge;
        // on air, the live edge.
        const bool isHeld = held == i;
        const bool isPlaying = playing && current == i;
        const bool onAir = state != nullptr && state->onAir;
        drawList.AddRectFilled(min, max,
                               isHeld    ? ui.color("accent/soft")
                               : hovered ? ui.color("bg/hover")
                                         : ui.color("bg/surface"),
                               rounding);
        if (isPlaying) {
            drawList.AddRect(min, max, ui.color("accent"), rounding, 2.0F * ui.border());
        } else {
            drawList.AddRect(min, max, onAir ? ui.color("live") : ui.color("border/subtle"),
                             rounding, ui.border());
        }

        // Label and, on the right, the calls counted (or why it isn't played).
        const ImU32 labelColor = skipped ? ui.color("text/disabled") : ui.color("text/primary");
        const ImVec2 labelAt(min.x + inner, min.y + inner);
        ui.drawText(drawList, labelRole, labelAt, labelColor, channel.label);
        std::string corner;
        TypeRole cornerRole = TypeRole::MonoSmall;
        if (!channel.listenable) {
            corner = upperCase(ui.tr(StringId::WatchData));
            cornerRole = TypeRole::Caption;
        } else if (skipped) {
            corner = upperCase(ui.tr(StringId::WatchSkipped));
            cornerRole = TypeRole::Caption;
        } else if (state != nullptr && state->transmissions > 0) {
            corner = std::format("{}×", state->transmissions);
        }
        if (!corner.empty()) {
            const ImVec2 cornerSize = ui.textSize(cornerRole, corner);
            ui.drawText(drawList, cornerRole,
                        ImVec2(max.x - inner - cornerSize.x,
                               labelAt.y + (labelHeight - cornerSize.y) * 0.5F),
                        ui.color("text/secondary"), corner);
        }
        // Frequency (for Found, the label already is one).
        const float freqY = labelAt.y + labelHeight + ui.spacing("2");
        if (!found) {
            ui.drawText(drawList, TypeRole::MonoSmall, ImVec2(min.x + inner, freqY),
                        skipped ? ui.color("text/disabled") : ui.color("text/secondary"),
                        formatShortFrequency(channel.frequencyHz));
        }
        // Level over the floor.
        const float barY = freqY + smallHeight + ui.spacing("8");
        const ImVec2 trackMin(min.x + inner, barY);
        const ImVec2 trackMax(max.x - inner, barY + bar);
        drawList.AddRectFilled(trackMin, trackMax, ui.color("border/subtle"), bar * 0.5F);
        if (state != nullptr && state->levelDb != dsp::kNoLevel) {
            const float share = std::clamp(
                (state->aboveFloorDb() - kBarStartDb) / (kBarFullDb - kBarStartDb), 0.0F, 1.0F);
            if (share > 0.0F) {
                drawList.AddRectFilled(
                    trackMin, ImVec2(trackMin.x + (trackMax.x - trackMin.x) * share, trackMax.y),
                    onAir ? ui.color("live") : ui.color("text/disabled"), bar * 0.5F);
            }
        }

        // Tooltip: the channel, its counts, and what a click does.
        if (hovered) {
            std::string tip = found ? formatFrequency(channel.frequencyHz)
                                    : ui.trf(StringId::WatchChannel, channel.label) + " · " +
                                          formatFrequency(channel.frequencyHz);
            if (state != nullptr) {
                const auto airtime =
                    std::chrono::duration_cast<std::chrono::seconds>(state->airtime).count();
                tip += "\n" + ui.trf(StringId::WatchTileStats, state->transmissions,
                                     formatDuration(airtime));
                if (state->lastHeard) {
                    tip += "\n" + ui.trf(StringId::WatchLastHeard, ui.ago(*state->lastHeard));
                }
            }
            if (!channel.listenable) {
                tip += "\n\n" + std::string(ui.tr(StringId::TipWatchData));
            } else if (watching) {
                tip += "\n\n" + std::string(ui.tr(StringId::TipWatchTile));
            }
            UiKit::tooltip(tip);
        }
        ImGui::PopID();
    }
    // The content's extent, so the child scrolls when the tiles overflow.
    const size_t rows =
        (list.channels.size() + static_cast<size_t>(columns) - 1) / static_cast<size_t>(columns);
    ImGui::SetCursorScreenPos(
        ImVec2(origin.x, origin.y + static_cast<float>(rows) * (tileHeight + gap)));
    ImGui::Dummy(ImVec2(0.0F, 0.0F));
    ImGui::EndChild();
}

}  // namespace zarescope::ui
