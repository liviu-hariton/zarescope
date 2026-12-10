// SPDX-License-Identifier: GPL-3.0-or-later
//
// ScannerView: the Scanner tab, the band survey (docs/DECISIONS.md,
// 2026-12-11). What is on the air nearby, across a range wider than the
// stick sees at once.
//
//   controls   the range (PMR446, 433 MHz, 868 MHz, airband, marine, VHF,
//              UHF, everything), Clear, Start/Stop scan
//   status     the range in MHz, the legend, and while scanning the sweep
//              and step, and that the waterfall and listening pause
//   spectrum   the whole range: the highest level seen in each place as an
//              accent/soft fill, the latest sweep as the accent line, the
//              selected signal as a dashed accent line
//   band strip the band plan under it (bg/raised blocks, names where they
//              fit, every name on hover)
//   signals    what stood out above the noise, strongest first: frequency,
//              band, level over the noise, how often heard, when last
//              (a live dot and "on air" while it still transmits), and
//              Listen, which stops the scan and tunes there in the band's
//              mode. Data, digital and encrypted bands say so instead: they
//              are shown, never decoded.
//
// The view owns the dsp::BandSurvey that the receiver's survey steps are
// folded into; the results stay on screen after the scan stops.
//
// The tab has three pages, switched at the left of the controls row: Bands
// (the survey, above), Channels (ChannelView, the channel watch) and Devices
// (DeviceView, the sensors rtl_433 decodes). Watch these, on the Bands page,
// hands the voice signals found to the Channels page as the list Found.

#pragma once

#include "device/BandPlan.h"
#include "device/Receiver.h"
#include "dsp/BandSurvey.h"
#include "ui/ChannelView.h"
#include "ui/DeviceView.h"
#include "ui/UiKit.h"

#include <chrono>
#include <memory>
#include <optional>
#include <string_view>
#include <vector>

namespace zarescope::ui {

// What the user asked for in the Scanner tab this frame.
struct ScannerActions {
    std::optional<dsp::SurveyConfig> start;  // (re)start with this range
    bool stop = false;
    struct Listen {
        int64_t frequencyHz = 0;
        dsp::DemodMode mode = dsp::DemodMode::Nfm;
    };
    std::optional<Listen> listen;
    bool connect = false;  // "Connect receiver" (the source can't be retuned)
    ChannelActions channels;  // the Channels page
    DeviceActions devices;    // the Devices page
};

// True for a range id selectRange() knows (for the command line).
bool scanRangeExists(std::string_view id);

class ScannerView {
public:
    ScannerView(const device::BandPlan* plan, const std::vector<device::ChannelList>* lists)
        : m_plan(plan), m_channelView(lists) {}

    // Folds one measured hop in (every frame, whichever tab is open).
    void addStep(const device::SurveyStep& step);

    // `allowed`: the user may start a scan (no recording, no pass holding
    // the receiver).
    ScannerActions draw(UiKit& ui, ImVec2 pos, ImVec2 size, const device::ReceiverStatus& status,
                        const integrations::Rtl433Status& rtl433, bool allowed);

    // Signals found so far (for the tab's label).
    [[nodiscard]] size_t signalCount() const { return m_signals.size(); }

    // Picks a range by its id (pmr446, 433, 868, airband, marine, vhf, uhf,
    // all) and starts its results afresh; its config, or nullopt if unknown.
    std::optional<dsp::SurveyConfig> selectRange(std::string_view id);

    // The range chosen, as a survey config.
    [[nodiscard]] dsp::SurveyConfig selectedConfig() const;

    // The Channels page and its watch.
    [[nodiscard]] ChannelView& channels() { return m_channelView; }
    void showChannels() { m_page = 1; }
    // The Devices page.
    [[nodiscard]] DeviceView& devices() { return m_deviceView; }
    void showDevices() { m_page = 2; }

    // The voice signals found, as a channel list: those of the commonest
    // mode, as many as fit in one tuning at `sampleRateSps` (nullopt: none).
    [[nodiscard]] std::optional<device::ChannelList> foundList(uint32_t sampleRateSps) const;

private:
    void drawControls(UiKit& ui, ImVec2 pos, float right, const device::ReceiverStatus& status,
                      bool allowed, ScannerActions& actions);
    void drawSpectrum(UiKit& ui, ImVec2 pos, ImVec2 size, const device::ReceiverStatus& status);
    void drawSignals(UiKit& ui, ImVec2 pos, ImVec2 size, bool scanning, ScannerActions& actions);
    void refreshSignals(const device::ReceiverStatus& status);
    [[nodiscard]] const device::Band* bandAt(int64_t frequencyHz) const;

    const device::BandPlan* m_plan;
    ChannelView m_channelView;
    DeviceView m_deviceView;
    int m_page = 0;  // 0 Bands, 1 Channels, 2 Devices
    int m_range = 0;
    std::unique_ptr<dsp::BandSurvey> m_survey;
    // The signals and the level range, recomputed a few times a second.
    std::vector<dsp::SurveySignal> m_signals;
    std::chrono::steady_clock::time_point m_refreshed;
    float m_floorDb = -100.0F;
    float m_ceilingDb = -20.0F;
    std::optional<int64_t> m_selected;  // a signal's centre
    bool m_scrollToSelected = false;
    // One value per pixel column of the plot (reused each frame).
    std::vector<float> m_columnLatest;
    std::vector<float> m_columnPeak;
};

}  // namespace zarescope::ui
