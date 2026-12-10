// SPDX-License-Identifier: GPL-3.0-or-later
//
// ChannelView: the Scanner tab's Channels page, the channel watch
// (dsp::ChannelWatch, docs/DECISIONS.md, 2026-12-11). A list of channels
// watched at once from one tuning; the busy one plays.
//
//   controls     the list (PMR446, LPD433, marine, or Found: the voice
//                signals the band sweep found), Start/Stop watching
//   status       the list's span, channel count, mode and width; while
//                watching, how many are on air
//   now playing  the current channel, its frequency and whether it is on
//                air (and for how long) or when it was last heard; Hold
//                (this channel only) and Skip (never play it)
//   channels     one tile per channel: its label, frequency, a level bar
//                over its noise floor, calls counted. On air: a live
//                border; playing: the accent border; held: accent/soft.
//                Click to hold, right-click to skip.
//
// The view owns the watch; MainWindow starts and stops it, feeds it the
// waterfall's rows (addRow) and follows current() with the VFO and the
// demodulator's squelch.

#pragma once

#include "device/ChannelLists.h"
#include "device/Receiver.h"
#include "dsp/ChannelWatch.h"
#include "ui/UiKit.h"

#include <memory>
#include <optional>
#include <string_view>
#include <vector>

namespace zarescope::ui {

// A list's name for the UI ("PMR446", "Marine", "Found").
std::string_view channelListName(const UiKit& ui, std::string_view id);

// What the user asked for on the Channels page this frame.
struct ChannelActions {
    std::optional<device::ChannelList> start;
    bool stop = false;
};

class ChannelView {
public:
    explicit ChannelView(const std::vector<device::ChannelList>* lists) : m_lists(lists) {}

    // `allowed`: the user may control the receiver. `x` is where the list
    // control starts in the controls row (the page switch is left of it).
    ChannelActions draw(UiKit& ui, ImVec2 pos, ImVec2 size, float controlsX,
                        const device::ReceiverStatus& status, bool allowed);

    // A watch of `list`, the stick tuned to `centreHz`.
    void start(const device::ChannelList& list, int64_t centreHz);
    void stop();
    // Measures the channels in one waterfall row (only rows at the watch's
    // tuning count).
    void addRow(const device::SpectrumRow& row);

    [[nodiscard]] bool watching() const { return m_watch != nullptr; }
    [[nodiscard]] dsp::ChannelWatch* watch() { return m_watch.get(); }
    [[nodiscard]] const dsp::ChannelWatch* watch() const { return m_watch.get(); }
    [[nodiscard]] const device::ChannelList& watchedList() const { return m_watched; }
    [[nodiscard]] int64_t centreHz() const { return m_centreHz; }

    // The voice signals the band sweep found, as a list (nullopt: none).
    void setFound(std::optional<device::ChannelList> list) { m_found = std::move(list); }
    // Picks a list by id (pmr446, lpd433, marine; for the command line).
    bool selectList(std::string_view id);
    // The list chosen, if there is one (Found may be empty).
    [[nodiscard]] std::optional<device::ChannelList> selectedList() const;

private:
    void drawControls(UiKit& ui, ImVec2 pos, float right, const device::ReceiverStatus& status,
                      bool allowed, ChannelActions& actions);
    void drawNowPlaying(UiKit& ui, ImVec2 pos, float width);
    void drawTiles(UiKit& ui, ImVec2 pos, ImVec2 size, const device::ChannelList& list);
    [[nodiscard]] bool covers(const device::ChannelList& list,
                              const device::ReceiverStatus& status) const;

    const std::vector<device::ChannelList>* m_lists;
    std::optional<device::ChannelList> m_found;
    int m_list = 0;  // an index into m_lists, or m_lists->size() for Found
    std::unique_ptr<dsp::ChannelWatch> m_watch;
    device::ChannelList m_watched;
    int64_t m_centreHz = 0;
    std::vector<float> m_levels;
};

}  // namespace zarescope::ui
