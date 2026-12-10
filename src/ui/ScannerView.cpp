// SPDX-License-Identifier: GPL-3.0-or-later

#include "ui/ScannerView.h"

#include "ui/Format.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <format>
#include <string>
#include <utility>

namespace zarescope::ui {

namespace {

struct Range {
    std::string_view id;  // for --scan
    StringId label;
    int64_t startHz;
    int64_t stopHz;
};

// The ranges offered. The narrow ones are one or two hops (a second a
// sweep); Everything is the stick's whole range, about a minute a sweep.
constexpr std::array<Range, 8> kRanges{{
    {"pmr446", StringId::ScanRangePmr446, 445'900'000, 446'300'000},
    {"433", StringId::ScanRange433, 432'000'000, 435'000'000},
    {"868", StringId::ScanRange868, 863'000'000, 870'000'000},
    {"airband", StringId::ScanRangeAirband, 118'000'000, 137'000'000},
    {"marine", StringId::ScanRangeMarine, 155'500'000, 162'500'000},
    {"vhf", StringId::ScanRangeVhf, 108'000'000, 174'000'000},
    {"uhf", StringId::ScanRangeUhf, 400'000'000, 470'000'000},
    {"all", StringId::ScanRangeAll, 24'000'000, 1'766'000'000},
}};

// A signal is a run of bins whose peak stood this far over the noise floor.
constexpr float kThresholdDb = 10.0F;
constexpr auto kRefresh = std::chrono::milliseconds(250);
constexpr size_t kMaxRows = 200;
// About how long one hop takes (DECISIONS.md), to judge "on air".
constexpr double kHopSeconds = 0.07;
// A click on the plot picks the nearest signal this close (points).
constexpr float kPickPx = 8.0F;

std::optional<StringId> bandName(std::string_view id) {
    static constexpr std::array<std::pair<std::string_view, StringId>, 25> kNames{{
        {"cb", StringId::BandCb},
        {"amateur-10m", StringId::BandAmateur10m},
        {"amateur-6m", StringId::BandAmateur6m},
        {"fm-broadcast", StringId::BandFmBroadcast},
        {"air-navigation", StringId::BandAirNavigation},
        {"airband", StringId::BandAirband},
        {"weather-satellites", StringId::BandWeatherSatellites},
        {"amateur-2m", StringId::BandAmateur2m},
        {"aprs", StringId::BandAprs},
        {"marine", StringId::BandMarine},
        {"ais", StringId::BandAis},
        {"dab", StringId::BandDab},
        {"tetra", StringId::BandTetra},
        {"amateur-70cm", StringId::BandAmateur70cm},
        {"lpd433", StringId::BandLpd433},
        {"sensors-433", StringId::BandSensors433},
        {"pmr446", StringId::BandPmr446},
        {"dvb-t", StringId::BandDvbT},
        {"mobile-800", StringId::BandMobile800},
        {"sensors-868", StringId::BandSensors868},
        {"mobile-900", StringId::BandMobile900},
        {"adsb", StringId::BandAdsb},
        {"amateur-23cm", StringId::BandAmateur23cm},
        {"inmarsat", StringId::BandInmarsat},
        {"gnss", StringId::BandGnss},
    }};
    for (const auto& [key, name] : kNames) {
        if (key == id) {
            return name;
        }
    }
    return std::nullopt;
}

std::string nameOf(const UiKit& ui, const device::Band& band) {
    const auto name = bandName(band.id);
    return name ? std::string(ui.tr(*name)) : band.id;
}

std::string_view modeName(dsp::DemodMode mode) {
    switch (mode) {
    case dsp::DemodMode::Wfm: return "WFM";
    case dsp::DemodMode::Nfm: return "NFM";
    case dsp::DemodMode::Am: return "AM";
    case dsp::DemodMode::Off: break;
    }
    return "";
}

// How a signal in `band` can be listened to: its mode, or Off when it can't
// (data, digital, encrypted). Outside the plan: NFM, the likeliest.
dsp::DemodMode listenMode(const device::Band* band) {
    if (band == nullptr) {
        return dsp::DemodMode::Nfm;
    }
    if (band->kind == device::BandKind::Digital || band->kind == device::BandKind::Encrypted) {
        return dsp::DemodMode::Off;
    }
    return band->mode;
}

// "432.000 – 435.000 MHz".
std::string rangeText(int64_t startHz, int64_t stopHz) {
    return std::format("{:.3f} – {:.3f} MHz", static_cast<double>(startHz) / 1e6,
                       static_cast<double>(stopHz) / 1e6);
}

// A found signal on its mode's channel grid: NFM on 6.25 kHz (PMR446 sits
// on it), AM on the airband's 8.33 kHz (25 kHz / 3, kept exact: a whole
// 8333 Hz step would drift by kilohertz at 118 MHz).
int64_t snapToGrid(int64_t frequencyHz, dsp::DemodMode mode) {
    const int64_t parts = mode == dsp::DemodMode::Am ? 3 : 4;
    const auto step = static_cast<double>(25'000) / static_cast<double>(parts);
    const auto index = std::llround(static_cast<double>(frequencyHz) / step);
    return index * 25'000 / parts;
}

}  // namespace

std::optional<device::ChannelList> ScannerView::foundList(uint32_t sampleRateSps) const {
    std::optional<device::ChannelList> best;
    for (const dsp::DemodMode mode : {dsp::DemodMode::Nfm, dsp::DemodMode::Am}) {
        // The voice signals in a band of this mode, on its channel grid.
        std::vector<int64_t> frequencies;
        for (const dsp::SurveySignal& signal : m_signals) {
            const device::Band* band = bandAt(signal.centreHz);
            if (band == nullptr || band->kind != device::BandKind::Voice || band->mode != mode) {
                continue;
            }
            frequencies.push_back(snapToGrid(signal.centreHz, mode));
        }
        std::ranges::sort(frequencies);
        const auto [last, end] = std::ranges::unique(frequencies);
        frequencies.erase(last, end);
        // The window of one tuning that holds the most of them.
        const double bandwidth = dsp::defaultBandwidthHz(mode);
        const auto window = static_cast<int64_t>(0.8 * sampleRateSps - 2.0 * bandwidth);
        size_t bestFirst = 0;
        size_t bestCount = 0;
        for (size_t first = 0, stop = 0; first < frequencies.size(); ++first) {
            stop = std::max(stop, first);
            while (stop < frequencies.size() && frequencies[stop] - frequencies[first] <= window &&
                   stop - first < device::kMaxWatchChannels) {
                ++stop;
            }
            if (stop - first > bestCount) {
                bestFirst = first;
                bestCount = stop - first;
            }
        }
        if (bestCount == 0 || (best && best->channels.size() >= bestCount)) {
            continue;
        }
        device::ChannelList list{
            .id = "found", .mode = mode, .bandwidthHz = bandwidth, .channels = {}};
        for (size_t i = bestFirst; i < bestFirst + bestCount; ++i) {
            list.channels.push_back({formatShortFrequency(frequencies[i]), frequencies[i], true});
        }
        if (dsp::watchCentre(list.channels, list.bandwidthHz, sampleRateSps)) {
            best = std::move(list);
        }
    }
    return best;
}

bool scanRangeExists(std::string_view id) {
    return std::any_of(kRanges.begin(), kRanges.end(),
                       [&](const Range& range) { return range.id == id; });
}

std::optional<dsp::SurveyConfig> ScannerView::selectRange(std::string_view id) {
    for (size_t i = 0; i < kRanges.size(); ++i) {
        if (kRanges[i].id == id) {
            m_range = static_cast<int>(i);
            m_survey = std::make_unique<dsp::BandSurvey>(selectedConfig());
            m_signals.clear();
            m_selected.reset();
            m_refreshed = {};
            return selectedConfig();
        }
    }
    return std::nullopt;
}

dsp::SurveyConfig ScannerView::selectedConfig() const {
    const Range& range = kRanges[static_cast<size_t>(m_range)];
    dsp::SurveyConfig config;
    config.startHz = range.startHz;
    config.stopHz = range.stopHz;
    config.fftSize = dsp::surveyFftSize(range.stopHz - range.startHz);
    return config;
}

void ScannerView::addStep(const device::SurveyStep& step) {
    if (m_survey) {
        m_survey->addStep(step.centerFrequencyHz, step.sampleRateSps, step.dbfs, step.timeUtc);
    }
}

const device::Band* ScannerView::bandAt(int64_t frequencyHz) const {
    return m_plan == nullptr ? nullptr : m_plan->find(frequencyHz);
}

void ScannerView::refreshSignals(const device::ReceiverStatus& status) {
    const auto now = std::chrono::steady_clock::now();
    if (!m_survey || now - m_refreshed < kRefresh) {
        return;
    }
    m_refreshed = now;
    // "On air": stood out within the last two and a half sweeps or so.
    const double sweepSeconds =
        static_cast<double>(std::max<size_t>(status.surveyHops, 1)) * kHopSeconds;
    const auto window = std::chrono::duration_cast<dsp::BandSurvey::Clock::duration>(
        std::chrono::duration<double>(std::max(5.0, 2.5 * sweepSeconds)));
    m_signals = m_survey->signals(kThresholdDb, std::max(3.0 * m_survey->binHz(), 5'000.0),
                                  dsp::BandSurvey::Clock::now(), window);
    if (m_signals.size() > kMaxRows) {
        m_signals.resize(kMaxRows);
    }
    if (!m_channelView.watching() || m_channelView.watchedList().id != "found") {
        m_channelView.setFound(foundList(status.source.sampleRateSps));
    }
    // The level axis: from under the lowest noise floor to over the highest
    // peak, in whole 10 dB, at least 40 dB tall.
    float lowest = 0.0F;
    float highest = -200.0F;
    bool any = false;
    const auto& floors = m_survey->floor();
    const auto& peaks = m_survey->peak();
    for (size_t i = 0; i < peaks.size(); ++i) {
        if (peaks[i] == dsp::BandSurvey::kNoData) {
            continue;
        }
        lowest = any ? std::min(lowest, floors[i]) : floors[i];
        highest = std::max(highest, peaks[i]);
        any = true;
    }
    if (any) {
        m_floorDb = std::floor((lowest - 6.0F) / 10.0F) * 10.0F;
        m_ceilingDb = std::max(std::ceil((highest + 6.0F) / 10.0F) * 10.0F, m_floorDb + 40.0F);
    }
}

ScannerActions ScannerView::draw(UiKit& ui, ImVec2 pos, ImVec2 size,
                                 const device::ReceiverStatus& status,
                                 const integrations::Rtl433Status& rtl433, bool allowed) {
    ScannerActions actions;
    ImDrawList& drawList = *ImGui::GetWindowDrawList();
    const float pad = ui.spacing("16");
    refreshSignals(status);

    // The page switch, at the left of the controls row.
    const std::array<std::string_view, 3> pages{ui.tr(StringId::ScanPageBands),
                                                ui.tr(StringId::ScanPageChannels),
                                                ui.tr(StringId::ScanPageDevices)};
    const ImVec2 switchAt(pos.x + pad, pos.y + ui.spacing("8"));
    ui.segmented("##scanPage", switchAt, pages.data(), static_cast<int>(pages.size()), m_page,
                 ui.tr(StringId::TipScanPage));
    const float controlsX = switchAt.x +
                            ui.segmentedWidth(pages.data(), static_cast<int>(pages.size())) +
                            ui.spacing("24");
    if (m_page == 1) {
        actions.channels = m_channelView.draw(ui, pos, size, controlsX, status, allowed);
        return actions;
    }
    if (m_page == 2) {
        actions.devices = m_deviceView.draw(ui, pos, size, controlsX, status, rtl433, allowed);
        return actions;
    }

    // A recording can't be retuned: say so, and offer a receiver.
    if (!status.tunable) {
        const std::string_view message = ui.tr(StringId::ScanNeedsReceiver);
        const std::string_view connect = ui.tr(StringId::ConnectReceiver);
        const ImVec2 textSize = ui.textSize(TypeRole::Body, message);
        const float blockHeight = textSize.y + ui.spacing("16") + ui.size("control");
        ImVec2 at(pos.x + (size.x - textSize.x) * 0.5F, pos.y + (size.y - blockHeight) * 0.5F);
        ui.drawText(drawList, TypeRole::Body, at, ui.color("text/secondary"), message);
        at = ImVec2(pos.x + (size.x - ui.buttonWidth(connect)) * 0.5F,
                    at.y + textSize.y + ui.spacing("16"));
        actions.connect = ui.button("##scanConnect", at, connect, ButtonKind::Primary);
        return actions;
    }

    const bool scanning = status.surveying;

    float y = pos.y + ui.spacing("8");
    const float width = size.x - 2.0F * pad;
    drawControls(ui, ImVec2(controlsX, y), pos.x + size.x - pad, status, allowed, actions);
    y += ui.size("control") + ui.spacing("12");

    // The status line: the range and the legend on the left; the sweep's
    // progress on the right while scanning.
    const dsp::SurveyConfig shown = m_survey ? m_survey->config() : selectedConfig();
    const float lineHeight = ui.textSize(TypeRole::MonoSmall, "0").y;
    const ImU32 secondary = ui.color("text/secondary");
    float x = pos.x + pad;
    const std::string range = rangeText(shown.startHz, shown.stopHz);
    ui.drawText(drawList, TypeRole::MonoSmall, ImVec2(x, y), secondary, range);
    x += ui.textSize(TypeRole::MonoSmall, range).x + ui.spacing("24");
    // Legend: a line swatch, then a fill swatch, each with its label.
    const float swatch = ui.spacing("16");
    const float mid = y + lineHeight * 0.5F;
    drawList.AddLine(ImVec2(x, mid), ImVec2(x + swatch, mid), ui.color("accent"), 1.5F);
    x += swatch + ui.spacing("8");
    const std::string_view latest = ui.tr(StringId::ScanLegendLatest);
    ui.drawText(drawList, TypeRole::MonoSmall, ImVec2(x, y), secondary, latest);
    x += ui.textSize(TypeRole::MonoSmall, latest).x + ui.spacing("16");
    drawList.AddRectFilled(ImVec2(x, y + 2.0F), ImVec2(x + swatch, y + lineHeight - 2.0F),
                           ui.color("accent/soft"));
    drawList.AddLine(ImVec2(x, y + 2.0F), ImVec2(x + swatch, y + 2.0F), ui.color("text/secondary"),
                     ui.border());
    x += swatch + ui.spacing("8");
    const std::string_view peak = ui.tr(StringId::ScanLegendPeak);
    ui.drawText(drawList, TypeRole::MonoSmall, ImVec2(x, y), secondary, peak);
    x += ui.textSize(TypeRole::MonoSmall, peak).x + ui.spacing("24");
    if (scanning) {
        const std::string progress = ui.trf(StringId::ScanProgress, status.surveySweeps + 1,
                                            status.surveyHop, status.surveyHops);
        const float progressWidth = ui.textSize(TypeRole::MonoSmall, progress).x;
        const float right = pos.x + size.x - pad;
        ui.drawText(drawList, TypeRole::MonoSmall, ImVec2(right - progressWidth, y),
                    ui.color("text/primary"), progress);
        const std::string_view paused = ui.tr(StringId::ScanPausesOthers);
        const float pausedWidth = ui.textSize(TypeRole::MonoSmall, paused).x;
        if (right - progressWidth - ui.spacing("24") - pausedWidth > x) {
            ui.drawText(drawList, TypeRole::MonoSmall,
                        ImVec2(right - progressWidth - ui.spacing("24") - pausedWidth, y),
                        secondary, paused);
        }
    }
    y += lineHeight + ui.spacing("8");

    // The spectrum with its band strip and axis, then the signals.
    const float remaining = pos.y + size.y - y - pad;
    const float spectrumHeight = std::clamp(remaining * 0.48F, 180.0F, 380.0F);
    drawSpectrum(ui, ImVec2(pos.x + pad, y), ImVec2(width, spectrumHeight), status);
    y += spectrumHeight + ui.spacing("16");
    drawSignals(ui, ImVec2(pos.x + pad, y), ImVec2(width, pos.y + size.y - y - pad), scanning,
                actions);
    return actions;
}

void ScannerView::drawControls(UiKit& ui, ImVec2 pos, float right,
                               const device::ReceiverStatus& status, bool allowed,
                               ScannerActions& actions) {
    const bool scanning = status.surveying;
    std::array<std::string_view, kRanges.size()> labels{};
    for (size_t i = 0; i < kRanges.size(); ++i) {
        labels[i] = ui.tr(kRanges[i].label);
    }
    const int before = m_range;
    ui.segmented("##scanRange", pos, labels.data(), static_cast<int>(labels.size()), m_range,
                 ui.tr(StringId::TipScanRange));
    if (m_range != before) {
        // A new range starts afresh; while scanning, the scan moves to it.
        m_survey = std::make_unique<dsp::BandSurvey>(selectedConfig());
        m_signals.clear();
        m_selected.reset();
        m_refreshed = {};
        if (scanning) {
            actions.start = selectedConfig();
        }
    }

    // Right: Watch these, Clear, then Start or Stop.
    const std::string_view startLabel = ui.tr(scanning ? StringId::ScanStop : StringId::ScanStart);
    const Icon startIcon = scanning ? Icon::Stop : Icon::None;
    const float startWidth = ui.buttonWidth(startLabel, startIcon);
    const ImVec2 startAt(right - startWidth, pos.y);
    if (scanning) {
        if (ui.button("##scanStop", startAt, startLabel, ButtonKind::Secondary, Icon::Stop)) {
            actions.stop = true;
        }
    } else {
        if (ui.button("##scanStart", startAt, startLabel, ButtonKind::Primary, Icon::None,
                      allowed)) {
            const dsp::SurveyConfig config = selectedConfig();
            if (!m_survey || m_survey->config().startHz != config.startHz ||
                m_survey->config().stopHz != config.stopHz) {
                m_survey = std::make_unique<dsp::BandSurvey>(config);
                m_signals.clear();
                m_selected.reset();
            }
            m_refreshed = {};
            actions.start = config;
        }
        UiKit::tooltip(ui.tr(allowed ? StringId::ScanPausesOthers : StringId::ScanBlocked));
    }
    const std::string_view clear = ui.tr(StringId::ScanClear);
    const ImVec2 clearAt(startAt.x - ui.spacing("8") - ui.buttonWidth(clear), pos.y);
    if (ui.button("##scanClear", clearAt, clear, ButtonKind::Secondary, Icon::None,
                  m_survey && m_survey->steps() > 0)) {
        m_survey->clear();
        m_signals.clear();
        m_selected.reset();
        m_refreshed = {};
    }
    UiKit::tooltip(ui.tr(StringId::TipScanClear));
    const std::string_view watch = ui.tr(StringId::ScanWatchThese);
    const ImVec2 watchAt(clearAt.x - ui.spacing("8") - ui.buttonWidth(watch), pos.y);
    const auto found = foundList(status.source.sampleRateSps);
    if (ui.button("##scanWatch", watchAt, watch, ButtonKind::Secondary, Icon::None,
                  allowed && found.has_value())) {
        m_channelView.setFound(found);
        m_channelView.selectList("found");
        m_page = 1;
        actions.channels.start = found;
    }
    UiKit::tooltip(ui.tr(StringId::TipScanWatchThese));
}

void ScannerView::drawSpectrum(UiKit& ui, ImVec2 pos, ImVec2 size,
                               const device::ReceiverStatus& status) {
    ImDrawList& drawList = *ImGui::GetWindowDrawList();
    const ImU32 axisText = ui.color("text/secondary");
    const ImU32 grid = ui.color("border/subtle");
    const float pad = ui.spacing("8");
    const float gutter = ui.textSize(TypeRole::MonoSmall, "−100").x + 2.0F * pad;
    const float axisHeight = ui.textSize(TypeRole::MonoSmall, "0").y + pad;
    const float stripHeight = ui.size("controlCompact");
    const float plotX = pos.x + gutter;
    const float plotW = std::max(1.0F, size.x - gutter);
    const float plotTop = pos.y;
    const float plotH = std::max(1.0F, size.y - stripHeight - axisHeight - ui.spacing("4"));
    const float plotBottom = plotTop + plotH;
    const float stripTop = plotBottom + ui.spacing("4");

    const dsp::SurveyConfig config = m_survey ? m_survey->config() : selectedConfig();
    const auto lo = static_cast<double>(config.startHz);
    const auto hi = static_cast<double>(config.stopHz);
    auto hzToX = [&](double hz) {
        return plotX + static_cast<float>((hz - lo) / (hi - lo)) * plotW;
    };
    auto xToHz = [&](float x) {
        return static_cast<int64_t>(
            std::llround(lo + (static_cast<double>(x - plotX) / plotW) * (hi - lo)));
    };
    auto dbToY = [&](float db) {
        const float t = (db - m_floorDb) / (m_ceilingDb - m_floorDb);
        return plotBottom - std::clamp(t, 0.0F, 1.0F) * plotH;
    };

    // Grid: level lines with their labels in the gutter, frequency lines
    // with their labels under the band strip.
    const double dbStep =
        niceStep(m_ceilingDb - m_floorDb, std::max(2, static_cast<int>(plotH / 40.0F)));
    ui.drawText(drawList, TypeRole::MonoSmall, ImVec2(pos.x, plotTop), axisText, "dBFS");
    const float unitHeight = ui.textSize(TypeRole::MonoSmall, "dBFS").y;
    for (const double t : axisTicks(m_floorDb, m_ceilingDb, dbStep)) {
        const float gy = dbToY(static_cast<float>(t));
        drawList.AddLine(ImVec2(plotX, gy), ImVec2(plotX + plotW, gy), grid, ui.border());
        const std::string label = formatSigned(t, 0);
        const ImVec2 labelSize = ui.textSize(TypeRole::MonoSmall, label);
        const float labelY = std::clamp(gy - labelSize.y * 0.5F, plotTop, plotBottom - labelSize.y);
        if (labelY >= plotTop + unitHeight) {
            ui.drawText(drawList, TypeRole::MonoSmall, ImVec2(plotX - pad - labelSize.x, labelY),
                        axisText, label);
        }
    }
    const double spanMHz = (hi - lo) / 1e6;
    const double step = niceStep(spanMHz, std::max(2, static_cast<int>(plotW / 120.0F)));
    const int decimals = decimalsFor(step);
    const float axisY = stripTop + stripHeight + ui.spacing("4");
    for (const double t : axisTicks(lo / 1e6, hi / 1e6, step)) {
        const float gx = hzToX(t * 1e6);
        drawList.AddLine(ImVec2(gx, plotTop), ImVec2(gx, plotBottom), grid, ui.border());
        const std::string label = std::format("{:.{}f}", t, decimals);
        const float labelWidth = ui.textSize(TypeRole::MonoSmall, label).x;
        const float labelX = std::clamp(gx - labelWidth * 0.5F, plotX, plotX + plotW - labelWidth);
        ui.drawText(drawList, TypeRole::MonoSmall, ImVec2(labelX, axisY), axisText, label);
    }
    drawList.AddRect(ImVec2(plotX, plotTop), ImVec2(plotX + plotW, plotBottom), grid, 0.0F,
                     ui.border());

    // The data, one value per pixel column: the strongest bin in it (so a
    // narrow signal never falls between columns), or the nearest bin when
    // there are fewer bins than columns.
    const auto columns = static_cast<size_t>(std::max(1.0F, plotW));
    m_columnLatest.assign(columns, dsp::BandSurvey::kNoData);
    m_columnPeak.assign(columns, dsp::BandSurvey::kNoData);
    if (m_survey && m_survey->steps() > 0) {
        const auto& latest = m_survey->latest();
        const auto& peak = m_survey->peak();
        const size_t bins = latest.size();
        if (bins >= columns) {
            for (size_t i = 0; i < bins; ++i) {
                const size_t c = std::min(columns - 1, i * columns / bins);
                m_columnLatest[c] = std::max(m_columnLatest[c], latest[i]);
                m_columnPeak[c] = std::max(m_columnPeak[c], peak[i]);
            }
        } else {
            for (size_t c = 0; c < columns; ++c) {
                const size_t i = std::min(bins - 1, (2 * c + 1) * bins / (2 * columns));
                m_columnLatest[c] = latest[i];
                m_columnPeak[c] = peak[i];
            }
        }
        // Highest seen: a fill from the floor up.
        const ImU32 fill = ui.color("accent/soft");
        for (size_t c = 0; c < columns; ++c) {
            if (m_columnPeak[c] == dsp::BandSurvey::kNoData) {
                continue;
            }
            const float cx = plotX + static_cast<float>(c);
            drawList.AddRectFilled(ImVec2(cx, dbToY(m_columnPeak[c])),
                                   ImVec2(cx + 1.0F, plotBottom), fill);
        }
        // Lines, broken where nothing was measured yet: the outline of the
        // highest seen (so a short burst one pixel wide still shows), then
        // the latest sweep over it.
        std::vector<ImVec2> points;
        points.reserve(columns);
        auto drawLine = [&](const std::vector<float>& values, ImU32 color, float thickness) {
            auto flush = [&] {
                if (points.size() >= 2) {
                    drawList.AddPolyline(points.data(), static_cast<int>(points.size()), color,
                                         thickness);
                }
                points.clear();
            };
            for (size_t c = 0; c < columns; ++c) {
                if (values[c] == dsp::BandSurvey::kNoData) {
                    flush();
                    continue;
                }
                points.emplace_back(plotX + static_cast<float>(c) + 0.5F, dbToY(values[c]));
            }
            flush();
        };
        drawLine(m_columnPeak, ui.color("text/secondary"), ui.border());
        drawLine(m_columnLatest, ui.color("accent"), 1.5F);
    }

    // Each signal found: a short tick along the top; the selected one, a
    // dashed accent line top to bottom (as the VFO in the spectrum).
    for (const dsp::SurveySignal& signal : m_signals) {
        const float sx = hzToX(static_cast<double>(signal.centreHz));
        drawList.AddLine(ImVec2(sx, plotTop), ImVec2(sx, plotTop + ui.spacing("8")), axisText,
                         ui.border());
    }
    if (m_selected) {
        const float sx = hzToX(static_cast<double>(*m_selected));
        for (float dy = plotTop; dy < plotBottom; dy += 8.0F) {
            drawList.AddLine(ImVec2(sx, dy), ImVec2(sx, std::min(dy + 4.0F, plotBottom)),
                             ui.color("accent"), ui.border());
        }
    }
    // Where the receiver is right now: the hop's usable width, as the
    // horizon rule along the top edge.
    if (status.surveying) {
        const double half = config.usableFraction * config.sampleRateSps / 2.0;
        const auto centre = static_cast<double>(status.source.centerFrequencyHz);
        const float x0 = std::max(plotX, hzToX(centre - half));
        const float x1 = std::min(plotX + plotW, hzToX(centre + half));
        if (x1 > x0) {
            const float rule = ui.tokens().border("focus").value_or(2.0F);
            drawList.AddRectFilled(ImVec2(x0, plotTop),
                                   ImVec2(std::max(x1, x0 + rule), plotTop + rule),
                                   ui.color("accent"));
        }
    }

    // The band strip: the plan's bands as blocks, the wide ones under the
    // narrow ones they hold; names where they fit, without overlapping.
    std::vector<const device::Band*> bands;
    if (m_plan != nullptr) {
        for (const device::Band& band : m_plan->bands()) {
            if (band.stopHz > config.startHz && band.startHz < config.stopHz) {
                bands.push_back(&band);
            }
        }
    }
    std::sort(bands.begin(), bands.end(), [](const device::Band* a, const device::Band* b) {
        return a->stopHz - a->startHz > b->stopHz - b->startHz;
    });
    const float stripBottom = stripTop + stripHeight;
    for (const device::Band* band : bands) {
        const float x0 = std::max(plotX, hzToX(static_cast<double>(band->startHz)));
        const float x1 =
            std::min(plotX + plotW, std::max(x0 + 2.0F, hzToX(static_cast<double>(band->stopHz))));
        drawList.AddRectFilled(ImVec2(x0, stripTop), ImVec2(x1, stripBottom), ui.color("bg/raised"),
                               ui.radius("xs"));
        drawList.AddRect(ImVec2(x0, stripTop), ImVec2(x1, stripBottom), ui.color("border/strong"),
                         ui.radius("xs"), ui.border());
    }
    std::vector<std::pair<float, float>> placed;
    for (auto it = bands.rbegin(); it != bands.rend(); ++it) {
        const device::Band* band = *it;
        const float x0 = std::max(plotX, hzToX(static_cast<double>(band->startHz)));
        const float x1 = std::min(plotX + plotW, hzToX(static_cast<double>(band->stopHz)));
        const std::string name = nameOf(ui, *band);
        const float nameWidth = ui.textSize(TypeRole::Label, name).x;
        if (nameWidth + 2.0F * pad > x1 - x0) {
            continue;
        }
        const float nx = (x0 + x1 - nameWidth) * 0.5F;
        const bool overlaps = std::any_of(placed.begin(), placed.end(), [&](const auto& p) {
            return nx < p.second + pad && nx + nameWidth + pad > p.first;
        });
        if (overlaps) {
            continue;
        }
        placed.emplace_back(nx, nx + nameWidth);
        ui.drawTextCentered(drawList, TypeRole::Label, nx, stripTop, stripHeight, axisText, name);
    }

    // Hover and click, over the plot and the strip.
    ImGui::SetCursorScreenPos(ImVec2(plotX, plotTop));
    ImGui::InvisibleButton("##scanPlot", ImVec2(plotW, stripBottom - plotTop));
    if (ImGui::IsItemHovered()) {
        const float mx = std::clamp(ImGui::GetIO().MousePos.x, plotX, plotX + plotW - 1.0F);
        const int64_t hz = xToHz(mx);
        drawList.AddLine(ImVec2(mx, plotTop), ImVec2(mx, plotBottom), ui.color("border/strong"),
                         ui.border());
        std::string tip = formatFrequency(hz);
        if (const device::Band* band = bandAt(hz)) {
            tip += " · " + nameOf(ui, *band);
        }
        const auto column = static_cast<size_t>(mx - plotX);
        if (column < m_columnPeak.size() && m_columnPeak[column] != dsp::BandSurvey::kNoData) {
            tip += "\n" + std::string(ui.tr(StringId::ScanLegendLatest)) + "  " +
                   formatSigned(m_columnLatest[column], 1) + " dBFS\n" +
                   std::string(ui.tr(StringId::ScanLegendPeak)) + "  " +
                   formatSigned(m_columnPeak[column], 1) + " dBFS";
        }
        ImGui::SetTooltip("%s", tip.c_str());
        if (ImGui::IsItemClicked()) {
            // Pick the nearest signal under the pointer.
            const dsp::SurveySignal* nearest = nullptr;
            float best = kPickPx;
            for (const dsp::SurveySignal& signal : m_signals) {
                const float d = std::abs(hzToX(static_cast<double>(signal.centreHz)) - mx);
                if (d <= best) {
                    best = d;
                    nearest = &signal;
                }
            }
            if (nearest != nullptr) {
                m_selected = nearest->centreHz;
                m_scrollToSelected = true;
            }
        }
    }
}

void ScannerView::drawSignals(UiKit& ui, ImVec2 pos, ImVec2 size, bool scanning,
                              ScannerActions& actions) {
    ImDrawList& drawList = *ImGui::GetWindowDrawList();
    if (m_signals.empty()) {
        const bool measured = m_survey && m_survey->steps() > 0;
        const std::string_view message =
            ui.tr(scanning || measured ? StringId::ScanNothingYet : StringId::ScanIdle);
        const float measure = std::min(size.x, 640.0F);
        ui.drawText(drawList, TypeRole::Body, ImVec2(pos.x, pos.y + ui.spacing("8")),
                    ui.color("text/secondary"), message, measure);
        return;
    }

    ImGui::SetCursorScreenPos(pos);
    constexpr ImGuiTableFlags kFlags = ImGuiTableFlags_ScrollY | ImGuiTableFlags_RowBg |
                                       ImGuiTableFlags_BordersInnerH |
                                       ImGuiTableFlags_SizingStretchProp;
    constexpr int kColumns = 6;
    if (!ImGui::BeginTable("##signals", kColumns, kFlags, size)) {
        return;
    }
    const float rowHeight = ui.size("tableRowCompact");
    const std::string_view listen = ui.tr(StringId::ScanListen);
    ImGui::TableSetupScrollFreeze(0, 1);
    ImGui::TableSetupColumn(std::string(ui.tr(StringId::ColFrequency)).c_str(),
                            ImGuiTableColumnFlags_WidthStretch, 1.3F);
    ImGui::TableSetupColumn(std::string(ui.tr(StringId::ColBand)).c_str(),
                            ImGuiTableColumnFlags_WidthStretch, 2.4F);
    ImGui::TableSetupColumn(std::string(ui.tr(StringId::ColLevel)).c_str(),
                            ImGuiTableColumnFlags_WidthStretch, 0.7F);
    ImGui::TableSetupColumn(std::string(ui.tr(StringId::ColHeard)).c_str(),
                            ImGuiTableColumnFlags_WidthStretch, 0.6F);
    ImGui::TableSetupColumn(std::string(ui.tr(StringId::ColLastHeard)).c_str(),
                            ImGuiTableColumnFlags_WidthStretch, 1.0F);
    ImGui::TableSetupColumn("##listen", ImGuiTableColumnFlags_WidthFixed,
                            ui.buttonWidth(listen) + ui.spacing("8"));

    // Header: captions in secondary; the numeric columns right-aligned.
    ImGui::TableNextRow(ImGuiTableRowFlags_Headers, rowHeight);
    const std::array<StringId, 2> headerTips{StringId::TipScanLevel, StringId::TipScanHeard};
    for (int column = 0; column < kColumns; ++column) {
        ImGui::TableSetColumnIndex(column);
        const char* name = ImGui::TableGetColumnName(column);
        if (name[0] == '#') {
            continue;
        }
        ImGui::PushFont(ui.face(TypeRole::Caption).font, ui.face(TypeRole::Caption).sizePx);
        ImGui::PushStyleColor(ImGuiCol_Text, ui.colorVec("text/secondary"));
        const std::string caption = upperCase(name);
        if (column == 2 || column == 3) {
            const float textWidth = ImGui::CalcTextSize(caption.c_str()).x;
            ImGui::SetCursorPosX(ImGui::GetCursorPosX() + ImGui::GetContentRegionAvail().x -
                                 textWidth);
        }
        UiKit::centreInRow(rowHeight);
        ImGui::TextUnformatted(caption.c_str());
        if (column == 2 || column == 3) {
            UiKit::tooltip(ui.tr(headerTips[static_cast<size_t>(column - 2)]));
        }
        ImGui::PopStyleColor();
        ImGui::PopFont();
    }

    // Mono text in a cell: left- or right-aligned, vertically centred.
    const auto& mono = ui.face(TypeRole::MonoData);
    const float monoHeight = ui.textSize(TypeRole::MonoData, "0").y;
    auto monoCell = [&](const std::string& text, ImU32 color, bool right) {
        const ImVec2 cursor = ImGui::GetCursorScreenPos();
        const float textWidth = ui.textSize(TypeRole::MonoData, text).x;
        const float x = right ? cursor.x + ImGui::GetContentRegionAvail().x - textWidth : cursor.x;
        ImGui::GetWindowDrawList()->AddText(
            mono.font, mono.sizePx,
            ImVec2(x, cursor.y + UiKit::rowTextOffset(rowHeight, monoHeight)), color, text.c_str());
    };

    const ImU32 primary = ui.color("text/primary");
    const ImU32 secondary = ui.color("text/secondary");
    const float bodyHeight = ui.textSize(TypeRole::Body, "0").y;
    for (size_t i = 0; i < m_signals.size(); ++i) {
        const dsp::SurveySignal& signal = m_signals[i];
        const device::Band* band = bandAt(signal.centreHz);
        const bool selected = m_selected == signal.centreHz;
        ImGui::TableNextRow(ImGuiTableRowFlags_None, rowHeight);
        if (selected) {
            ImGui::TableSetBgColor(ImGuiTableBgTarget_RowBg0, ui.color("accent/soft"));
        }
        ImGui::PushID(static_cast<int>(i));

        // Frequency; the whole row selects (the Listen button sits on top).
        ImGui::TableSetColumnIndex(0);
        const ImVec2 cellStart = ImGui::GetCursorScreenPos();
        const float inner = rowHeight - 2.0F * ImGui::GetStyle().CellPadding.y;
        if (ImGui::Selectable(
                "##row", selected,
                ImGuiSelectableFlags_SpanAllColumns | ImGuiSelectableFlags_AllowOverlap,
                ImVec2(0.0F, inner))) {
            m_selected = signal.centreHz;
        }
        if (selected && m_scrollToSelected) {
            ImGui::SetScrollHereY(0.5F);
            m_scrollToSelected = false;
        }
        ImGui::SetCursorScreenPos(cellStart);
        monoCell(formatFrequency(signal.centreHz), primary, false);

        // Band, and what can be done with it.
        ImGui::TableSetColumnIndex(1);
        const ImVec2 bandAt = ImGui::GetCursorScreenPos();
        const float textY = bandAt.y + UiKit::rowTextOffset(rowHeight, bodyHeight);
        const std::string name =
            band != nullptr ? nameOf(ui, *band) : std::string(ui.tr(StringId::ScanNotInPlan));
        ui.drawText(*ImGui::GetWindowDrawList(), TypeRole::Body, ImVec2(bandAt.x, textY),
                    band != nullptr ? primary : secondary, name);
        std::optional<StringId> kindText;
        std::optional<StringId> kindTip;
        if (band == nullptr) {
            kindTip = StringId::TipScanNotInPlan;
        } else if (band->kind == device::BandKind::Encrypted) {
            kindText = StringId::ScanKindEncrypted;
            kindTip = StringId::TipScanKindEncrypted;
        } else if (band->kind == device::BandKind::Digital) {
            kindText = StringId::ScanKindDigital;
            kindTip = StringId::TipScanKindDigital;
        } else if (band->kind == device::BandKind::Data) {
            kindText = StringId::ScanKindData;
            kindTip = StringId::TipScanKindData;
        }
        if (kindText) {
            const float nameWidth = ui.textSize(TypeRole::Body, name).x;
            const std::string suffix = " · " + std::string(ui.tr(*kindText));
            ui.drawText(*ImGui::GetWindowDrawList(), TypeRole::Body,
                        ImVec2(bandAt.x + nameWidth, textY), secondary, suffix);
        }
        if (kindTip && ImGui::IsMouseHoveringRect(
                           ImVec2(bandAt.x, bandAt.y),
                           ImVec2(bandAt.x + ImGui::GetContentRegionAvail().x, bandAt.y + inner))) {
            ImGui::SetTooltip("%s", std::string(ui.tr(*kindTip)).c_str());
        }

        // Level over the noise, and how often it stood out.
        ImGui::TableSetColumnIndex(2);
        monoCell(std::format("+{:.0f} dB", signal.aboveFloorDb), primary, true);
        ImGui::TableSetColumnIndex(3);
        monoCell(std::format("{}×", signal.hits), primary, true);

        // When last heard: a live dot and "on air" while it still transmits.
        ImGui::TableSetColumnIndex(4);
        const ImVec2 lastAt = ImGui::GetCursorScreenPos();
        const float lastY = lastAt.y + UiKit::rowTextOffset(rowHeight, bodyHeight);
        if (signal.activeNow) {
            const float dot = ui.spacing("4");
            ImGui::GetWindowDrawList()->AddCircleFilled(
                ImVec2(lastAt.x + dot, lastY + bodyHeight * 0.5F), dot, ui.color("live"));
            ui.drawText(*ImGui::GetWindowDrawList(), TypeRole::Body,
                        ImVec2(lastAt.x + 2.0F * dot + ui.spacing("8"), lastY), ui.color("live"),
                        ui.tr(StringId::ScanOnAir));
        } else {
            ui.drawText(*ImGui::GetWindowDrawList(), TypeRole::Body, ImVec2(lastAt.x, lastY),
                        secondary, ui.ago(signal.lastHeard));
        }

        // Listen, where there is something to hear.
        ImGui::TableSetColumnIndex(5);
        const dsp::DemodMode mode = listenMode(band);
        if (mode != dsp::DemodMode::Off) {
            const ImVec2 cell = ImGui::GetCursorScreenPos();
            const float rowTop = cell.y - ImGui::GetStyle().CellPadding.y;
            const ImVec2 at(cell.x, rowTop + (rowHeight - ui.size("controlCompact")) * 0.5F);
            if (ui.button("##listen", at, listen, ButtonKind::Secondary, Icon::None, true, true)) {
                actions.listen = ScannerActions::Listen{signal.centreHz, mode};
                m_selected = signal.centreHz;
            }
            UiKit::tooltip(ui.trf(StringId::TipScanListen, modeName(mode)));
        }
        ImGui::PopID();
    }
    ImGui::EndTable();
}

}  // namespace zarescope::ui
