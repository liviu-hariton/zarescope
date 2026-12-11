// SPDX-License-Identifier: GPL-3.0-or-later
//
// The main window. See MainWindow.h for the layout.
//
// The shell is a fixed layout drawn with ImDrawList at computed positions;
// the interactive parts use InvisibleButton (through UiKit), so they still
// take part in keyboard navigation. The popovers use ordinary ImGui widgets,
// styled by the theme. Every colour and size comes from the design tokens;
// the few lengths that aren't tokens are named constants citing the spec.

#include "ui/MainWindow.h"

#include "ui/Clock.h"
#include "ui/Format.h"
#include "ui/LogoMark.h"

#include <nlohmann/json.hpp>

#include <cfloat>
#include <cmath>

#include <algorithm>
#include <array>
#include <chrono>
#include <format>
#include <utility>

namespace zarescope::ui {

namespace {

using device::ReceiverState;
using device::RecorderState;

// DESIGN.md §6: the top bar shows the small symbol at 28 px.
constexpr float kTopBarLogoPx = 28.0F;
// The empty state's symbol, at the full drawing's native 64-px grid.
constexpr float kEmptyStateLogoPx = 64.0F;
// Body text measure: about 65 characters of 15-px Inter.
constexpr float kMeasurePx = 520.0F;
// Popover content width (text wraps inside it).
constexpr float kPopoverWidth = 420.0F;
// DESIGN.md §5: icons in buttons and banners are 16 px.
constexpr float kIconPx = 16.0F;
// When the VFO leaves the captured span, the stick retunes so the VFO sits
// this fraction of the span off centre: away from the RTL-SDR's DC spike.
constexpr double kOffCentreFraction = 1.0 / 8.0;
// A squelch no channel reaches: the audio stays shut.
constexpr float kSquelchClosedDb = 100.0F;
// The devices' slice (±125 kHz) must stay clear of the DC spike at the
// centre: closer than this, the stick retunes.
constexpr int64_t kTapClearOfDcHz = 130'000;

// Click snapping and scroll steps per mode: FM broadcast on a 50/100 kHz
// raster, narrowband FM on 6.25/12.5 kHz, AM airband on 8.33 kHz channels.
int64_t snapFor(dsp::DemodMode mode) {
    switch (mode) {
    case dsp::DemodMode::Wfm: return 50'000;
    case dsp::DemodMode::Nfm: return 6'250;
    case dsp::DemodMode::Am: return 1'000;
    case dsp::DemodMode::Off: break;
    }
    return 1'000;
}
int64_t stepFor(dsp::DemodMode mode) {
    switch (mode) {
    case dsp::DemodMode::Wfm: return 100'000;
    case dsp::DemodMode::Nfm: return 12'500;
    case dsp::DemodMode::Am: return 8'333;
    case dsp::DemodMode::Off: break;
    }
    return 100'000;
}

// A preset's name, from the string table.
std::optional<StringId> presetName(std::string_view id) {
    if (id == "fm-broadcast") {
        return StringId::PresetFmBroadcast;
    }
    if (id == "airband") {
        return StringId::PresetAirband;
    }
    if (id == "amateur-2m") {
        return StringId::PresetAmateur2m;
    }
    if (id == "pmr446") {
        return StringId::PresetPmr446;
    }
    if (id == "adsb") {
        return StringId::PresetAdsb;
    }
    if (id == "meteor") {
        return StringId::PresetMeteor;
    }
    return std::nullopt;
}

// Defaults for a freshly opened stick: the FM broadcast band, 2.4 MS/s
// (the M1 default), automatic gain.
constexpr int64_t kDefaultFrequencyHz = 100'000'000;

// Begins a full-width, square, borderless bar or area. The style is pushed
// only around BeginChild (where ImGui reads it), so it doesn't leak into
// tooltips and popups opened inside the area.
void beginArea(const char* id, float height, ImU32 background);

constexpr ImGuiWindowFlags kAreaFlags = ImGuiWindowFlags_NoScrollbar |
                                        ImGuiWindowFlags_NoScrollWithMouse |
                                        ImGuiWindowFlags_NoSavedSettings;

void beginArea(const char* id, float height, ImU32 background) {
    ImGui::PushStyleColor(ImGuiCol_ChildBg, background);
    ImGui::PushStyleVar(ImGuiStyleVar_ChildRounding, 0.0F);
    ImGui::PushStyleVar(ImGuiStyleVar_ChildBorderSize, 0.0F);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0F, 0.0F));
    ImGui::BeginChild(id, ImVec2(0.0F, height), ImGuiChildFlags_None, kAreaFlags);
    ImGui::PopStyleVar(3);
    ImGui::PopStyleColor();
}

std::string cstr(std::string_view text) { return std::string(text); }

// A pass, as the set of passes already announced keys it.
std::pair<uint32_t, int64_t> passKey(const sat::PlannedPass& planned) {
    return {planned.noradId,
            std::chrono::duration_cast<std::chrono::seconds>(planned.pass.aos.time_since_epoch())
                .count()};
}

// A popover opening at `top` may be taller than the space left below it
// (a short window, or Larger text): cap it at the window's bottom edge, less
// a margin, and let it scroll. Call just before BeginPopup().
void limitPopoverHeight(float top) {
    const ImGuiViewport* viewport = ImGui::GetMainViewport();
    const float margin = ImGui::GetStyle().WindowPadding.y;
    const float available = viewport->WorkPos.y + viewport->WorkSize.y - top - margin;
    ImGui::SetNextWindowSizeConstraints(ImVec2(0.0F, 0.0F),
                                        ImVec2(FLT_MAX, std::max(available, margin * 6.0F)));
}

}  // namespace

MainWindow::MainWindow(const theme::DesignTokens& tokens, const Typography& typography,
                       MainWindowServices services)
    : m_ui(tokens, typography),
      m_services(std::move(services)),
      m_spectrum(tokens),
      m_scannerView(&m_services.bandPlan, &m_services.channelLists),
      m_pendingScan(m_services.initialScan),
      m_pendingWatch(m_services.initialWatch),
      m_pendingDevices(m_services.initialDevices),
      m_pendingListenHz(m_services.initialListenHz) {
    m_services.receiver->setTraceSmoothing(m_traceSmoothing);
    m_settings = m_services.settings;
    m_savedSettings = m_settings;
    // A first run opens on Discover; later runs on the spectrum.
    m_tab = m_settings.discoverySeen ? Tab::Spectrum : Tab::Discover;
    if (m_services.initialTab == "spectrum") {
        m_tab = Tab::Spectrum;
    } else if (m_services.initialTab == "aircraft") {
        m_tab = Tab::Aircraft;
    } else if (m_services.initialTab == "satellites") {
        m_tab = Tab::Satellites;
    } else if (m_services.initialTab == "scanner") {
        m_tab = Tab::Scanner;
    } else if (m_services.initialTab == "journal") {
        m_tab = Tab::Journal;
    } else if (m_services.initialTab == "discover") {
        m_tab = Tab::Discover;
    } else if (m_services.initialTab == "help") {
        m_tab = Tab::Help;
    }
    // The command line's station wins for this run; otherwise the saved one.
    if (m_services.station) {
        m_stationLat = m_services.station->latDeg;
        m_stationLon = m_services.station->lonDeg;
        m_stationAlt = m_services.stationAltitudeM;
        applyStation();
    } else if (m_settings.station) {
        m_stationLat = m_settings.station->latDeg;
        m_stationLon = m_settings.station->lonDeg;
        m_stationAlt = m_settings.station->altitudeM;
        applyStation();
    }
    m_minElevation = static_cast<float>(m_settings.minElevationDeg);
    if (m_services.satellites != nullptr) {
        m_services.satellites->setMinElevation(m_settings.minElevationDeg);
    }
}

void MainWindow::openDevice(uint32_t index) {
    m_spectrum.clear();
    m_services.receiver->openDevice(
        index, device::RtlSdrSettings{.centerFrequencyHz = kDefaultFrequencyHz,
                                      .sampleRateSps = m_settings.defaultSampleRateSps,
                                      .ppm = m_settings.ppm});
}

void MainWindow::applyStation() {
    m_settings.station = app::StationSetting{m_stationLat, m_stationLon, m_stationAlt};
    m_aircraft.setStation(adsb::LatLon{m_stationLat, m_stationLon});
    if (m_services.satellites != nullptr) {
        m_services.satellites->setStation(sat::Station{m_stationLat, m_stationLon, m_stationAlt});
    }
}

// A system notification five minutes before each pass, once per pass.
void MainWindow::notifyUpcomingPasses() {
    if (!m_services.notify) {
        return;
    }
    const auto now = sat::Clock::now();
    for (const sat::PlannedPass& planned : passesToWatch()) {
        const auto lead = planned.pass.aos - now;
        const auto key = passKey(planned);
        if (lead > std::chrono::seconds(0) && lead <= std::chrono::minutes(5) &&
            !m_notified.contains(key)) {
            m_notified.insert(key);
            const std::string direction(
                m_ui.tr(planned.pass.northbound ? StringId::CompassSouth : StringId::CompassNorth));
            std::string body =
                m_ui.trf(StringId::NotifyBody, std::format("{:.0f}", planned.pass.maxElevationDeg),
                         formatClock(planned.pass.aos, ClockZone::Local).substr(0, 5), direction);
            // The antenna profile: the wrong antenna is said here, with the next step.
            if (const auto notice = antennaNotice(planned.noradId); notice && notice->warn) {
                body += "\n" + notice->text;
            }
            m_services.notify(m_ui.trf(StringId::NotifyTitle, planned.satellite), body);
        }
        // Again at AOS, if the antenna still doesn't suit.
        if (lead <= std::chrono::seconds(0) && lead > -std::chrono::minutes(2) &&
            !m_notifiedAos.contains(key)) {
            m_notifiedAos.insert(key);
            if (const auto notice = antennaNotice(planned.noradId); notice && notice->warn) {
                m_services.notify(m_ui.trf(StringId::NotifyAntennaTitle, planned.satellite),
                                  notice->text);
            }
        }
    }
}

void MainWindow::syncAntenna() {
    std::optional<device::AntennaLabel> label = device::connectedLabel(m_settings.antennas);
    if (!m_antennaSynced || label != m_syncedAntenna) {
        m_antennaSynced = true;
        m_syncedAntenna = label;
        m_services.receiver->setAntenna(label);
        if (m_services.automation != nullptr) {
            m_services.automation->setAntenna(std::move(label));
        }
    }
    // Power up the cable into a short circuit: never. The switch is refused
    // in the receiver popover; this covers the antenna changing while on.
    if (m_status.biasTee && !device::biasTeeAllowed(m_settings.antennas)) {
        m_services.receiver->setBiasTee(false);
    }
}

std::optional<AntennaNotice> MainWindow::antennaNotice(uint32_t noradId) const {
    if (m_services.satellites == nullptr || m_services.antennaTypes.empty()) {
        return std::nullopt;
    }
    const auto catalog = m_services.satellites->catalog();
    const auto satellite = std::ranges::find(catalog, noradId, &sat::Satellite::noradId);
    if (satellite == catalog.end()) {
        return std::nullopt;
    }
    return passAntennaNotice(m_ui, m_services.antennaTypes, m_settings.antennas, *satellite);
}

std::vector<sat::PlannedPass> MainWindow::passesToWatch() const {
    std::vector<sat::PlannedPass> passes = m_satellites.passes;
    if (const auto& next = m_automation.next;
        next && std::ranges::none_of(passes, [&](const sat::PlannedPass& p) {
            return passKey(p) == passKey(*next);
        })) {
        passes.push_back(*next);
    }
    return passes;
}

std::optional<std::pair<sat::PlannedPass, AntennaNotice>> MainWindow::antennaWarning() const {
    const auto now = sat::Clock::now();
    for (const sat::PlannedPass& planned : passesToWatch()) {
        if (planned.pass.los <= now || planned.pass.aos - now > std::chrono::minutes(5)) {
            continue;
        }
        if (auto notice = antennaNotice(planned.noradId); notice && notice->warn) {
            return std::make_pair(planned, std::move(*notice));
        }
    }
    return std::nullopt;
}

bool MainWindow::wantsContinuousFrames() const {
    const bool passBusy = m_automation.phase != app::AutomationPhase::Off &&
                          m_automation.phase != app::AutomationPhase::Waiting;
    return m_status.state == ReceiverState::Running || m_status.state == ReceiverState::Opening ||
           m_recording.state != RecorderState::Idle || passBusy;
}

bool MainWindow::userMayControl() const {
    return m_services.automation == nullptr || m_services.automation->userMayControl();
}

// Runs the pass automation for this frame (it only posts commands), and
// announces each pass outcome once.
void MainWindow::updateAutomation() {
    app::PassAutomation* automation = m_services.automation;
    if (automation == nullptr) {
        return;
    }
    automation->update(sat::Clock::now(), m_satellites.passes);
    m_automation = automation->status();
    const bool busy = m_automation.phase != app::AutomationPhase::Off &&
                      m_automation.phase != app::AutomationPhase::Waiting;
    if (m_services.keepAwake) {
        m_services.keepAwake(m_automation.enabled, busy);
    }
    if (m_automation.last && m_automation.last->serial > m_notifiedOutcome) {
        m_notifiedOutcome = m_automation.last->serial;
        if (m_services.notify) {
            m_services.notify("Zarescope", outcomeMessage(*m_automation.last));
        }
    }
}

std::string MainWindow::outcomeMessage(const app::PassOutcome& outcome) const {
    const std::string& sat = outcome.satellite;
    switch (outcome.failure) {
    case app::PassFailure::None: return m_ui.trf(StringId::PassImagesSaved, sat, outcome.images);
    case app::PassFailure::Stopped: return m_ui.trf(StringId::PassFailStopped, sat);
    case app::PassFailure::PassEnded: return m_ui.trf(StringId::PassFailEnded, sat);
    case app::PassFailure::OffFrequency: return m_ui.trf(StringId::PassFailOffFrequency, sat);
    case app::PassFailure::ReceiverFailed:
        return m_ui.trf(StringId::PassFailReceiver, sat, outcome.error);
    case app::PassFailure::TuneTimeout: return m_ui.trf(StringId::PassFailTune, sat);
    case app::PassFailure::RecorderFailed:
        return m_ui.trf(StringId::PassFailRecorder, sat, outcome.error);
    case app::PassFailure::TooShort: return m_ui.trf(StringId::PassFailTooShort, sat);
    case app::PassFailure::SatDumpMissing: return m_ui.trf(StringId::PassFailNoSatDump, sat);
    case app::PassFailure::SatDumpFailed:
        return m_ui.trf(StringId::PassFailSatDump, sat, outcome.error);
    case app::PassFailure::NoImage: return m_ui.trf(StringId::PassFailNoImage, sat);
    }
    return sat;
}

void MainWindow::pullData() {
    device::Receiver& receiver = *m_services.receiver;
    m_status = receiver.status();
    m_recording = receiver.recording();
    receiver.drainRows([this](const device::SpectrumRow& row) {
        m_spectrum.addRow(row);
        m_scannerView.channels().addRow(row);
    });
    // --scan: start once a source that can be retuned is running.
    if (!m_pendingScan.empty() && m_status.state == ReceiverState::Running && m_status.tunable) {
        if (const auto config = m_scannerView.selectRange(m_pendingScan)) {
            receiver.startSurvey(*config);
        }
        m_pendingScan.clear();
    }
    // --watch: start once a source runs, from the frame after it opened
    // (opening puts the VFO on the source's centre, which would end it).
    if (!m_pendingWatch.empty() && m_status.state == ReceiverState::Running &&
        !m_sourceKey.empty()) {
        ChannelView& channels = m_scannerView.channels();
        bool waiting = false;
        if (channels.selectList(m_pendingWatch)) {
            m_scannerView.showChannels();
            if (const auto list = channels.selectedList()) {
                startWatch(*list);
            } else {
                // Found: wait for the sweep (--scan) to find something.
                waiting = true;
            }
        }
        if (!waiting) {
            m_pendingWatch.clear();
        }
    }
    // --devices: likewise, once a source runs.
    if (!m_pendingDevices.empty() && m_status.state == ReceiverState::Running &&
        !m_sourceKey.empty()) {
        DeviceView& devices = m_scannerView.devices();
        if (devices.selectBand(m_pendingDevices)) {
            m_scannerView.showDevices();
            startDevices(devices.selectedHz());
        }
        m_pendingDevices.clear();
    }
    // --listen: an FM station, once a source runs.
    if (m_pendingListenHz != 0 && m_status.state == ReceiverState::Running &&
        !m_sourceKey.empty()) {
        if (m_status.tunable) {
            listenAt(m_pendingListenHz, dsp::DemodMode::Wfm);
        } else {
            setMode(dsp::DemodMode::Wfm);
            tuneTo(m_pendingListenHz);
            m_tab = Tab::Spectrum;
        }
        m_pendingListenHz = 0;
    }
    // The scanner's hops, whichever tab is open.
    receiver.drainSurvey([this](const device::SurveyStep& step) { m_scannerView.addStep(step); });
    if (receiver.latestTrace(m_trace)) {
        m_spectrum.setTrace(m_trace);
    }
    // ADS-B: fold the decoded messages into the aircraft store.
    // Aircraft age by arrival time (now), not by the samples' timestamps: a
    // replayed recording would otherwise expire everything on arrival. Live,
    // the two are the same.
    const auto now = adsb::Clock::now();
    receiver.drainAdsb(
        [this, now](const device::AdsbMessage& m) { m_aircraft.update(m.message, now); });
    m_aircraft.expire(now);
    // RDS: what the station being listened to in wideband FM says.
    const bool fmListening =
        m_status.state == ReceiverState::Running && m_demod.mode == dsp::DemodMode::Wfm;
    m_rdsView.tunedTo(fmListening ? m_vfoHz : 0);
    receiver.drainRds([this](const device::RdsMessage& m) {
        if (m_rdsView.add(m)) {
            recordStation(m.time);
        }
    });
    // When the source becomes ready for ADS-B (the preset, or a 1090 MHz
    // recording), show the aircraft. Only on that change, never against
    // the user's own choice afterwards.
    if (m_status.adsbActive && !m_wasAdsbActive) {
        m_tab = Tab::Aircraft;
    }
    m_wasAdsbActive = m_status.adsbActive;
    // Online services: the switches, the station and whether the sky check
    // is on screen go to the worker; its answers come back.
    if (m_services.online != nullptr) {
        online::OnlineService& service = *m_services.online;
        service.setSwitches({.spaceWeather = m_settings.onlineSpaceWeather,
                             .catalogCheck = m_settings.onlineCatalogCheck,
                             .skyCheck = m_settings.onlineSkyCheck,
                             .routes = m_settings.onlineRoutes});
        service.setStation(m_aircraft.station());
        service.setSkyWanted(m_tab == Tab::Aircraft);
        // Routes: only for the aircraft on screen, received or seen by the
        // sky check, while the Aircraft tab is open.
        std::vector<online::RouteQuery> routeQueries;
        if (m_settings.onlineRoutes && m_tab == Tab::Aircraft) {
            for (const auto& [icao, aircraft] : m_aircraft.aircraft()) {
                if (!aircraft.callsign.empty() && aircraft.position) {
                    routeQueries.push_back(
                        {.callsign = aircraft.callsign, .position = *aircraft.position});
                }
            }
            if (m_online.switches.skyCheck && m_online.sky.aircraft) {
                for (const online::NearbyAircraft& plane : *m_online.sky.aircraft) {
                    if (!plane.callsign.empty() && plane.position && !plane.onGround) {
                        routeQueries.push_back(
                            {.callsign = plane.callsign, .position = *plane.position});
                    }
                }
            }
        }
        service.setRouteQueries(std::move(routeQueries));
        m_online = service.snapshot();
    }
    // A preset's gain ends when the stick leaves the preset's frequency.
    const device::PresetGainView gainView{
        .deviceOpen = m_status.isDevice && m_status.state == ReceiverState::Running,
        .centerFrequencyHz = m_status.deviceSettings.centerFrequencyHz,
        .sampleRateSps = m_status.deviceSettings.sampleRateSps,
        .gainTenthsDb = m_status.deviceSettings.gainTenthsDb};
    if (const auto previous = m_presetGain.update(gainView)) {
        receiver.setGain(*previous);
    }
    // Satellites: the latest passes, and a notification before each one.
    if (m_services.satellites != nullptr) {
        m_satellites = m_services.satellites->snapshot();
        notifyUpcomingPasses();
    }
    updateAutomation();
    updateJournal();
    updateUpdates();

    // A newly opened source: the VFO starts on its centre frequency.
    const bool running = m_status.state == ReceiverState::Running;
    const std::string key =
        running ? m_status.source.name + (m_status.isDevice ? "#device" : "#file") : "";
    if (key != m_sourceKey) {
        m_sourceKey = key;
        m_vfoHz = m_status.source.centerFrequencyHz;
    }
    updateWatch();
    updateDevices();
    // The demodulator listens at the VFO's offset from the centre.
    if (running) {
        m_demod.offsetHz = static_cast<double>(m_vfoHz - m_status.source.centerFrequencyHz);
        // During a pass the stick is on the satellite: nothing to listen to.
        dsp::DemodSettings demod = m_demod;
        // Watching channels: the audio opens only while the channel played
        // is on air (the demodulator ramps it, so it doesn't click).
        if (const dsp::ChannelWatch* watch = m_scannerView.channels().watch()) {
            demod.squelchDb = watch->playing() ? -200.0F : kSquelchClosedDb;
        }
        if (!userMayControl()) {
            demod.mode = dsp::DemodMode::Off;
        }
        receiver.setDemod(demod);
    }
}

Vfo MainWindow::vfo() const {
    return {m_vfoHz, m_demod.mode == dsp::DemodMode::Off ? 0.0 : m_demod.bandwidthHz,
            snapFor(m_demod.mode), stepFor(m_demod.mode)};
}

void MainWindow::tuneTo(int64_t frequencyHz) {
    const auto& source = m_status.source;
    const double half = source.sampleRateSps / 2.0;
    const double margin = std::max(
        m_demod.mode == dsp::DemodMode::Off ? 0.0 : m_demod.bandwidthHz / 2.0, half * 0.05);
    const auto center = static_cast<double>(source.centerFrequencyHz);
    const auto lowest = static_cast<int64_t>(center - half + margin);
    const auto highest = static_cast<int64_t>(center + half - margin);
    frequencyHz = std::clamp(frequencyHz, device::kMinFrequencyHz, device::kMaxFrequencyHz);
    if (m_status.tunable) {
        if (frequencyHz < lowest || frequencyHz > highest) {
            const auto newCenter = std::clamp(
                frequencyHz + static_cast<int64_t>(source.sampleRateSps * kOffCentreFraction),
                device::kMinFrequencyHz, device::kMaxFrequencyHz);
            m_services.receiver->setCenterFrequency(newCenter);
        }
        m_vfoHz = frequencyHz;
    } else {
        // A recording can't retune: the VFO stays inside what was captured.
        m_vfoHz = std::clamp(frequencyHz, lowest, std::max(lowest, highest));
    }
}

void MainWindow::setMode(dsp::DemodMode mode) {
    if (mode == m_demod.mode) {
        return;
    }
    m_demod.mode = mode;
    m_demod.bandwidthHz = dsp::defaultBandwidthHz(mode);
}

void MainWindow::applyPreset(const device::Preset& preset) {
    if (preset.sampleRateSps != 0 && m_status.isDevice &&
        preset.sampleRateSps != m_status.deviceSettings.sampleRateSps) {
        m_services.receiver->setSampleRate(preset.sampleRateSps);
    }
    // The preset's gain holds while the stick stays on it (PresetGain); a
    // preset without one puts the user's gain back at once.
    if (preset.maxGain && m_status.isDevice && !m_status.gainsTenthsDb.empty()) {
        const int highest = std::ranges::max(m_status.gainsTenthsDb);
        m_presetGain.begin(preset.frequencyHz, highest, m_status.deviceSettings.gainTenthsDb);
        m_services.receiver->setGain(highest);
    } else if (const auto previous = m_presetGain.end()) {
        m_services.receiver->setGain(*previous);
    }
    setMode(preset.mode);
    if (preset.bandwidthHz > 0.0) {
        m_demod.bandwidthHz = preset.bandwidthHz;
    }
    tuneTo(preset.frequencyHz);
}

void MainWindow::listenAt(int64_t frequencyHz, dsp::DemodMode mode) {
    device::Receiver& receiver = *m_services.receiver;
    receiver.stopSurvey();
    stopWatch();
    setMode(mode);
    const int64_t snap = snapFor(mode);
    frequencyHz = (frequencyHz + snap / 2) / snap * snap;
    // Tune explicitly: the survey's last hop may hold the frequency, but
    // stopping it tunes back to where the receiver was before.
    const auto rate = static_cast<double>(m_status.source.sampleRateSps);
    receiver.setCenterFrequency(
        std::clamp(frequencyHz + static_cast<int64_t>(rate * kOffCentreFraction),
                   device::kMinFrequencyHz, device::kMaxFrequencyHz));
    m_vfoHz = frequencyHz;
    m_tab = Tab::Spectrum;
}

void MainWindow::drawScannerArea(ImVec2 origin, ImVec2 size) {
    const bool allowed = userMayControl() && m_recording.state == RecorderState::Idle;
    const ScannerActions actions =
        m_scannerView.draw(m_ui, origin, size, m_status, m_rtl433, allowed);
    device::Receiver& receiver = *m_services.receiver;
    if (actions.start && allowed) {
        stopWatch();
        receiver.startSurvey(*actions.start);
    }
    if (actions.channels.start && allowed) {
        startWatch(*actions.channels.start);
    }
    if (actions.channels.stop) {
        stopWatch();
    }
    if (actions.stop) {
        receiver.stopSurvey();
    }
    if (actions.listen && userMayControl()) {
        listenAt(actions.listen->frequencyHz, actions.listen->mode);
    }
    if (actions.connect) {
        m_openDevices = true;
    }
    if (actions.devices.start && allowed) {
        startDevices(*actions.devices.start);
    }
    if (actions.devices.stop) {
        stopDevices();
    }
    if (actions.devices.probe && m_services.rtl433 != nullptr) {
        m_services.rtl433->probe();
    }
    if (actions.devices.tuneTo && allowed) {
        startDevices(*actions.devices.tuneTo);
    }
}

void MainWindow::startWatch(const device::ChannelList& list) {
    if (list.channels.empty() || m_status.state != ReceiverState::Running) {
        return;
    }
    device::Receiver& receiver = *m_services.receiver;
    receiver.stopSurvey();
    const auto& source = m_status.source;
    int64_t centre = source.centerFrequencyHz;
    if (m_status.tunable) {
        const auto fitted = dsp::watchCentre(list.channels, list.bandwidthHz, source.sampleRateSps);
        if (!fitted) {
            return;
        }
        centre = *fitted;
        receiver.setCenterFrequency(centre);
    }
    setMode(list.mode);
    m_demod.bandwidthHz = list.bandwidthHz;
    m_scannerView.channels().start(list, centre);
    // The VFO waits on the first channel until one is busy.
    m_vfoHz = list.channels.front().frequencyHz;
    m_watchVfoHz = m_vfoHz;
    m_watchStarted = std::chrono::steady_clock::now();
}

void MainWindow::stopWatch() { m_scannerView.channels().stop(); }

void MainWindow::updateWatch() {
    ChannelView& channels = m_scannerView.channels();
    dsp::ChannelWatch* watch = channels.watch();
    if (watch == nullptr) {
        return;
    }
    const device::ChannelList& list = channels.watchedList();
    // The watch ends when the receiver goes elsewhere: a pass takes it, the
    // source closes, the user tunes away (the VFO moved, or the centre did
    // once the retune had time to land) or picks another mode.
    const bool settled =
        std::chrono::steady_clock::now() - m_watchStarted > std::chrono::seconds(2);
    if (!userMayControl() || m_status.state != ReceiverState::Running || m_vfoHz != m_watchVfoHz ||
        m_demod.mode != list.mode ||
        (settled && m_status.source.centerFrequencyHz != channels.centreHz())) {
        stopWatch();
        return;
    }
    // The VFO follows the channel being played.
    if (const auto current = watch->current()) {
        m_vfoHz = list.channels[*current].frequencyHz;
        m_watchVfoHz = m_vfoHz;
    }
    // Each call, into the journal: one row per channel per UTC day.
    for (const dsp::ChannelWatch::Transmission& call : watch->takeEnded()) {
        if (m_services.journal == nullptr) {
            continue;
        }
        const dsp::WatchChannel& channel = list.channels[call.channel];
        const std::string day =
            std::format("{:%F}", std::chrono::floor<std::chrono::days>(call.start));
        const std::string key = "channel:" + day + ":" + list.id + ":" + channel.label;
        const auto airtime =
            std::chrono::duration_cast<std::chrono::seconds>(call.end - call.start);
        store::JournalEvent event;
        event.kind = store::EventKind::Channel;
        event.timeUtc = call.start;
        event.title = list.id == "found" ? formatFrequency(channel.frequencyHz)
                                         : m_ui.trf(StringId::JournalChannelTitle,
                                                    channelListName(m_ui, list.id), channel.label);
        // The journal adds this call to the day's (so the counts survive a
        // restart) and makes the detail from the totals, on its own thread:
        // the lambda owns copies of what it needs.
        event.data = nlohmann::json{{"list", list.id},
                                    {"channel", channel.label},
                                    {"frequencyHz", channel.frequencyHz},
                                    {"calls", 1},
                                    {"airtimeSeconds", airtime.count()}}
                         .dump();
        event.sum = {"calls", "airtimeSeconds"};
        event.describe = [frequency = formatFrequency(channel.frequencyHz),
                          many = std::string(m_ui.tr(StringId::JournalChannelDetail)),
                          one = std::string(m_ui.tr(StringId::JournalChannelDetailOne))](
                             const nlohmann::json& data) {
            const int64_t calls = data.value("calls", int64_t{1});
            const std::string onAir = formatDuration(data.value("airtimeSeconds", int64_t{0}));
            return calls == 1 ? std::vformat(one, std::make_format_args(frequency, onAir))
                              : std::vformat(many, std::make_format_args(frequency, calls, onAir));
        };
        event.key = key;
        m_services.journal->add(event);
    }
}

void MainWindow::startDevices(int64_t frequencyHz) {
    if (m_services.rtl433 == nullptr || m_status.state != ReceiverState::Running) {
        return;
    }
    device::Receiver& receiver = *m_services.receiver;
    const auto& source = m_status.source;
    // Tune only when it must: the frequency outside the capture, or so near
    // the centre that the stick's DC spike would sit in the slice.
    const bool fits = device::tapFits(frequencyHz, source.centerFrequencyHz, source.sampleRateSps);
    const bool nearCentre = std::llabs(frequencyHz - source.centerFrequencyHz) < kTapClearOfDcHz;
    if (m_status.tunable && (m_status.surveying || !fits || nearCentre)) {
        receiver.stopSurvey();
        stopWatch();
        // As tuneTo does: off the centre (300 kHz at 2.4 MS/s).
        receiver.setCenterFrequency(std::clamp(
            frequencyHz + static_cast<int64_t>(source.sampleRateSps * kOffCentreFraction),
            device::kMinFrequencyHz, device::kMaxFrequencyHz));
        m_vfoHz = frequencyHz;
    }
    receiver.setTap(frequencyHz);
    m_services.rtl433->start(frequencyHz);
    m_scannerView.devices().setListening(frequencyHz);
}

void MainWindow::stopDevices() {
    m_services.receiver->setTap(0);
    if (m_services.rtl433 != nullptr) {
        m_services.rtl433->stop();
    }
    m_scannerView.devices().setListening(0);
}

// One journal row per FM station per UTC day (key: day, frequency, PI):
// its name, and its frequency, programme type and latest radiotext.
void MainWindow::recordStation(std::chrono::system_clock::time_point time) {
    if (m_services.journal == nullptr) {
        return;
    }
    const rds::Station& station = m_rdsView.station();
    const int64_t frequencyHz = m_rdsView.frequencyHz();
    std::string detail = formatFrequency(frequencyHz);
    if (station.pty() > 0) {
        detail += " · " + std::string(m_ui.tr(static_cast<StringId>(
                              static_cast<int>(StringId::Pty1) + station.pty() - 1)));
    }
    if (!station.radiotext().empty()) {
        detail += " · " + station.radiotext();
    }
    store::JournalEvent entry;
    entry.kind = store::EventKind::Station;
    entry.timeUtc = time;
    entry.title = station.name();
    entry.detail = std::move(detail);
    entry.data = nlohmann::json{{"pi", std::format("{:04X}", station.pi())},
                                {"frequencyHz", frequencyHz},
                                {"name", station.name()},
                                {"pty", station.pty()},
                                {"radiotext", station.radiotext()}}
                     .dump();
    entry.key = std::format("station:{:%F}:{}:{:04X}", std::chrono::floor<std::chrono::days>(time),
                            frequencyHz, station.pi());
    m_services.journal->add(entry);
}

void MainWindow::updateDevices() {
    if (m_services.rtl433 == nullptr) {
        return;
    }
    m_rtl433 = m_services.rtl433->status();
    DeviceView& view = m_scannerView.devices();
    // rtl_433 isn't installed: nothing to listen with (the page says how to
    // get it; Look again finds it).
    if (m_rtl433.probed && !m_rtl433.executable && view.listeningHz() != 0) {
        stopDevices();
    }
    m_services.rtl433->drainEvents([&](const integrations::Rtl433Event& event) {
        view.add(event);
        if (m_services.journal == nullptr) {
            return;
        }
        // One row per device per UTC day: its time is when it was first
        // heard that day (an update keeps it), its detail the latest readings
        // and the day's messages.
        const std::string day =
            std::format("{:%F}", std::chrono::floor<std::chrono::days>(event.time));
        const std::string key = "device:" + day + ":" + event.key;
        std::string readings;
        for (const std::string& reading :
             formatReadings(event.fields, m_ui.tr(StringId::DevicesBatteryOk),
                            m_ui.tr(StringId::DevicesBatteryLow))) {
            readings += (readings.empty() ? "" : " · ") + reading;
        }
        store::JournalEvent entry;
        entry.kind = store::EventKind::Device;
        entry.timeUtc = event.time;
        entry.title = event.id.empty() ? event.model : event.model + " " + event.id;
        if (readings.empty()) {
            readings = formatFrequency(view.listeningHz());
        }
        entry.data = nlohmann::json{{"model", event.model},
                                    {"id", event.id},
                                    {"channel", event.channel},
                                    {"frequencyHz", event.frequencyHz != 0 ? event.frequencyHz
                                                                           : view.listeningHz()},
                                    {"readings", event.fields},
                                    {"messages", 1}}
                         .dump();
        // As for channels: the journal counts the day's messages.
        entry.sum = {"messages"};
        entry.describe = [readings, many = std::string(m_ui.tr(StringId::JournalDeviceDetail)),
                          one = std::string(m_ui.tr(StringId::JournalDeviceDetailOne))](
                             const nlohmann::json& data) {
            const int64_t messages = data.value("messages", int64_t{1});
            return messages == 1 ? std::vformat(one, std::make_format_args(readings))
                                 : std::vformat(many, std::make_format_args(readings, messages));
        };
        entry.key = key;
        m_services.journal->add(entry);
    });
}

void MainWindow::draw(ShellState& state) {
    m_ui.beginFrame(state.variant, state.language);
    pullData();
    updateMenu(state);

    const ImGuiViewport* viewport = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(viewport->WorkPos);
    ImGui::SetNextWindowSize(viewport->WorkSize);
    ImGui::SetNextWindowViewport(viewport->ID);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0F, 0.0F));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0F);
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(0.0F, 0.0F));
    constexpr ImGuiWindowFlags kShellFlags =
        ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings |
        ImGuiWindowFlags_NoBringToFrontOnFocus | ImGuiWindowFlags_NoDocking;
    ImGui::Begin("##shell", nullptr, kShellFlags);
    ImGui::PopStyleVar(3);

    syncAntenna();
    drawTopBar(state);
    drawBody();
    drawStatusBar();

    // Popovers, at window level so any bar can open them.
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding,
                        ImVec2(m_ui.spacing("16"), m_ui.spacing("16")));
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(m_ui.spacing("8"), m_ui.spacing("8")));
    drawDevicePopup();
    drawGainPopup();
    drawFftPopup();
    drawAudioPopup();
    drawPresetsPopup();
    drawSettingsPopup(state);
    m_antennaPanel.draw(m_ui, m_services.antennaTypes, m_settings.antennas);
    ImGui::PopStyleVar(2);
    AboutInfo about = m_services.about;
    about.updateVersion = m_updates.available ? m_updates.latestVersion : std::string{};
    const auto aboutActions = m_aboutView.draw(m_ui, about);
    if (aboutActions.openWebsite && m_services.openUrl) {
        m_services.openUrl(kWebsiteUrl);
    }
    if (aboutActions.openDownload) {
        openDownloadPage();
    }

    ImGui::End();
    saveSettingsIfChanged(state);
}

// --- Menu bar ------------------------------------------------------------------------

void MainWindow::updateMenu(ShellState& state) {
    // Keys pressed for an Edit command last frame go up now.
    ImGuiIO& io = ImGui::GetIO();
    for (const ImGuiKey key : m_keysToRelease) {
        io.AddKeyEvent(key, false);
    }
    m_keysToRelease.clear();

    if (m_menuLanguage != state.language && m_services.installMenu) {
        std::vector<std::string> presetTitles;
        for (const auto& preset : m_services.presets) {
            const auto name = presetName(preset.id);
            presetTitles.emplace_back(name ? text(*name, state.language) : preset.id);
        }
        m_services.installMenu(buildMenus(state.language, presetTitles));
        m_menuLanguage = state.language;
    }
    if (m_services.takeMenuCommands) {
        for (const int command : m_services.takeMenuCommands()) {
            runCommand(static_cast<Command>(command), state);
        }
    }
    updateMenuState(state);
}

void MainWindow::openSettingsFromMenu() {
    const ImGuiViewport* viewport = ImGui::GetMainViewport();
    m_openSettings = true;
    m_settingsAnchor = ImVec2(viewport->WorkPos.x + viewport->WorkSize.x - m_ui.spacing("16"),
                              viewport->WorkPos.y + m_ui.size("topBar"));
}

void MainWindow::runCommand(Command command, ShellState& state) {
    const bool running = m_status.state == ReceiverState::Running;
    const int value = static_cast<int>(command);
    if (value >= static_cast<int>(Command::PresetFirst)) {
        const auto index = static_cast<size_t>(value - static_cast<int>(Command::PresetFirst));
        if (index < m_services.presets.size() && userMayControl()) {
            if (running && m_status.isDevice) {
                applyPreset(m_services.presets[index]);
                m_tab = m_services.presets[index].id == "adsb" ? Tab::Aircraft : Tab::Spectrum;
            } else {
                m_openDevices = true;  // a preset needs a stick to tune
            }
        }
        return;
    }
    // Edit commands reach the focused text field as ⌘-key presses.
    auto press = [&](ImGuiKey key, bool shift = false) {
        if (!ImGui::GetIO().WantTextInput) {
            return;
        }
        ImGuiIO& io = ImGui::GetIO();
        io.AddKeyEvent(ImGuiMod_Super, true);
        if (shift) {
            io.AddKeyEvent(ImGuiMod_Shift, true);
            m_keysToRelease.push_back(ImGuiMod_Shift);
        }
        io.AddKeyEvent(key, true);
        m_keysToRelease.push_back(key);
        m_keysToRelease.push_back(ImGuiMod_Super);
    };
    auto setTextSize = [&](int step) {
        constexpr std::array<const char*, 3> kSizes{"standard", "large", "larger"};
        int current = 0;
        for (int i = 0; i < 3; ++i) {
            if (state.textSize == kSizes[static_cast<size_t>(i)]) {
                current = i;
            }
        }
        state.textSize =
            kSizes[static_cast<size_t>(std::clamp(step == 0 ? 0 : current + step, 0, 2))];
    };
    auto open = [&](const char* url) {
        if (m_services.openUrl) {
            m_services.openUrl(url);
        }
    };
    switch (command) {
    case Command::None:
    case Command::PresetFirst: break;
    case Command::About: m_aboutView.open(); break;
    case Command::CheckUpdates:
        if (m_services.updates != nullptr) {
            m_services.updates->checkNow();
        }
        break;
    case Command::Settings: openSettingsFromMenu(); break;
    case Command::Quit:
        if (m_services.quit) {
            m_services.quit();
        }
        break;
    case Command::ConnectReceiver:
        if (userMayControl()) {
            m_openDevices = true;
        }
        break;
    case Command::OpenRecording:
        if (userMayControl()) {
            openRecording();
        }
        break;
    case Command::ToggleRecording:
        if (running && userMayControl()) {
            toggleRecording();
        }
        break;
    case Command::CloseSource:
        if (running && userMayControl()) {
            m_services.receiver->close();
        }
        break;
    case Command::ExportCsv: exportJournal(false); break;
    case Command::ExportJson: exportJournal(true); break;
    case Command::CloseWindow:
        // The window in front: the About window if it's open, else the app's.
        if (m_aboutView.isOpen()) {
            m_aboutView.close();
        } else if (m_services.quit) {
            m_services.quit();
        }
        break;
    case Command::Undo: press(ImGuiKey_Z); break;
    case Command::Redo: press(ImGuiKey_Z, true); break;
    case Command::Cut: press(ImGuiKey_X); break;
    case Command::Copy: press(ImGuiKey_C); break;
    case Command::Paste: press(ImGuiKey_V); break;
    case Command::SelectAll: press(ImGuiKey_A); break;
    case Command::ShowDiscover: m_tab = Tab::Discover; break;
    case Command::ShowSpectrum: m_tab = Tab::Spectrum; break;
    case Command::ShowAircraft: m_tab = Tab::Aircraft; break;
    case Command::ShowSatellites: m_tab = Tab::Satellites; break;
    case Command::ShowScanner: m_tab = Tab::Scanner; break;
    case Command::ShowJournal: m_tab = Tab::Journal; break;
    case Command::ShowHelp: m_tab = Tab::Help; break;
    case Command::HelpShortcuts:
        m_tab = Tab::Help;
        m_helpView.jumpTo("shortcuts");
        break;
    case Command::BiggerText: setTextSize(+1); break;
    case Command::SmallerText: setTextSize(-1); break;
    case Command::StandardText: setTextSize(0); break;
    case Command::DarkTheme: state.variant = theme::ThemeVariant::Dark; break;
    case Command::LightTheme: state.variant = theme::ThemeVariant::Light; break;
    case Command::ToggleAutoRecord:
        if (m_services.automation != nullptr) {
            m_services.automation->setEnabled(!m_automation.enabled);
        }
        break;
    case Command::CheckSatDump:
        if (m_services.automation != nullptr) {
            m_services.automation->checkSatDump();
        }
        break;
    case Command::Website: open(kWebsiteUrl); break;
    case Command::SourceCode: open(kSourceUrl); break;
    case Command::ReportProblem: open(kIssuesUrl); break;
    }
}

// What the menus show when opened: disabled (not hidden) when a command
// can't run, checked for the current tab, theme and switches.
void MainWindow::updateMenuState(const ShellState& state) {
    if (!m_services.setMenuState) {
        return;
    }
    const bool running = m_status.state == ReceiverState::Running;
    const bool control = userMayControl();
    const bool typing = ImGui::GetIO().WantTextInput;
    std::map<int, platform::MenuItemState> menu;
    auto set = [&](Command command, bool enabled, bool checked = false, std::string title = {}) {
        menu[static_cast<int>(command)] = {enabled, checked, std::move(title)};
    };
    const bool recording = m_recording.state != RecorderState::Idle;
    set(Command::ConnectReceiver, control);
    set(Command::OpenRecording, control);
    set(Command::ToggleRecording,
        running && control && m_recording.state != RecorderState::Finishing, false,
        cstr(m_ui.tr(recording ? StringId::MenuStopRecording : StringId::MenuStartRecording)));
    set(Command::CloseSource, running && control, false,
        cstr(m_ui.tr(m_status.isDevice || !running ? StringId::MenuCloseReceiver
                                                   : StringId::MenuCloseRecording)));
    const bool journal = m_services.journal != nullptr && m_journal.open;
    set(Command::ExportCsv, journal);
    set(Command::ExportJson, journal);
    for (const Command edit : {Command::Undo, Command::Redo, Command::Cut, Command::Copy,
                               Command::Paste, Command::SelectAll}) {
        set(edit, typing);
    }
    set(Command::ShowDiscover, true, m_tab == Tab::Discover);
    set(Command::ShowSpectrum, true, m_tab == Tab::Spectrum);
    set(Command::ShowAircraft, true, m_tab == Tab::Aircraft);
    set(Command::ShowSatellites, true, m_tab == Tab::Satellites);
    set(Command::ShowScanner, true, m_tab == Tab::Scanner);
    set(Command::ShowJournal, true, m_tab == Tab::Journal);
    set(Command::ShowHelp, true, m_tab == Tab::Help);
    set(Command::BiggerText, state.textSize != "larger");
    set(Command::SmallerText, state.textSize != "standard");
    set(Command::StandardText, state.textSize != "standard");
    set(Command::DarkTheme, true, state.variant == theme::ThemeVariant::Dark);
    set(Command::LightTheme, true, state.variant == theme::ThemeVariant::Light);
    set(Command::ToggleAutoRecord, m_services.automation != nullptr, m_automation.enabled);
    set(Command::CheckSatDump, m_services.automation != nullptr);
    set(Command::CheckUpdates, m_services.updates != nullptr && !m_updates.checking);
    for (size_t i = 0; i < m_services.presets.size(); ++i) {
        menu[static_cast<int>(Command::PresetFirst) + static_cast<int>(i)] = {control, false, {}};
    }
    m_services.setMenuState(std::move(menu));
}

void MainWindow::saveSettingsIfChanged(const ShellState& state) {
    m_settings.theme = state.variant == theme::ThemeVariant::Light ? "light" : "dark";
    m_settings.language = state.language == Language::Romanian ? "ro" : "en";
    m_settings.textSize = state.textSize;
    m_settings.minElevationDeg = std::round(static_cast<double>(m_minElevation));
    if (m_services.automation != nullptr && m_services.saveAutoRecord) {
        m_settings.autoRecord = m_automation.enabled;
    }
    if (m_tab == Tab::Discover) {
        m_settings.discoverySeen = true;
    }
    if (m_settings != m_savedSettings && m_services.saveSettings) {
        m_services.saveSettings(m_settings);
        m_savedSettings = m_settings;
    }
}

// The update check: what it found is kept in the settings (when a check
// last got through, and the newest version), so the next run knows it too.
void MainWindow::updateUpdates() {
    if (m_services.updates == nullptr) {
        return;
    }
    m_updates = m_services.updates->status();
    m_settings.latestVersion = m_updates.latestVersion;
    if (m_updates.lastChecked) {
        // Whole seconds: settings.json keeps no more, so a reloaded value
        // compares equal and isn't written again.
        m_settings.updateCheckedUtc =
            std::chrono::floor<std::chrono::seconds>(*m_updates.lastChecked);
    }
}

// The download page, in the app's language. Its address is fixed in the app
// (UpdateCheck.h): nothing the server answers can change it.
void MainWindow::openDownloadPage() {
    if (m_services.openUrl) {
        m_services.openUrl(std::string(m_ui.language() == Language::Romanian
                                           ? app::kDownloadPageRomanian
                                           : app::kDownloadPageEnglish));
    }
}

// Journal entries: each pass outcome (and its images), each recording the
// user made, and each aircraft once per UTC day (updated when its callsign
// arrives). Only posts to the journal's thread.
void MainWindow::updateJournal() {
    store::JournalService* journal = m_services.journal;
    if (journal == nullptr) {
        return;
    }
    m_journal = journal->snapshot();
    const auto now = store::Clock::now();

    if (const auto& last = m_automation.last; last && last->serial > m_journaledOutcome) {
        m_journaledOutcome = last->serial;
        store::JournalEvent pass;
        pass.kind = store::EventKind::Pass;
        pass.timeUtc = last->aos;
        pass.title = last->satellite;
        pass.detail = outcomeMessage(*last);
        pass.path = last->ok ? std::string() : last->log.string();
        nlohmann::json data{{"ok", last->ok},
                            {"images", last->images},
                            {"failure", static_cast<int>(last->failure)},
                            {"error", last->error},
                            {"folder", last->folder.string()}};
        // The antenna, so results can be compared between antennas (and
        // found by searching for its name).
        if (last->antenna) {
            pass.detail += " · " + last->antenna->name;
            data["antenna"] = {{"name", last->antenna->name}, {"type", last->antenna->type}};
            data["antennaChanged"] = last->antennaChanged;
        }
        pass.data = data.dump();
        journal->add(pass);
        if (last->ok) {
            store::JournalEvent images = pass;
            images.kind = store::EventKind::Images;
            images.detail = std::to_string(last->images) + " PNG" +
                            (last->antenna ? " · " + last->antenna->name : std::string());
            images.path = last->folder.string();
            journal->add(images);
        }
    }

    // A recording the user made, once it has finished cleanly.
    if (!m_recording.path.empty() && m_recording.path != m_trackedRecording) {
        m_trackedRecording = m_recording.path;
        m_trackedByUser = userMayControl();  // a pass's recording is journaled as the pass
        m_trackedDone = false;
        m_trackedAntenna = m_syncedAntenna;
    }
    if (!m_trackedDone && m_trackedByUser && m_recording.path == m_trackedRecording &&
        m_recording.state == RecorderState::Idle && m_recording.error.empty() &&
        m_recording.bytesWritten > 0) {
        m_trackedDone = true;
        store::JournalEvent recording;
        recording.kind = store::EventKind::Recording;
        recording.timeUtc = m_recording.startUtc;
        recording.title = m_recording.path.filename().string();
        recording.detail = formatBytes(m_recording.bytesWritten);
        if (m_trackedAntenna) {
            recording.detail += " · " + m_trackedAntenna->name;
            recording.data = nlohmann::json{{"antenna",
                                             {{"name", m_trackedAntenna->name},
                                              {"type", m_trackedAntenna->type}}}}
                                 .dump();
        }
        recording.path = m_recording.path.string();
        journal->add(recording);
    }

    // Aircraft, one row per day.
    const std::string day = std::format("{:%F}", std::chrono::floor<std::chrono::days>(now));
    if (day != m_journalDay) {
        m_journalDay = day;
        m_journaledAircraft.clear();
    }
    for (const auto& [icaoKey, aircraft] : m_aircraft.aircraft()) {
        const auto it = m_journaledAircraft.find(aircraft.icao);
        if (it != m_journaledAircraft.end() && it->second == aircraft.callsign) {
            continue;
        }
        m_journaledAircraft[aircraft.icao] = aircraft.callsign;
        const std::string icao = std::format("{:06X}", aircraft.icao);
        store::JournalEvent event;
        event.kind = store::EventKind::Aircraft;
        event.timeUtc = now;
        event.title = aircraft.callsign.empty() ? icao : aircraft.callsign;
        event.detail = "ICAO " + icao;
        event.data = nlohmann::json{{"icao", icao}, {"callsign", aircraft.callsign}}.dump();
        event.key = "aircraft:" + day + ":" + icao;
        journal->add(event);
    }
}

// --- Top bar ----------------------------------------------------------------------

void MainWindow::drawTopBar(ShellState& /*state*/) {
    const float height = m_ui.size("topBar");
    beginArea("##topbar", height, m_ui.color("bg/surface"));

    ImDrawList& drawList = *ImGui::GetWindowDrawList();
    const ImVec2 origin = ImGui::GetWindowPos();
    const float width = ImGui::GetWindowWidth();
    const float pad = m_ui.spacing("16");
    const float gap = m_ui.spacing("8");
    const float group = m_ui.spacing("24");
    const float controlY = origin.y + (height - m_ui.size("control")) * 0.5F;
    const float chipY = origin.y + (height - m_ui.size("controlCompact")) * 0.5F;
    const bool running = m_status.state == ReceiverState::Running;
    const bool isDevice = running && m_status.isDevice;

    // Left: logo, frequency (the VFO) with its presets, gain, mode, sound.
    drawLogoSymbol(drawList, ImVec2(origin.x + pad, origin.y + (height - kTopBarLogoPx) * 0.5F),
                   kTopBarLogoPx,
                   {m_ui.logoColor("rings"), m_ui.logoColor("pass"), m_ui.color("bg/surface")});
    float x = origin.x + pad + kTopBarLogoPx + group;
    // A pass holds the stick: everything that tunes or records is locked
    // (the banner says why). Settings stay open.
    const bool locked = !userMayControl();
    ImGui::BeginDisabled(locked);
    if (running) {
        const float freqY = origin.y + (height - m_frequency.height(m_ui)) * 0.5F;
        if (auto tuned = m_frequency.draw(m_ui, ImVec2(x, freqY), m_vfoHz, !locked,
                                          device::kMinFrequencyHz, device::kMaxFrequencyHz)) {
            tuneTo(*tuned);
        }
        x += m_frequency.width(m_ui, m_vfoHz) + gap;
        if (m_ui.iconButton("##presets", ImVec2(x, controlY), Icon::ChevronDown,
                            m_ui.tr(StringId::PresetsLabel))) {
            m_openPresets = true;
            m_presetsAnchor = ImVec2(x, origin.y + height);
        }
        x += m_ui.iconButtonWidth() + group;
    }
    if (isDevice) {
        const auto& gain = m_status.deviceSettings.gainTenthsDb;
        const std::string label = cstr(m_ui.tr(StringId::GainLabel)) + " " +
                                  (gain ? formatGain(*gain) : cstr(m_ui.tr(StringId::GainAuto)));
        const ImVec2 gainAnchor(x, origin.y + height);
        if (m_ui.button("##gain", ImVec2(x, controlY), label, ButtonKind::Secondary,
                        Icon::ChevronDown, !locked)) {
            m_openGain = true;
            m_gainAnchor = gainAnchor;
        }
        UiKit::tooltip(m_ui.tr(StringId::TipGain));
        x += m_ui.buttonWidth(label, Icon::ChevronDown) + gap;
        // The converter clips: a warning chip right after the gain, since
        // the gain is the fix. A click opens the gain popover.
        if (m_status.overloaded) {
            const std::string_view overload = m_ui.tr(StringId::GainOverload);
            if (m_ui.chip("##overload", ImVec2(x, chipY), overload, Status::Warning, !locked, false,
                          Icon::Alert)) {
                m_openGain = true;
                m_gainAnchor = gainAnchor;  // the popover opens under the gain
            }
            UiKit::tooltip(m_ui.trf(StringId::TipGainOverload,
                                    formatPercentOfSamples(m_status.clippedFraction)));
            x += m_ui.chipWidth(overload, false, Icon::Alert) + gap;
        }
    }
    if (running) {
        const std::array<std::string_view, 4> modes{m_ui.tr(StringId::ModeOff), "WFM", "NFM", "AM"};
        int mode = static_cast<int>(m_demod.mode);
        if (m_ui.segmented("mode", ImVec2(x, controlY), modes.data(), 4, mode,
                           m_ui.tr(StringId::TipMode))) {
            setMode(static_cast<dsp::DemodMode>(mode));
        }
        x += m_ui.segmentedWidth(modes.data(), 4) + gap;
        if (m_ui.iconButton("##audio", ImVec2(x, controlY), Icon::Speaker,
                            m_ui.tr(StringId::AudioLabel))) {
            m_openAudio = true;
            m_audioAnchor = ImVec2(x, origin.y + height);
        }
    }
    ImGui::EndDisabled();

    // Right, from the edge inwards: settings, record, live chip, device chip.
    float right = origin.x + width - pad - m_ui.iconButtonWidth();
    if (m_ui.iconButton("##settings", ImVec2(right, controlY), Icon::Settings,
                        m_ui.tr(StringId::SettingsLabel))) {
        m_openSettings = true;
        m_settingsAnchor = ImVec2(right + m_ui.iconButtonWidth(), origin.y + height);
    }
    ImGui::BeginDisabled(locked);
    if (running) {
        const bool recording = m_recording.state != RecorderState::Idle;
        const std::string_view label =
            recording ? m_ui.tr(StringId::StopRecording) : m_ui.tr(StringId::Record);
        const Icon icon = recording ? Icon::Stop : Icon::Record;
        right -= gap + m_ui.buttonWidth(label, icon);
        if (m_ui.button("##record", ImVec2(right, controlY), label, ButtonKind::Secondary, icon,
                        !locked && m_recording.state != RecorderState::Finishing)) {
            toggleRecording();
        }
        UiKit::tooltip(m_ui.tr(StringId::TipRecord));
        const std::string_view live =
            m_status.isDevice ? m_ui.tr(StringId::ChipLive) : m_ui.tr(StringId::ChipReplay);
        const Status liveStatus = m_status.isDevice ? Status::Live : Status::Neutral;
        right -= gap + m_ui.chipWidth(live, true);
        m_ui.chip("##live", ImVec2(right, chipY), live, liveStatus, false, true);
        UiKit::tooltip(m_ui.tr(m_status.isDevice ? StringId::TipLive : StringId::TipReplay));
    }
    std::string deviceLabel = cstr(m_ui.tr(StringId::ReceiverChipNone));
    if (m_status.state == ReceiverState::Opening) {
        deviceLabel = cstr(m_ui.tr(StringId::ReceiverChipOpening));
    } else if (running) {
        deviceLabel = m_status.source.name;
    }
    right -= gap + m_ui.chipWidth(deviceLabel, false);
    if (m_ui.chip("##device", ImVec2(right, chipY), deviceLabel, Status::Neutral, true, false)) {
        m_openDevices = true;
    }
    UiKit::tooltip(m_ui.tr(StringId::TipDevice));
    m_deviceAnchor = ImVec2(right + m_ui.chipWidth(deviceLabel, false),
                            chipY + m_ui.size("controlCompact") + gap);
    ImGui::EndDisabled();

    drawList.AddRectFilled(ImVec2(origin.x, origin.y + height - m_ui.border()),
                           ImVec2(origin.x + width, origin.y + height),
                           m_ui.color("border/subtle"));
    ImGui::EndChild();
}

void MainWindow::toggleRecording() {
    device::Receiver& receiver = *m_services.receiver;
    if (m_recording.state == RecorderState::Recording) {
        receiver.stopRecording();
    } else {
        receiver.startRecording(m_services.recordingsFolder, "Zarescope " + m_services.versionText);
    }
}

// --- Banners ------------------------------------------------------------------------

// Draws at most one banner (recording first, then recording notices, then
// receiver errors) and returns its height, or 0.
float MainWindow::drawBanner(float top) {
    const ImVec2 min(ImGui::GetWindowPos().x, top);
    const float width = ImGui::GetWindowWidth();

    // Automatic pass recording outranks everything: it holds the stick.
    if (m_services.automation != nullptr) {
        app::PassAutomation& automation = *m_services.automation;
        const auto& current = m_automation.current;
        const auto now = sat::Clock::now();
        switch (m_automation.phase) {
        case app::AutomationPhase::Preparing:
            if (current &&
                m_ui.banner("##passPreparing", min, width, Status::PassImminent, Icon::Dot, {},
                            m_ui.trf(StringId::PassPreparing, formatFrequency(current->frequencyHz),
                                     current->pass.satellite),
                            m_ui.tr(StringId::Cancel))) {
                automation.stopCurrent();
            }
            return m_ui.size("recordBanner");
        case app::AutomationPhase::Recording:
            if (current) {
                const auto& pass = current->pass.pass;
                const auto left =
                    std::chrono::duration_cast<std::chrono::seconds>(pass.los - now).count();
                const float progress = static_cast<float>(
                    std::chrono::duration<double>(now - pass.aos).count() /
                    std::max(1.0, std::chrono::duration<double>(pass.los - pass.aos).count()));
                std::string message = m_ui.trf(StringId::PassRecording, current->pass.satellite,
                                               formatDuration(std::max<int64_t>(left, 0)),
                                               formatBytes(m_automation.bytesRecorded));
                // The antenna profile: the REC banner holds the slot, so the
                // warning rides on it (the Satellites card has the details).
                if (const auto notice = antennaNotice(current->pass.noradId);
                    notice && notice->warn) {
                    message += " · " + cstr(m_ui.tr(StringId::PassWrongAntenna));
                }
                if (m_ui.banner("##passRecording", min, width, Status::Recording, Icon::Record,
                                "REC", message, m_ui.tr(StringId::StopRecording), progress)) {
                    automation.stopCurrent();
                }
            }
            return m_ui.size("recordBanner");
        case app::AutomationPhase::Finishing:
            if (current) {
                m_ui.banner("##passSaving", min, width, Status::PassImminent, Icon::Dot, {},
                            m_ui.trf(StringId::PassSaving, current->pass.satellite), {});
            }
            return m_ui.size("recordBanner");
        case app::AutomationPhase::Decoding:
            if (current) {
                const float percent = m_automation.satdump.progressPercent;
                const std::string message =
                    percent > 0.0F ? m_ui.trf(StringId::PassDecodingPercent,
                                              current->pass.satellite, static_cast<int>(percent))
                                   : m_ui.trf(StringId::PassDecoding, current->pass.satellite);
                m_ui.banner("##passDecoding", min, width, Status::PassImminent, Icon::Dot, {},
                            message, {}, percent / 100.0F);
            }
            return m_ui.size("recordBanner");
        case app::AutomationPhase::Off:
        case app::AutomationPhase::Waiting: break;
        }
        // The antenna profile: from five minutes before AOS, the wrong
        // antenna (or none said), with the next step. Never blocks the pass.
        if (const auto warning = antennaWarning();
            warning && passKey(warning->first) != m_dismissedAntennaPass) {
            const auto& [planned, notice] = *warning;
            const device::AntennaProfile& profile = m_settings.antennas;
            const bool canSwitch =
                profile.antennas.size() > (profile.connectedAntenna() != nullptr ? 1U : 0U);
            bool dismiss = false;
            if (m_ui.banner(
                    "##antennaWarning", min, width, Status::Warning, Icon::Alert, {}, notice.text,
                    m_ui.tr(canSwitch ? StringId::AntennaSwitched : StringId::AntennaEditAll),
                    -1.0F, m_ui.tr(StringId::Dismiss), &dismiss)) {
                if (canSwitch) {
                    m_antennaPanel.openSwitch(notice.alternatives);
                } else {
                    m_antennaPanel.openEditor();
                }
            }
            if (dismiss) {
                m_dismissedAntennaPass = passKey(planned);
            }
            return m_ui.size("recordBanner");
        }
        if (const auto& last = m_automation.last; last && last->serial != m_dismissedOutcome) {
            const bool ok = last->failure == app::PassFailure::None;
            // Success opens the images; a failure with a log opens the log.
            const std::filesystem::path target = ok ? last->folder : last->log;
            const std::string_view action = target.empty() ? m_ui.tr(StringId::Dismiss)
                                            : ok           ? m_ui.tr(StringId::ShowInFinder)
                                                           : m_ui.tr(StringId::ShowLog);
            bool dismiss = false;
            const bool clicked = m_ui.banner(
                "##passOutcome", min, width, ok ? Status::Success : Status::Warning,
                ok ? Icon::Check : Icon::Alert, {}, outcomeMessage(*last), action, -1.0F,
                target.empty() ? std::string_view{} : m_ui.tr(StringId::Dismiss), &dismiss);
            if (clicked && !target.empty() && m_services.reveal) {
                m_services.reveal(target);
            }
            if (clicked || dismiss) {
                m_dismissedOutcome = last->serial;
            }
            return m_ui.size("recordBanner");
        }
    }

    if (m_recording.state != RecorderState::Idle) {
        const auto elapsed = std::chrono::duration_cast<std::chrono::seconds>(
                                 std::chrono::system_clock::now() - m_recording.startUtc)
                                 .count();
        const std::string message =
            m_ui.trf(StringId::RecordingBanner, formatFrequency(m_status.source.centerFrequencyHz),
                     formatDuration(elapsed), formatBytes(m_recording.bytesWritten));
        if (m_ui.banner("##stopRecording", min, width, Status::Recording, Icon::Record, "REC",
                        message, m_ui.tr(StringId::StopRecording))) {
            m_services.receiver->stopRecording();
        }
        return m_ui.size("recordBanner");
    }
    const bool recordingNotice = (m_recording.endedByRetune || !m_recording.error.empty()) &&
                                 m_recording.path != m_dismissedRecording;
    if (recordingNotice) {
        const bool failed = !m_recording.error.empty();
        const std::string message =
            failed ? m_ui.trf(StringId::RecordingFailed, m_recording.error)
                   : m_ui.trf(StringId::RecordingEndedRetune, m_recording.path.filename().string());
        if (m_ui.banner("##dismissRecording", min, width, failed ? Status::Error : Status::Warning,
                        Icon::Alert, {}, message, m_ui.tr(StringId::Dismiss))) {
            m_dismissedRecording = m_recording.path;
        }
        return m_ui.size("recordBanner");
    }
    if (!m_status.error.empty() && m_status.error != m_dismissedError) {
        const std::string message = m_status.state == ReceiverState::Failed
                                        ? m_ui.trf(StringId::ReceiverFailed, m_status.error)
                                        : m_status.error;
        if (m_ui.banner("##dismissError", min, width, Status::Error, Icon::Alert, {}, message,
                        m_ui.tr(StringId::Dismiss))) {
            m_dismissedError = m_status.error;
        }
        return m_ui.size("recordBanner");
    }
    // A check the user asked for: while it runs, then what it found, until
    // dismissed. Automatic checks never show here; they only light the
    // status bar's chip.
    if (m_updates.checkingManual) {
        m_ui.banner("##updateChecking", min, width, Status::Neutral, Icon::Dot, {},
                    m_ui.tr(StringId::UpdatesChecking), {});
        return m_ui.size("recordBanner");
    }
    if (m_updates.manualSerial > m_dismissedUpdate) {
        const std::string current = m_services.about.version;
        bool dismiss = false;
        bool clicked = false;
        switch (m_updates.manualOutcome) {
        case app::UpdateOutcome::Available:
            clicked = m_ui.banner(
                "##updateOutcome", min, width, Status::Neutral, Icon::Dot, {},
                m_ui.trf(StringId::UpdatesAvailable, m_updates.latestVersion, current),
                m_ui.tr(StringId::UpdatesDownload), -1.0F, m_ui.tr(StringId::Dismiss), &dismiss);
            if (clicked) {
                openDownloadPage();
            }
            break;
        case app::UpdateOutcome::UpToDate:
            clicked = m_ui.banner("##updateOutcome", min, width, Status::Success, Icon::Check, {},
                                  m_ui.trf(StringId::UpdatesUpToDate, current),
                                  m_ui.tr(StringId::Dismiss));
            break;
        case app::UpdateOutcome::Failed:
        case app::UpdateOutcome::None:
            clicked = m_ui.banner("##updateOutcome", min, width, Status::Warning, Icon::Alert, {},
                                  m_ui.trf(StringId::UpdatesFailed, m_updates.manualError),
                                  m_ui.tr(StringId::Dismiss));
            break;
        }
        if (clicked || dismiss) {
            m_dismissedUpdate = m_updates.manualSerial;
        }
        return m_ui.size("recordBanner");
    }
    return 0.0F;
}

// --- Body ---------------------------------------------------------------------------

void MainWindow::drawBody() {
    // What is left above the status bar, less the item spacing ImGui puts
    // between the two areas (without it the status bar's bottom 8 px fell
    // below the window's edge).
    const float height =
        ImGui::GetContentRegionAvail().y - m_ui.size("statusBar") - ImGui::GetStyle().ItemSpacing.y;
    beginArea("##body", height, m_ui.color("bg/base"));
    const ImVec2 origin = ImGui::GetWindowPos();
    const ImVec2 size = ImGui::GetWindowSize();

    const float bannerHeight = drawBanner(origin.y);
    const ImVec2 contentOrigin(origin.x, origin.y + bannerHeight);
    const ImVec2 contentSize(size.x, size.y - bannerHeight);
    // The tabs are always there: satellite passes need no receiver.
    const float tabs = drawTabs(contentOrigin, contentSize.x);
    const ImVec2 areaOrigin(contentOrigin.x, contentOrigin.y + tabs);
    const ImVec2 areaSize(contentSize.x, contentSize.y - tabs);
    const bool running = m_status.state == ReceiverState::Running;
    switch (m_tab) {
    case Tab::Discover: drawDiscoveryArea(areaOrigin, areaSize); break;
    case Tab::Journal: drawJournalArea(areaOrigin, areaSize); break;
    case Tab::Help: drawHelpArea(areaOrigin, areaSize); break;
    case Tab::Aircraft:
        if (running) {
            drawAircraftArea(areaOrigin, areaSize);
        } else {
            drawEmptyState(areaOrigin, areaSize);
        }
        break;
    case Tab::Satellites: {
        const float pad = m_ui.spacing("16");
        const auto actions = m_satelliteView.draw(
            m_ui, ImVec2(areaOrigin.x + pad, areaOrigin.y),
            ImVec2(areaSize.x - 2.0F * pad, areaSize.y - pad), m_satellites,
            m_services.satellites != nullptr ? m_services.satellites->catalog()
                                             : std::vector<sat::Satellite>{},
            m_services.automation != nullptr ? &m_automation : nullptr,
            m_services.online != nullptr && m_online.switches.catalogCheck ? &m_online.catalog
                                                                           : nullptr,
            [this](uint32_t noradId) { return antennaNotice(noradId); });
        if (actions.switchAntenna) {
            m_antennaPanel.openSwitch(*actions.switchAntenna);
        }
        if (m_services.automation != nullptr) {
            if (actions.autoRecord) {
                m_services.automation->setEnabled(*actions.autoRecord);
            }
            if (actions.checkSatDump) {
                m_services.automation->checkSatDump();
            }
        }
        break;
    }
    case Tab::Scanner:
        if (running) {
            drawScannerArea(areaOrigin, areaSize);
        } else {
            drawEmptyState(areaOrigin, areaSize);
        }
        break;
    case Tab::Spectrum:
        if (running) {
            drawSpectrumArea(areaOrigin, areaSize);
        } else {
            drawEmptyState(areaOrigin, areaSize);
        }
        break;
    }
    // The areas place their widgets with SetCursorScreenPos; end with an
    // item at the origin so ImGui doesn't read that as growing the window.
    ImGui::SetCursorScreenPos(origin);
    ImGui::Dummy(ImVec2(0.0F, 0.0F));
    ImGui::EndChild();
}

void MainWindow::drawEmptyState(ImVec2 origin, ImVec2 size) {
    ImDrawList& drawList = *ImGui::GetWindowDrawList();
    const std::string_view title = m_ui.tr(StringId::EmptyTitle);
    const std::string_view body = m_ui.tr(StringId::EmptyBody);
    const std::string_view connect = m_ui.tr(StringId::ConnectReceiver);
    const std::string_view open = m_ui.tr(StringId::OpenRecording);

    const float measure = std::min(kMeasurePx, size.x - 2.0F * m_ui.spacing("24"));
    const ImVec2 titleSize = m_ui.textSize(TypeRole::Display, title);
    const ImVec2 bodySize = m_ui.textSize(TypeRole::Body, body, measure);
    const float buttonsWidth =
        m_ui.buttonWidth(connect) + m_ui.spacing("8") + m_ui.buttonWidth(open);
    const float blockWidth = std::max({kEmptyStateLogoPx, titleSize.x, bodySize.x, buttonsWidth});
    const float blockHeight = kEmptyStateLogoPx + m_ui.spacing("24") + titleSize.y +
                              m_ui.spacing("8") + bodySize.y + m_ui.spacing("24") +
                              m_ui.size("control");

    ImVec2 pos(origin.x + (size.x - blockWidth) * 0.5F, origin.y + (size.y - blockHeight) * 0.5F);
    drawLogoSymbol(drawList, pos, kEmptyStateLogoPx,
                   {m_ui.logoColor("rings"), m_ui.logoColor("pass"), m_ui.color("bg/base")});
    pos.y += kEmptyStateLogoPx + m_ui.spacing("24");
    m_ui.drawText(drawList, TypeRole::Display, pos, m_ui.color("text/primary"), title);
    pos.y += titleSize.y + m_ui.spacing("8");
    m_ui.drawText(drawList, TypeRole::Body, pos, m_ui.color("text/secondary"), body, measure);
    pos.y += bodySize.y + m_ui.spacing("24");
    if (m_ui.button("##connect", pos, connect, ButtonKind::Primary)) {
        m_openDevices = true;
    }
    if (m_ui.button("##open", ImVec2(pos.x + m_ui.buttonWidth(connect) + m_ui.spacing("8"), pos.y),
                    open, ButtonKind::Secondary)) {
        openRecording();
    }
}

float MainWindow::drawTabs(ImVec2 origin, float width) {
    ImDrawList& drawList = *ImGui::GetWindowDrawList();
    const float pad = m_ui.spacing("16");
    const float tabHeight = m_ui.size("control") + m_ui.spacing("8");
    drawList.AddRectFilled(ImVec2(origin.x, origin.y + tabHeight - m_ui.border()),
                           ImVec2(origin.x + width, origin.y + tabHeight),
                           m_ui.color("border/subtle"));

    // Tabs: label style, the active one in text/primary with the 2-px
    // accent "horizon rule" underneath (DESIGN.md §4–5).
    const std::string aircraftLabel = m_aircraft.aircraft().empty()
                                          ? cstr(m_ui.tr(StringId::TabAircraft))
                                          : cstr(m_ui.tr(StringId::TabAircraft)) + " · " +
                                                std::to_string(m_aircraft.aircraft().size());
    struct TabEntry {
        Tab tab;
        std::string label;
        StringId tip;
    };
    const std::string scannerLabel = m_scannerView.signalCount() == 0
                                         ? cstr(m_ui.tr(StringId::TabScanner))
                                         : cstr(m_ui.tr(StringId::TabScanner)) + " · " +
                                               std::to_string(m_scannerView.signalCount());
    const std::array<TabEntry, 7> tabs{{
        {Tab::Discover, cstr(m_ui.tr(StringId::TabDiscover)), StringId::TipTabDiscover},
        {Tab::Spectrum, cstr(m_ui.tr(StringId::TabSpectrum)), StringId::TipTabSpectrum},
        {Tab::Aircraft, aircraftLabel, StringId::TipTabAircraft},
        {Tab::Satellites, cstr(m_ui.tr(StringId::TabSatellites)), StringId::TipTabSatellites},
        {Tab::Scanner, scannerLabel, StringId::TipTabScanner},
        {Tab::Journal, cstr(m_ui.tr(StringId::TabJournal)), StringId::TipTabJournal},
        {Tab::Help, cstr(m_ui.tr(StringId::TabHelp)), StringId::TipTabHelp},
    }};
    const float rule = m_ui.tokens().border("focus").value_or(2.0F);
    float x = origin.x + pad;
    for (const auto& [tab, label, tip] : tabs) {
        const float w = m_ui.textSize(TypeRole::Label, label).x;
        ImGui::SetCursorScreenPos(ImVec2(x - m_ui.spacing("8"), origin.y));
        ImGui::PushID(static_cast<int>(tab));
        if (ImGui::InvisibleButton("##tab", ImVec2(w + 2.0F * m_ui.spacing("8"), tabHeight))) {
            m_tab = tab;
        }
        UiKit::tooltip(m_ui.tr(tip));
        const bool hovered = ImGui::IsItemHovered();
        ImGui::PopID();
        const bool active = m_tab == tab;
        m_ui.drawTextCentered(drawList, TypeRole::Label, x, origin.y, tabHeight,
                              m_ui.color(active || hovered ? "text/primary" : "text/secondary"),
                              label);
        if (active) {
            drawList.AddRectFilled(ImVec2(x, origin.y + tabHeight - rule),
                                   ImVec2(x + w, origin.y + tabHeight), m_ui.color("accent"));
        }
        x += w + m_ui.spacing("24");
    }

    // FFT information, right-aligned on the spectrum tab; opens its settings.
    if (m_tab == Tab::Spectrum && m_status.state == ReceiverState::Running) {
        const double binHz = m_status.source.sampleRateSps /
                             static_cast<double>(std::max<size_t>(m_status.fftSize, 1));
        const std::string binText = binHz >= 1000.0 ? std::format("{:.2f} kHz", binHz / 1000.0)
                                                    : std::format("{:.0f} Hz", binHz);
        const std::string info = m_ui.trf(StringId::FftInfo, m_status.fftSize, binText);
        const float infoWidth = m_ui.buttonWidth(info, Icon::ChevronDown);
        const ImVec2 infoPos(origin.x + width - pad - infoWidth,
                             origin.y + (tabHeight - m_ui.size("control")) * 0.5F);
        if (m_ui.button("##fft", infoPos, info, ButtonKind::Secondary, Icon::ChevronDown)) {
            m_openFft = true;
            m_fftAnchor = ImVec2(infoPos.x + infoWidth, origin.y + tabHeight);
        }
        UiKit::tooltip(m_ui.tr(StringId::TipFft));
    }
    return tabHeight + m_ui.spacing("8");
}

// Asks where to save, then exports what the Journal tab shows (its filter).
void MainWindow::exportJournal(bool json) {
    if (m_services.journal == nullptr || !m_services.chooseExportFile) {
        return;
    }
    const std::string name =
        "zarescope-journal-" +
        std::format("{:%F}",
                    std::chrono::floor<std::chrono::days>(std::chrono::system_clock::now())) +
        (json ? ".json" : ".csv");
    if (auto file = m_services.chooseExportFile(name)) {
        m_services.journal->exportTo(*file, json);
    }
}

void MainWindow::drawHelpArea(ImVec2 origin, ImVec2 size) {
    const Guide* guide =
        m_ui.language() == Language::Romanian ? m_services.guideRomanian : m_services.guideEnglish;
    if (guide == nullptr) {
        guide = m_services.guideEnglish;  // better than nothing
    }
    const std::string footer = "Zarescope " + m_services.versionText;
    const auto actions =
        m_helpView.draw(m_ui, ImVec2(origin.x + m_ui.spacing("16"), origin.y),
                        ImVec2(size.x - 2.0F * m_ui.spacing("16"), size.y), guide, footer);
    if (actions.openWebsite && m_services.openUrl) {
        m_services.openUrl(kWebsiteUrl);
    }
}

void MainWindow::drawJournalArea(ImVec2 origin, ImVec2 size) {
    const float pad = m_ui.spacing("16");
    const auto actions = m_journalView.draw(m_ui, ImVec2(origin.x + pad, origin.y),
                                            ImVec2(size.x - 2.0F * pad, size.y - pad), m_journal);
    store::JournalService* journal = m_services.journal;
    if (journal == nullptr) {
        return;
    }
    if (actions.filter) {
        journal->setFilter(*actions.filter);
    }
    if (actions.exportJson) {
        exportJournal(*actions.exportJson);
    }
    if (actions.reveal && m_services.reveal) {
        m_services.reveal(*actions.reveal);
    }
}

void MainWindow::drawDiscoveryArea(ImVec2 origin, ImVec2 size) {
    DiscoveryState state;
    state.hasStation = m_settings.station.has_value();
    state.receiverRunning = m_status.state == ReceiverState::Running;
    state.receiverIsDevice = state.receiverRunning && m_status.isDevice;
    // The antenna profile: a personal line under each entry's antenna advice.
    state.antennaLine = [this](std::string_view presetId) {
        const auto preset = std::ranges::find(m_services.presets, presetId, &device::Preset::id);
        return preset == m_services.presets.end()
                   ? PresetAntennaLine{}
                   : presetAntennaLine(m_ui, m_settings.antennas, *preset);
    };
    const auto actions = m_discoveryView.draw(m_ui, origin, size, state);
    if (actions.openSettings) {
        m_openSettings = true;
        m_settingsAnchor = ImVec2(ImGui::GetMainViewport()->WorkPos.x +
                                      ImGui::GetMainViewport()->WorkSize.x - m_ui.spacing("16"),
                                  ImGui::GetMainViewport()->WorkPos.y + m_ui.size("topBar"));
    }
    if (actions.openDevices) {
        m_openDevices = true;
    }
    if (actions.applyPreset && userMayControl()) {
        for (const auto& preset : m_services.presets) {
            if (preset.id == *actions.applyPreset) {
                applyPreset(preset);
                m_tab = actions.showAircraft ? Tab::Aircraft : Tab::Spectrum;
            }
        }
    }
    if (actions.showSatellites) {
        m_tab = Tab::Satellites;
    }
}

void MainWindow::drawSpectrumArea(ImVec2 origin, ImVec2 size) {
    // In wideband FM, what the station says (RDS) on a row over the plot.
    if (m_demod.mode == dsp::DemodMode::Wfm && m_status.state == ReceiverState::Running) {
        const float pad = m_ui.spacing("16");
        const float used =
            m_rdsView.draw(m_ui, ImVec2(origin.x + pad, origin.y), size.x - 2.0F * pad);
        origin.y += used;
        size.y -= used;
    }
    if (auto tuned = m_spectrum.draw(m_ui, origin, size, vfo()); tuned && userMayControl()) {
        tuneTo(*tuned);
    }
}

void MainWindow::drawAircraftArea(ImVec2 origin, ImVec2 size) {
    ImDrawList& drawList = *ImGui::GetWindowDrawList();
    const float pad = m_ui.spacing("16");
    ImVec2 inner(origin.x + pad, origin.y);
    ImVec2 innerSize(size.x - 2.0F * pad, size.y - pad);
    // The sky check's line on top, while it's on.
    const bool skyOn = m_services.online != nullptr && m_online.switches.skyCheck;
    if (skyOn) {
        const float used = drawSkyStrip(inner, innerSize.x);
        inner.y += used;
        innerSize.y -= used;
    }
    const std::vector<online::NearbyAircraft>* sky =
        skyOn && m_online.sky.aircraft ? &*m_online.sky.aircraft : nullptr;
    const bool skyHasAircraft =
        sky != nullptr && std::any_of(sky->begin(), sky->end(), [](const auto& plane) {
            return plane.position.has_value() && !plane.onGround;
        });
    if (m_aircraft.aircraft().empty() && !skyHasAircraft) {
        // Explain what's needed, and offer to set it up.
        const std::string_view text =
            m_status.adsbActive ? m_ui.tr(StringId::AdsbListening) : m_ui.tr(StringId::AdsbHint);
        const float measure = std::min(kMeasurePx, innerSize.x);
        const ImVec2 textSize = m_ui.textSize(TypeRole::Body, text, measure);
        ImVec2 at(inner.x + (innerSize.x - measure) * 0.5F, inner.y + innerSize.y * 0.35F);
        m_ui.drawText(drawList, TypeRole::Body, at, m_ui.color("text/secondary"), text, measure);
        at.y += textSize.y + m_ui.spacing("16");
        if (!m_status.adsbActive && m_status.isDevice) {
            if (m_ui.button("##tuneAdsb", at, m_ui.tr(StringId::TuneAdsb), ButtonKind::Primary)) {
                applyAdsbPreset();
            }
            at.y += m_ui.size("control") + m_ui.spacing("16");
        }
        // Listening and nothing heard: point at the sky check.
        if (m_status.adsbActive && !skyOn && m_services.online != nullptr) {
            m_ui.drawText(drawList, TypeRole::Body, at, m_ui.color("text/secondary"),
                          m_ui.tr(StringId::SkyOffHint), measure);
        }
        return;
    }
    const auto* routes = m_services.online != nullptr && m_online.switches.routes
                             ? &m_online.routes.byCallsign
                             : nullptr;
    online::TileService* tiles = m_settings.onlineMap ? m_services.tiles : nullptr;
    m_aircraftView.draw(m_ui, inner, innerSize, m_aircraft, unitSystemFromKey(m_settings.units),
                        sky, routes, tiles);
    if (m_aircraftView.takeCreditClick() && m_services.openUrl) {
        m_services.openUrl("https://www.openstreetmap.org/copyright");
    }
}

void MainWindow::applyAdsbPreset() {
    for (const auto& preset : m_services.presets) {
        if (preset.id == "adsb") {
            applyPreset(preset);
        }
    }
}

// The sky check (DECISIONS.md 2026-12-10): one row over the table and radar.
// Left, what adsb.lol sees and how much of it this station receives; right,
// when that was and "Check now". Errors carry the alert icon. While nothing
// is received and the stick isn't on ADS-B, "Tune to ADS-B" sits here too,
// since the empty-state button is replaced by the radar.
float MainWindow::drawSkyStrip(ImVec2 origin, float width) {
    ImDrawList& drawList = *ImGui::GetWindowDrawList();
    const float rowHeight = m_ui.size("control");
    const float gap = m_ui.spacing("8");
    const online::SkyState& sky = m_online.sky;
    const UnitSystem units = unitSystemFromKey(m_settings.units);
    // 100 NM: "185 km", "100 NM" or "115 mi", whole numbers.
    const std::string radiusText = std::format(
        "{:.0f} {}", sky.radiusNm * 1.852 / kmPerDistanceUnit(units), distanceUnit(units));

    std::string text;
    bool problem = false;
    if (!m_aircraft.station()) {
        text = m_ui.tr(StringId::SkyNeedStation);
    } else if (sky.aircraft) {
        size_t seen = 0;
        size_t received = 0;
        for (const online::NearbyAircraft& plane : *sky.aircraft) {
            if (plane.onGround) {
                continue;
            }
            ++seen;
            received += m_aircraft.aircraft().contains(plane.icao) ? 1U : 0U;
        }
        text = seen == 0 ? m_ui.trf(StringId::SkyNone, radiusText)
                         : m_ui.trf(StringId::SkySees, seen, radiusText, received);
    } else if (!sky.error.empty()) {
        text = m_ui.trf(StringId::SkyFailed, sky.error);
        problem = true;
    } else {
        text = m_ui.tr(StringId::SkyChecking);
    }

    // Right side first, so the text knows how much room it has.
    float right = origin.x + width;
    const bool canCheck = m_aircraft.station().has_value();
    if (canCheck) {
        const std::string_view checkLabel =
            m_ui.tr(sky.checking ? StringId::UpdatesChecking : StringId::UpdatesCheckNow);
        right -= m_ui.buttonWidth(checkLabel);
        if (m_ui.button("##skyCheck", ImVec2(right, origin.y), checkLabel, ButtonKind::Secondary,
                        Icon::None, !sky.checking)) {
            m_services.online->checkSkyNow();
        }
        right -= gap;
    }
    if (!m_status.adsbActive && m_status.isDevice && m_aircraft.aircraft().empty()) {
        const std::string_view tuneLabel = m_ui.tr(StringId::TuneAdsb);
        right -= m_ui.buttonWidth(tuneLabel);
        if (m_ui.button("##skyTuneAdsb", ImVec2(right, origin.y), tuneLabel, ButtonKind::Primary)) {
            applyAdsbPreset();
        }
        right -= gap;
    }
    if (sky.fetched) {
        const std::string age = m_ui.trf(StringId::SkyChecked, m_ui.ago(*sky.fetched));
        const float ageWidth = m_ui.textSize(TypeRole::MonoSmall, age).x;
        right -= ageWidth;
        m_ui.drawTextCentered(drawList, TypeRole::MonoSmall, right, origin.y, rowHeight,
                              m_ui.color("text/secondary"), age);
        right -= gap;
    }

    float x = origin.x;
    const ImU32 tone = m_ui.color(problem ? "warning" : "text/secondary");
    if (problem) {
        const float iconSize = m_ui.textSize(TypeRole::Body, "0").y;
        m_ui.icon(drawList, Icon::Alert, ImVec2(x + iconSize * 0.5F, origin.y + rowHeight * 0.5F),
                  iconSize, tone);
        x += iconSize + m_ui.spacing("4");
    }
    drawList.PushClipRect(ImVec2(x, origin.y), ImVec2(right, origin.y + rowHeight), true);
    m_ui.drawTextCentered(drawList, TypeRole::Body, x, origin.y, rowHeight, tone, text);
    drawList.PopClipRect();
    ImGui::SetCursorScreenPos(origin);
    ImGui::InvisibleButton("##skyText", ImVec2(std::max(1.0F, right - origin.x), rowHeight));
    UiKit::tooltip(m_ui.tr(StringId::TipSky));
    return rowHeight + m_ui.spacing("12");
}

// --- Status bar ---------------------------------------------------------------------

void MainWindow::drawStatusBar() {
    const float height = m_ui.size("statusBar");
    beginArea("##statusbar", height, m_ui.color("bg/surface"));
    ImDrawList& drawList = *ImGui::GetWindowDrawList();
    const ImVec2 origin = ImGui::GetWindowPos();
    const float width = ImGui::GetWindowWidth();
    const float pad = m_ui.spacing("16");
    const float labelGap = m_ui.spacing("4");
    const float pairGap = m_ui.spacing("16");
    const ImU32 label = m_ui.color("text/secondary");
    const ImU32 value = m_ui.color("text/primary");
    const TypeRole role = TypeRole::MonoSmall;

    drawList.AddRectFilled(origin, ImVec2(origin.x + width, origin.y + m_ui.border()),
                           m_ui.color("border/subtle"));

    // Left: product and version, then the source.
    float x = origin.x + pad;
    x += m_ui.drawTextCentered(drawList, role, x, origin.y, height, label,
                               m_ui.tr(StringId::StatusVersion)) +
         labelGap;
    x += m_ui.drawTextCentered(drawList, role, x, origin.y, height, value, m_services.versionText) +
         pairGap;
    // A newer version: a small pill after the version, in the accent, that
    // opens the download page. It says so in words, so the colour is never
    // the only signal (DESIGN.md §2).
    if (m_updates.available && !m_updates.latestVersion.empty()) {
        const std::string text = m_ui.trf(StringId::StatusUpdate, m_updates.latestVersion);
        const float padX = m_ui.spacing("8");
        const float inset = m_ui.spacing("4");
        const ImVec2 min(x, origin.y + inset);
        const ImVec2 size(m_ui.textSize(role, text).x + 2.0F * padX, height - 2.0F * inset);
        ImGui::SetCursorScreenPos(min);
        if (ImGui::InvisibleButton("##updateChip", size)) {
            openDownloadPage();
        }
        const bool hovered = ImGui::IsItemHovered();
        if (hovered) {
            ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
        }
        UiKit::tooltip(m_ui.tr(StringId::TipStatusUpdate));
        const ImVec2 max(min.x + size.x, min.y + size.y);
        drawList.AddRectFilled(min, max, m_ui.color(hovered ? "bg/hover" : "accent/soft"),
                               m_ui.radius("pill"));
        drawList.AddRect(min, max, m_ui.color("accent"), m_ui.radius("pill"), m_ui.border());
        m_ui.drawTextCentered(drawList, role, x + padX, origin.y, height, m_ui.color("accent"),
                              text);
        x += size.x + pairGap;
    }
    if (m_status.state == ReceiverState::Running) {
        if (!m_status.isDevice) {
            x += m_ui.drawTextCentered(drawList, role, x, origin.y, height, label,
                                       m_ui.tr(StringId::StatusReplaying)) +
                 labelGap;
        }
        const std::string source =
            m_status.source.name + " · " + formatSampleRate(m_status.source.sampleRateSps);
        x += m_ui.drawTextCentered(drawList, role, x, origin.y, height, value, source) + pairGap;
        const uint64_t dropped = m_status.droppedBlocks + m_status.droppedRows;
        if (dropped > 0) {
            // Always an icon with the warning colour (DESIGN.md §2).
            const ImU32 warning = m_ui.color("warning");
            const float iconSize = m_ui.textSize(role, "0").y;
            m_ui.icon(drawList, Icon::Alert, ImVec2(x + iconSize * 0.5F, origin.y + height * 0.5F),
                      iconSize, warning);
            x += iconSize + labelGap;
            x += m_ui.drawTextCentered(drawList, role, x, origin.y, height, warning,
                                       m_ui.trf(StringId::StatusDropped, dropped)) +
                 pairGap;
        }
    } else {
        x += m_ui.drawTextCentered(drawList, role, x, origin.y, height, label,
                                   m_ui.tr(StringId::StatusNoReceiver)) +
             pairGap;
    }
    const float leftEnd = x;

    // Right: UTC first (everything in Zarescope runs on UTC), then local time.
    const auto now = std::chrono::system_clock::now();
    const std::string utc = formatClock(now, ClockZone::Utc);
    const std::string local = formatClock(now, ClockZone::Local);
    const std::array<std::pair<std::string_view, std::string_view>, 2> pairs{{
        {m_ui.tr(StringId::StatusUtc), utc},
        {m_ui.tr(StringId::StatusLocal), local},
    }};
    float total = pad - pairGap;
    for (const auto& [name, text] : pairs) {
        total += m_ui.textSize(role, name).x + labelGap + m_ui.textSize(role, text).x + pairGap;
    }
    x = origin.x + width - total;
    const float clocksStart = x;
    for (const auto& [name, text] : pairs) {
        x += m_ui.drawTextCentered(drawList, role, x, origin.y, height, label, name) + labelGap;
        x += m_ui.drawTextCentered(drawList, role, x, origin.y, height, value, text) + pairGap;
    }

    // Space weather, left of the clocks, as one more label/value pair:
    // "Space weather  R0 S0 G0 · Kp 2.0". When disturbed, the alert icon
    // leads the values and both turn warning (never the colour alone).
    // Left out when it would run into the left side.
    if (m_online.switches.spaceWeather && m_online.spaceWeather.weather) {
        const online::SpaceWeather& weather = *m_online.spaceWeather.weather;
        const bool disturbed = online::spaceWeatherDisturbed(weather);
        const std::string values = std::format("R{} S{} G{} · Kp {:.1f}", weather.radioBlackout,
                                               weather.radiation, weather.geomagnetic, weather.kp);
        const std::string_view name = m_ui.tr(StringId::StatusSpaceWeather);
        const float iconSize = m_ui.textSize(role, "0").y;
        const float pairWidth = m_ui.textSize(role, name).x + labelGap +
                                (disturbed ? iconSize + labelGap : 0.0F) +
                                m_ui.textSize(role, values).x;
        float sx = clocksStart - pairGap - pairWidth;
        if (sx >= leftEnd) {
            const float start = sx;
            sx +=
                m_ui.drawTextCentered(drawList, role, sx, origin.y, height, label, name) + labelGap;
            const ImU32 tone = disturbed ? m_ui.color("warning") : value;
            if (disturbed) {
                m_ui.icon(drawList, Icon::Alert,
                          ImVec2(sx + iconSize * 0.5F, origin.y + height * 0.5F), iconSize, tone);
                sx += iconSize + labelGap;
            }
            m_ui.drawTextCentered(drawList, role, sx, origin.y, height, tone, values);
            ImGui::SetCursorScreenPos(ImVec2(start, origin.y));
            ImGui::InvisibleButton("##spaceWeather", ImVec2(pairWidth, height));
            if (ImGui::IsItemHovered()) {
                UiKit::tooltip(m_ui.trf(StringId::TipSpaceWeather,
                                        m_online.spaceWeather.fetched
                                            ? m_ui.ago(*m_online.spaceWeather.fetched)
                                            : std::string("—")));
            }
        }
    }
    ImGui::EndChild();
}

// --- Popovers -----------------------------------------------------------------------

void MainWindow::openRecording() {
    if (!m_services.chooseRecording) {
        return;
    }
    if (auto path = m_services.chooseRecording()) {
        m_spectrum.clear();
        m_services.receiver->openFile(*path);
    }
}

void MainWindow::drawDevicePopup() {
    device::Receiver& receiver = *m_services.receiver;
    if (m_openDevices) {
        ImGui::OpenPopup("##devices");
        m_openDevices = false;
        m_confirmBiasTee = false;
        if (m_status.state != ReceiverState::Running) {
            receiver.scanDevices();
        }
    }
    ImGui::SetNextWindowPos(m_deviceAnchor, ImGuiCond_Always, ImVec2(1.0F, 0.0F));
    limitPopoverHeight(m_deviceAnchor.y);
    ImGui::SetNextWindowSize(ImVec2(kPopoverWidth + 2.0F * m_ui.spacing("16"), 0.0F));
    if (!ImGui::BeginPopup("##devices")) {
        return;
    }
    auto heading = [&](std::string_view text) {
        ImGui::PushFont(m_ui.face(TypeRole::Heading).font, m_ui.face(TypeRole::Heading).sizePx);
        ImGui::TextUnformatted(text.data(), text.data() + text.size());
        ImGui::PopFont();
    };
    auto secondary = [&](const std::string& text) {
        ImGui::PushStyleColor(ImGuiCol_Text, m_ui.colorVec("text/secondary"));
        ImGui::TextWrapped("%s", text.c_str());
        ImGui::PopStyleColor();
    };
    const float iconIndent = kIconPx + m_ui.spacing("8");

    const bool running = m_status.state == ReceiverState::Running;
    if (running && m_status.isDevice) {
        heading(m_status.source.name);
        std::string tuner = cstr(m_ui.tr(StringId::TunerLabel)) + ": " +
                            cstr(device::tunerName(m_status.identity.tuner));
        if (!m_status.device.serial.empty()) {
            tuner += " · " + m_ui.trf(StringId::SerialNumber, m_status.device.serial);
        }
        secondary(tuner);

        // The identity verdict, with an icon in its status colour.
        const auto verdict = m_status.identity.verdict;
        Status status = Status::Neutral;
        std::string verdictText = cstr(m_ui.tr(StringId::IdentityUnverifiable));
        if (verdict == device::IdentityVerdict::Consistent) {
            status = Status::Success;
            verdictText = cstr(m_ui.tr(StringId::IdentityConsistent));
        } else if (verdict == device::IdentityVerdict::Mismatch) {
            status = Status::Error;
            verdictText = m_ui.trf(StringId::IdentityMismatch,
                                   cstr(device::modelName(m_status.identity.claimed)));
        }
        const ImVec2 iconPos = ImGui::GetCursorScreenPos();
        m_ui.icon(*ImGui::GetWindowDrawList(),
                  status == Status::Success ? Icon::Check : Icon::Alert,
                  ImVec2(iconPos.x + kIconPx * 0.5F, iconPos.y + ImGui::GetTextLineHeight() * 0.5F),
                  kIconPx, m_ui.color(UiKit::statusToken(status)));
        ImGui::Indent(iconIndent);
        ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + kPopoverWidth - iconIndent);
        ImGui::TextUnformatted(verdictText.c_str());
        ImGui::PopTextWrapPos();
        ImGui::Unindent(iconIndent);
        ImGui::Separator();

        // Sample rate.
        const uint32_t rate = m_status.deviceSettings.sampleRateSps;
        ImGui::TextUnformatted(cstr(m_ui.tr(StringId::SampleRateLabel)).c_str());
        ImGui::SetNextItemWidth(kPopoverWidth);
        if (ImGui::BeginCombo("##rate", formatSampleRate(rate).c_str())) {
            for (uint32_t option : device::kSampleRates) {
                if (ImGui::Selectable(formatSampleRate(option).c_str(), option == rate)) {
                    receiver.setSampleRate(option);
                }
            }
            ImGui::EndCombo();
        }
        // Frequency correction.
        ImGui::TextUnformatted(cstr(m_ui.tr(StringId::PpmLabel)).c_str());
        int ppm = m_status.deviceSettings.ppm;
        ImGui::SetNextItemWidth(kPopoverWidth);
        if (ImGui::InputInt("##ppm", &ppm, 1, 10)) {
            m_settings.ppm = std::clamp(ppm, -200, 200);
            receiver.setPpm(m_settings.ppm);
            if (m_services.automation != nullptr) {
                m_services.automation->setPpm(m_settings.ppm);
            }
        }
        // The antenna connected now (the antenna profile).
        if (!m_services.antennaTypes.empty()) {
            ImGui::Separator();
            m_antennaPanel.drawPicker(m_ui, kPopoverWidth, m_services.antennaTypes,
                                      m_settings.antennas);
            ImGui::Separator();
        }
        // Bias-tee: off unless the user turns it on, after a warning, and
        // refused outright while the antenna connected shorts DC.
        const bool biasTeeAllowed = device::biasTeeAllowed(m_settings.antennas);
        bool biasTee = m_status.biasTee;
        ImGui::BeginDisabled(!biasTeeAllowed && !m_status.biasTee);
        if (ImGui::Checkbox(cstr(m_ui.tr(StringId::BiasTeeLabel)).c_str(), &biasTee)) {
            if (biasTee) {
                m_confirmBiasTee = true;
            } else {
                receiver.setBiasTee(false);
            }
        }
        ImGui::EndDisabled();
        if (!biasTeeAllowed) {
            m_confirmBiasTee = false;
            secondary(
                m_ui.trf(StringId::BiasTeeRefused, m_settings.antennas.connectedAntenna()->name));
        }
        if (m_confirmBiasTee && !m_status.biasTee) {
            ImGui::PushStyleColor(ImGuiCol_ChildBg, m_ui.colorVec("warning/soft"));
            ImGui::PushStyleColor(ImGuiCol_Border, m_ui.colorVec("warning"));
            ImGui::PushStyleVar(ImGuiStyleVar_ChildRounding, m_ui.radius("md"));
            ImGui::BeginChild("##biasWarning", ImVec2(kPopoverWidth, 0.0F),
                              ImGuiChildFlags_Borders | ImGuiChildFlags_AutoResizeY |
                                  ImGuiChildFlags_AlwaysUseWindowPadding);
            ImGui::TextWrapped("%s", cstr(m_ui.tr(StringId::BiasTeeWarning)).c_str());
            if (ImGui::Button(cstr(m_ui.tr(StringId::BiasTeeTurnOn)).c_str())) {
                receiver.setBiasTee(true);
                m_confirmBiasTee = false;
            }
            ImGui::SameLine();
            if (ImGui::Button(cstr(m_ui.tr(StringId::Cancel)).c_str())) {
                m_confirmBiasTee = false;
            }
            ImGui::EndChild();
            ImGui::PopStyleVar();
            ImGui::PopStyleColor(2);
        }
        ImGui::Separator();
        if (ImGui::Button(cstr(m_ui.tr(StringId::CloseReceiver)).c_str())) {
            m_spectrum.clear();
            receiver.close();
            ImGui::CloseCurrentPopup();
        }
    } else if (running) {
        heading(m_status.source.name);
        secondary(m_ui.trf(StringId::RecordingFromFile,
                           formatFrequency(m_status.source.centerFrequencyHz),
                           formatSampleRate(m_status.source.sampleRateSps)));
        ImGui::Separator();
        if (ImGui::Button(cstr(m_ui.tr(StringId::CloseRecording)).c_str())) {
            m_spectrum.clear();
            receiver.close();
            ImGui::CloseCurrentPopup();
        }
    } else {
        heading(m_ui.tr(StringId::ReceiversTitle));
        const auto devices = receiver.devices();
        if (receiver.scanning()) {
            secondary(cstr(m_ui.tr(StringId::Searching)));
        } else if (devices.empty()) {
            secondary(cstr(m_ui.tr(StringId::NoReceiverFound)));
            if (ImGui::Button(cstr(m_ui.tr(StringId::SearchAgain)).c_str())) {
                receiver.scanDevices();
            }
        } else {
            for (const auto& entry : devices) {
                ImGui::PushID(static_cast<int>(entry.index));
                const std::string name = entry.product.empty() ? entry.name : entry.product;
                ImGui::AlignTextToFramePadding();
                ImGui::TextUnformatted(name.c_str());
                if (!entry.serial.empty()) {
                    ImGui::SameLine();
                    ImGui::TextDisabled("%s",
                                        m_ui.trf(StringId::SerialNumber, entry.serial).c_str());
                }
                const std::string open = cstr(m_ui.tr(StringId::Open));
                ImGui::SameLine(ImGui::GetCursorPosX() + kPopoverWidth -
                                ImGui::CalcTextSize(open.c_str()).x -
                                2.0F * ImGui::GetStyle().FramePadding.x);
                if (ImGui::Button(open.c_str())) {
                    openDevice(entry.index);
                    ImGui::CloseCurrentPopup();
                }
                ImGui::PopID();
            }
        }
        ImGui::Separator();
        if (ImGui::Button(cstr(m_ui.tr(StringId::OpenRecording)).c_str())) {
            ImGui::CloseCurrentPopup();
            openRecording();
        }
    }
    // Without a stick open, the antenna can still be said (for the next pass).
    if (!(running && m_status.isDevice) && !m_services.antennaTypes.empty()) {
        ImGui::Separator();
        m_antennaPanel.drawPicker(m_ui, kPopoverWidth, m_services.antennaTypes,
                                  m_settings.antennas);
    }
    ImGui::EndPopup();
}

void MainWindow::drawGainPopup() {
    if (m_openGain) {
        ImGui::OpenPopup("##gain");
        m_openGain = false;
    }
    ImGui::SetNextWindowPos(m_gainAnchor, ImGuiCond_Always);
    limitPopoverHeight(m_gainAnchor.y);
    if (!ImGui::BeginPopup("##gain")) {
        return;
    }
    device::Receiver& receiver = *m_services.receiver;
    const auto& gains = m_status.gainsTenthsDb;
    const auto& current = m_status.deviceSettings.gainTenthsDb;
    bool automatic = !current.has_value();
    if (ImGui::Checkbox(cstr(m_ui.tr(StringId::GainAutomaticTuner)).c_str(), &automatic)) {
        // Leaving automatic starts from the middle of the tuner's range.
        receiver.setGain(automatic || gains.empty() ? std::nullopt
                                                    : std::optional<int>(gains[gains.size() / 2]));
    }
    if (!automatic && !gains.empty()) {
        // The slider moves over the tuner's own gain steps.
        int index = 0;
        for (size_t i = 0; i < gains.size(); ++i) {
            if (current && gains[i] <= *current) {
                index = static_cast<int>(i);
            }
        }
        ImGui::SetNextItemWidth(kPopoverWidth * 0.75F);
        const std::string label = formatGain(gains[static_cast<size_t>(index)]);
        if (ImGui::SliderInt("##gainSlider", &index, 0, static_cast<int>(gains.size()) - 1,
                             label.c_str())) {
            receiver.setGain(gains[static_cast<size_t>(index)]);
        }
    }
    drawClippingReadout(kPopoverWidth * 0.75F);
    ImGui::EndPopup();
}

// The converter's clipping under the gain controls: a live number to watch
// while moving the slider. When it's too high, the row becomes a warning box
// (DESIGN.md: warning always with its icon and soft background) that says
// what to do.
void MainWindow::drawClippingReadout(float width) {
    ImGui::Spacing();
    ImDrawList& drawList = *ImGui::GetWindowDrawList();
    const bool overloaded = m_status.overloaded;
    const ImVec2 origin = ImGui::GetCursorScreenPos();
    const float pad = overloaded ? m_ui.spacing("12") : 0.0F;
    const float rowHeight = m_ui.size("controlCompact");
    // With automatic gain on there is no slider yet: the hint says so.
    const std::string_view hint =
        m_ui.tr(m_status.deviceSettings.gainTenthsDb ? StringId::GainOverloadHint
                                                     : StringId::GainOverloadHintAuto);
    const float hintWidth = width - 2.0F * pad;
    const float hintHeight =
        overloaded ? m_ui.textSize(TypeRole::Body, hint, hintWidth).y + m_ui.spacing("8") : 0.0F;
    const ImVec2 max(origin.x + width, origin.y + rowHeight + hintHeight + 2.0F * pad);

    const ImU32 warning = m_ui.color(UiKit::statusToken(Status::Warning));
    if (overloaded) {
        drawList.AddRectFilled(origin, max, m_ui.color(UiKit::statusSoftToken(Status::Warning)),
                               m_ui.radius("md"));
        drawList.AddRect(origin, max, warning, m_ui.radius("md"), m_ui.border());
    }
    const float rowTop = origin.y + pad;
    float x = origin.x + pad;
    if (overloaded) {
        m_ui.icon(drawList, Icon::Alert, ImVec2(x + kIconPx * 0.5F, rowTop + rowHeight * 0.5F),
                  kIconPx, warning);
        x += kIconPx + m_ui.spacing("8");
    }
    m_ui.drawTextCentered(drawList, TypeRole::Label, x, rowTop, rowHeight,
                          overloaded ? warning : m_ui.color("text/secondary"),
                          m_ui.tr(StringId::GainClipped));
    const std::string value = formatPercentOfSamples(m_status.clippedFraction);
    const float valueWidth = m_ui.textSize(TypeRole::MonoData, value).x;
    m_ui.drawTextCentered(drawList, TypeRole::MonoData, max.x - pad - valueWidth, rowTop, rowHeight,
                          overloaded ? warning : m_ui.color("text/primary"), value);
    if (overloaded) {
        m_ui.drawText(drawList, TypeRole::Body,
                      ImVec2(origin.x + pad, rowTop + rowHeight + m_ui.spacing("8") * 0.5F),
                      m_ui.color("text/primary"), hint, hintWidth);
    }
    ImGui::Dummy(ImVec2(width, max.y - origin.y));
}

void MainWindow::drawFftPopup() {
    if (m_openFft) {
        ImGui::OpenPopup("##fftSettings");
        m_openFft = false;
    }
    ImGui::SetNextWindowPos(m_fftAnchor, ImGuiCond_Always, ImVec2(1.0F, 0.0F));
    limitPopoverHeight(m_fftAnchor.y);
    if (!ImGui::BeginPopup("##fftSettings")) {
        return;
    }
    device::Receiver& receiver = *m_services.receiver;
    const float width = kPopoverWidth * 0.75F;

    ImGui::TextUnformatted(cstr(m_ui.tr(StringId::FftSizeLabel)).c_str());
    ImGui::SetNextItemWidth(width);
    if (ImGui::BeginCombo("##fftSize", std::to_string(m_status.fftSize).c_str())) {
        for (size_t size : device::kFftSizes) {
            if (ImGui::Selectable(std::to_string(size).c_str(), size == m_status.fftSize)) {
                receiver.setFftSize(size);
            }
        }
        ImGui::EndCombo();
    }
    ImGui::TextUnformatted(cstr(m_ui.tr(StringId::SmoothingLabel)).c_str());
    ImGui::SetNextItemWidth(width);
    // Shown as "how much smoothing": 0 % = raw rows, 95 % = very calm.
    float smoothing = (1.0F - m_traceSmoothing) * 100.0F;
    if (ImGui::SliderFloat("##smoothing", &smoothing, 0.0F, 95.0F, "%.0f %%")) {
        m_traceSmoothing = 1.0F - smoothing / 100.0F;
        receiver.setTraceSmoothing(m_traceSmoothing);
    }
    ImGui::TextUnformatted(cstr(m_ui.tr(StringId::WaterfallFloorLabel)).c_str());
    ImGui::SetNextItemWidth(width);
    ImGui::SliderFloat("##floor", &m_spectrum.floorDb, -160.0F, m_spectrum.ceilingDb - 10.0F,
                       "%.0f dBFS");
    ImGui::TextUnformatted(cstr(m_ui.tr(StringId::WaterfallCeilingLabel)).c_str());
    ImGui::SetNextItemWidth(width);
    ImGui::SliderFloat("##ceiling", &m_spectrum.ceilingDb, m_spectrum.floorDb + 10.0F, 0.0F,
                       "%.0f dBFS");
    if (ImGui::Button(cstr(m_ui.tr(StringId::FitToSignal)).c_str())) {
        m_spectrum.fitRange();
    }
    ImGui::EndPopup();
}

void MainWindow::drawAudioPopup() {
    if (m_openAudio) {
        ImGui::OpenPopup("##audio");
        m_openAudio = false;
    }
    ImGui::SetNextWindowPos(m_audioAnchor, ImGuiCond_Always);
    limitPopoverHeight(m_audioAnchor.y);
    if (!ImGui::BeginPopup("##audio")) {
        return;
    }
    const float width = kPopoverWidth * 0.75F;
    if (!m_status.audioError.empty()) {
        ImGui::PushStyleColor(ImGuiCol_Text, m_ui.colorVec("error"));
        ImGui::TextWrapped("%s", m_ui.trf(StringId::NoSoundOutput, m_status.audioError).c_str());
        ImGui::PopStyleColor();
    }
    ImGui::TextUnformatted(cstr(m_ui.tr(StringId::VolumeLabel)).c_str());
    ImGui::SetNextItemWidth(width);
    float volume = m_demod.volume * 100.0F;
    if (ImGui::SliderFloat("##volume", &volume, 0.0F, 100.0F, "%.0f %%")) {
        m_demod.volume = volume / 100.0F;
    }

    // Squelch, with the channel's live level next to it so the threshold
    // can be set just above the noise.
    ImGui::TextUnformatted(cstr(m_ui.tr(StringId::SquelchLabel)).c_str());
    ImGui::SetNextItemWidth(width);
    constexpr float kSquelchOff = -100.0F;
    float squelch = std::max(m_demod.squelchDb, kSquelchOff);
    const std::string squelchText = squelch <= kSquelchOff
                                        ? cstr(m_ui.tr(StringId::SquelchOffValue))
                                        : formatSigned(squelch, 0) + " dBFS";
    if (ImGui::SliderFloat("##squelch", &squelch, kSquelchOff, 0.0F, squelchText.c_str())) {
        m_demod.squelchDb = squelch <= kSquelchOff ? -200.0F : squelch;
    }
    if (m_demod.mode != dsp::DemodMode::Off) {
        const Status status = m_status.squelchOpen ? Status::Live : Status::Neutral;
        ImGui::PushStyleColor(ImGuiCol_Text, m_ui.colorVec(UiKit::statusToken(status)));
        ImGui::TextUnformatted(
            m_ui.trf(StringId::SignalLevel, formatSigned(m_status.channelPowerDb, 1) + " dBFS")
                .c_str());
        ImGui::PopStyleColor();

        ImGui::TextUnformatted(cstr(m_ui.tr(StringId::BandwidthLabel)).c_str());
        ImGui::SetNextItemWidth(width);
        float kHz = static_cast<float>(m_demod.bandwidthHz / 1000.0);
        if (ImGui::SliderFloat(
                "##bandwidth", &kHz, static_cast<float>(dsp::minBandwidthHz(m_demod.mode) / 1000.0),
                static_cast<float>(dsp::maxBandwidthHz(m_demod.mode) / 1000.0), "%.1f kHz")) {
            m_demod.bandwidthHz = static_cast<double>(kHz) * 1000.0;
        }
    }
    if (m_demod.mode == dsp::DemodMode::Wfm) {
        ImGui::TextUnformatted(cstr(m_ui.tr(StringId::DeemphasisLabel)).c_str());
        if (ImGui::RadioButton(cstr(m_ui.tr(StringId::Deemphasis50)).c_str(),
                               m_demod.deemphasisUs == 50.0)) {
            m_demod.deemphasisUs = 50.0;
        }
        if (ImGui::RadioButton(cstr(m_ui.tr(StringId::Deemphasis75)).c_str(),
                               m_demod.deemphasisUs == 75.0)) {
            m_demod.deemphasisUs = 75.0;
        }
    }
    ImGui::EndPopup();
}

void MainWindow::drawPresetsPopup() {
    if (m_openPresets) {
        ImGui::OpenPopup("##presetList");
        m_openPresets = false;
    }
    ImGui::SetNextWindowPos(m_presetsAnchor, ImGuiCond_Always);
    limitPopoverHeight(m_presetsAnchor.y);
    if (!ImGui::BeginPopup("##presetList")) {
        return;
    }
    for (const device::Preset& preset : m_services.presets) {
        const auto name = presetName(preset.id);
        const std::string label = name ? cstr(m_ui.tr(*name)) : preset.id;
        ImGui::PushID(preset.id.c_str());
        if (ImGui::Selectable(label.c_str(), false, ImGuiSelectableFlags_None,
                              ImVec2(kPopoverWidth * 0.6F, 0.0F))) {
            applyPreset(preset);
        }
        ImGui::SameLine();
        ImGui::PushFont(m_ui.face(TypeRole::MonoData).font, m_ui.face(TypeRole::MonoData).sizePx);
        ImGui::TextDisabled("%s", formatFrequency(preset.frequencyHz).c_str());
        ImGui::PopFont();
        ImGui::PopID();
    }
    ImGui::EndPopup();
}

void MainWindow::drawSettingsPopup(ShellState& state) {
    if (m_openSettings) {
        ImGui::OpenPopup("##settings");
        m_openSettings = false;
    }
    ImGui::SetNextWindowPos(m_settingsAnchor, ImGuiCond_Always, ImVec2(1.0F, 0.0F));
    limitPopoverHeight(m_settingsAnchor.y);
    if (!ImGui::BeginPopup("##settings")) {
        return;
    }
    ImGui::TextUnformatted(cstr(m_ui.tr(StringId::ThemeLabel)).c_str());
    if (ImGui::RadioButton(cstr(m_ui.tr(StringId::ThemeDark)).c_str(),
                           state.variant == theme::ThemeVariant::Dark)) {
        state.variant = theme::ThemeVariant::Dark;
    }
    ImGui::SameLine();
    if (ImGui::RadioButton(cstr(m_ui.tr(StringId::ThemeLight)).c_str(),
                           state.variant == theme::ThemeVariant::Light)) {
        state.variant = theme::ThemeVariant::Light;
    }
    // Text size: the whole interface scales, not only the letters.
    ImGui::TextUnformatted(cstr(m_ui.tr(StringId::TextSizeLabel)).c_str());
    {
        constexpr std::array<const char*, 3> kSizes{"standard", "large", "larger"};
        const std::array<StringId, 3> labels{StringId::TextSizeStandard, StringId::TextSizeLarge,
                                             StringId::TextSizeLarger};
        for (size_t i = 0; i < kSizes.size(); ++i) {
            if (i > 0) {
                ImGui::SameLine();
            }
            if (ImGui::RadioButton(cstr(m_ui.tr(labels[i])).c_str(), state.textSize == kSizes[i])) {
                state.textSize = kSizes[i];
            }
        }
    }
    // Units: how altitudes, speeds and distances are shown. The line under
    // the choice spells out what the selected one means.
    ImGui::TextUnformatted(cstr(m_ui.tr(StringId::UnitsLabel)).c_str());
    {
        const UnitSystem units = unitSystemFromKey(m_settings.units);
        constexpr std::array kSystems{UnitSystem::Metric, UnitSystem::Aviation,
                                      UnitSystem::Imperial};
        const std::array<StringId, 3> labels{StringId::UnitsMetric, StringId::UnitsAviation,
                                             StringId::UnitsImperial};
        for (size_t i = 0; i < kSystems.size(); ++i) {
            if (i > 0) {
                ImGui::SameLine();
            }
            if (ImGui::RadioButton(cstr(m_ui.tr(labels[i])).c_str(), units == kSystems[i])) {
                m_settings.units = unitSystemKey(kSystems[i]);
            }
        }
    }
    ImGui::PushStyleColor(ImGuiCol_Text, m_ui.colorVec("text/secondary"));
    ImGui::TextUnformatted(unitSummary(unitSystemFromKey(m_settings.units)).c_str());
    ImGui::PopStyleColor();
    ImGui::Separator();
    // Language names are written in their own language, so each is
    // recognisable whatever the current one is.
    ImGui::TextUnformatted(cstr(m_ui.tr(StringId::StationLabel)).c_str());
    ImGui::SetNextItemWidth(kPopoverWidth * 0.5F);
    ImGui::InputDouble(cstr(m_ui.tr(StringId::LatitudeLabel)).c_str(), &m_stationLat, 0.0, 0.0,
                       "%.4f");
    ImGui::SetNextItemWidth(kPopoverWidth * 0.5F);
    ImGui::InputDouble(cstr(m_ui.tr(StringId::LongitudeLabel)).c_str(), &m_stationLon, 0.0, 0.0,
                       "%.4f");
    // The altitude is kept in metres and edited in the chosen unit; it is
    // only written back when the field changes, so switching units never
    // rounds a stored value.
    {
        const UnitSystem heightUnits = unitSystemFromKey(m_settings.units);
        const double perUnit = metresPerHeightUnit(heightUnits);
        double shown = std::round(m_stationAlt / perUnit);
        const std::string label = m_ui.trf(StringId::AltitudeLabel, heightUnit(heightUnits));
        ImGui::SetNextItemWidth(kPopoverWidth * 0.5F);
        if (ImGui::InputDouble(cstr(label).c_str(), &shown, 0.0, 0.0, "%.0f")) {
            m_stationAlt = shown * perUnit;
        }
    }
    m_stationLat = std::clamp(m_stationLat, -90.0, 90.0);
    m_stationLon = std::clamp(m_stationLon, -180.0, 180.0);
    m_stationAlt = std::clamp(m_stationAlt, -500.0, 9000.0);
    if (ImGui::Button(cstr(m_ui.tr(StringId::UseLocation)).c_str())) {
        applyStation();
        m_located.reset();
    }
    // Or ask the operating system where this Mac is.
    if (m_services.locate) {
        ImGui::SameLine();
        ImGui::BeginDisabled(m_locating);
        if (ImGui::Button(cstr(m_ui.tr(StringId::UseMyLocation)).c_str())) {
            m_locating = true;
            m_located.reset();
            m_services.locate([this](const MainWindowServices::LocateResult& result) {
                m_locating = false;
                m_located = result;
                if (result.error == MainWindowServices::LocateResult::Error::None) {
                    m_stationLat = result.latDeg;
                    m_stationLon = result.lonDeg;
                    if (result.altitudeM) {
                        m_stationAlt = std::clamp(*result.altitudeM, -500.0, 9000.0);
                    }
                    applyStation();
                }
            });
        }
        ImGui::EndDisabled();
        std::string status;
        bool problem = false;
        using LocateError = MainWindowServices::LocateResult::Error;
        if (m_locating) {
            status = m_ui.tr(StringId::Locating);
        } else if (m_located) {
            switch (m_located->error) {
            case LocateError::None: {
                const UnitSystem heightUnits = unitSystemFromKey(m_settings.units);
                const double accuracy =
                    std::max(1.0, m_located->accuracyM / metresPerHeightUnit(heightUnits));
                status = m_ui.trf(StringId::LocationFound,
                                  std::format("{:.0f} {}", accuracy, heightUnit(heightUnits)));
                break;
            }
            case LocateError::Denied: status = m_ui.tr(StringId::LocationDenied); break;
            case LocateError::Disabled: status = m_ui.tr(StringId::LocationDisabled); break;
            case LocateError::Failed:
                status = m_ui.trf(StringId::LocationFailed, m_located->detail);
                break;
            }
            problem = m_located->error != LocateError::None;
        }
        if (!status.empty()) {
            ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + kPopoverWidth);
            ImGui::PushStyleColor(ImGuiCol_Text,
                                  m_ui.colorVec(problem ? "warning" : "text/secondary"));
            ImGui::TextUnformatted(status.c_str());
            ImGui::PopStyleColor();
            ImGui::PopTextWrapPos();
        }
    }
    ImGui::TextUnformatted(cstr(m_ui.tr(StringId::MinElevationLabel)).c_str());
    ImGui::SetNextItemWidth(kPopoverWidth * 0.5F);
    if (ImGui::SliderFloat("##minElevation", &m_minElevation, 0.0F, 60.0F, "%.0f°") &&
        m_services.satellites != nullptr) {
        m_services.satellites->setMinElevation(m_minElevation);
    }
    if (m_services.automation != nullptr) {
        bool autoRecord = m_automation.enabled;
        if (ImGui::Checkbox(cstr(m_ui.tr(StringId::AutoRecordLabel)).c_str(), &autoRecord)) {
            m_services.automation->setEnabled(autoRecord);
        }
        if (ImGui::Checkbox(cstr(m_ui.tr(StringId::KeepRecordings)).c_str(),
                            &m_settings.keepBaseband)) {
            m_services.automation->setKeepBaseband(m_settings.keepBaseband);
        }
    }

    // The receiver: what a newly opened stick starts with.
    ImGui::Separator();
    ImGui::TextUnformatted(cstr(m_ui.tr(StringId::SettingsReceiver)).c_str());
    ImGui::TextDisabled("%s", cstr(m_ui.tr(StringId::DefaultRateLabel)).c_str());
    ImGui::SetNextItemWidth(kPopoverWidth * 0.5F);
    if (ImGui::BeginCombo("##defaultRate",
                          formatSampleRate(m_settings.defaultSampleRateSps).c_str())) {
        for (uint32_t option : device::kSampleRates) {
            if (ImGui::Selectable(formatSampleRate(option).c_str(),
                                  option == m_settings.defaultSampleRateSps)) {
                m_settings.defaultSampleRateSps = option;
            }
        }
        ImGui::EndCombo();
    }
    ImGui::SetNextItemWidth(kPopoverWidth * 0.5F);
    int ppm = m_settings.ppm;
    if (ImGui::InputInt(cstr(m_ui.tr(StringId::PpmLabel)).c_str(), &ppm, 1, 10)) {
        m_settings.ppm = std::clamp(ppm, -200, 200);
        if (m_status.isDevice && userMayControl()) {
            m_services.receiver->setPpm(m_settings.ppm);
        }
        if (m_services.automation != nullptr) {
            m_services.automation->setPpm(m_settings.ppm);
        }
    }

    // The antenna profile: how many, which is connected, and the panel.
    if (!m_services.antennaTypes.empty()) {
        ImGui::Separator();
        ImGui::TextUnformatted(cstr(m_ui.tr(StringId::AntennasTitle)).c_str());
        const device::AntennaProfile& profile = m_settings.antennas;
        ImGui::PushStyleColor(ImGuiCol_Text, m_ui.colorVec("text/secondary"));
        ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + kPopoverWidth);
        if (profile.empty()) {
            ImGui::TextUnformatted(cstr(m_ui.tr(StringId::AntennaSetUpHint)).c_str());
        } else {
            const device::Antenna* connected = profile.connectedAntenna();
            ImGui::TextUnformatted(m_ui.trf(StringId::AntennaCount, profile.antennas.size(),
                                            connected != nullptr
                                                ? connected->name
                                                : cstr(m_ui.tr(StringId::AntennaNotSaid)))
                                       .c_str());
        }
        ImGui::PopTextWrapPos();
        ImGui::PopStyleColor();
        if (ImGui::Button(
                cstr(m_ui.tr(profile.empty() ? StringId::AntennaSetUp : StringId::AntennaEditAll))
                    .c_str())) {
            m_antennaPanel.openEditor();
            ImGui::CloseCurrentPopup();
        }
    }

    // Where recordings, images, the TLE cache and the journal live.
    ImGui::Separator();
    ImGui::TextUnformatted(cstr(m_ui.tr(StringId::DataFolderLabel)).c_str());
    ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + kPopoverWidth);
    ImGui::TextDisabled("%s", m_settings.dataFolder.empty()
                                  ? cstr(m_ui.tr(StringId::DataFolderDefault)).c_str()
                                  : m_settings.dataFolder.c_str());
    ImGui::PopTextWrapPos();
    if (ImGui::Button(cstr(m_ui.tr(StringId::Choose)).c_str()) && m_services.chooseFolder) {
        if (auto folder = m_services.chooseFolder()) {
            m_settings.dataFolder = folder->string();
        }
    }
    if (!m_settings.dataFolder.empty()) {
        ImGui::SameLine();
        if (ImGui::Button(cstr(m_ui.tr(StringId::UseDefault)).c_str())) {
            m_settings.dataFolder.clear();
        }
    }
    // Changed since start-up: it applies next time.
    if (m_settings.dataFolder != m_services.settings.dataFolder) {
        ImGui::TextDisabled("%s", cstr(m_ui.tr(StringId::RestartNote)).c_str());
    }

    ImGui::Separator();
    ImGui::TextUnformatted(cstr(m_ui.tr(StringId::LanguageLabel)).c_str());
    if (ImGui::RadioButton("English", state.language == Language::English)) {
        state.language = Language::English;
    }
    ImGui::SameLine();
    if (ImGui::RadioButton("Română", state.language == Language::Romanian)) {
        state.language = Language::Romanian;
    }
    if (m_services.online != nullptr) {
        ImGui::Separator();
        drawOnlineSettings();
    }
    if (m_services.updates != nullptr) {
        ImGui::Separator();
        drawUpdateSettings();
    }
    ImGui::EndPopup();
}

// Settings › Online services: one checkbox per service and, under each, one
// secondary sentence saying what it sends and whose data it is (the same
// pattern as Updates below). Space weather and the catalog check send
// nothing about the user and start on; the sky check sends the rounded
// station and starts off.
void MainWindow::drawOnlineSettings() {
    auto secondaryText = [&](std::string_view text) {
        ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + kPopoverWidth);
        ImGui::PushStyleColor(ImGuiCol_Text, m_ui.colorVec("text/secondary"));
        ImGui::TextUnformatted(text.data(), text.data() + text.size());
        ImGui::PopStyleColor();
        ImGui::PopTextWrapPos();
    };
    ImGui::TextUnformatted(cstr(m_ui.tr(StringId::OnlineLabel)).c_str());
    ImGui::Checkbox(cstr(m_ui.tr(StringId::OnlineSpaceWeather)).c_str(),
                    &m_settings.onlineSpaceWeather);
    secondaryText(m_ui.tr(StringId::OnlineSpaceWeatherNote));
    ImGui::Checkbox(cstr(m_ui.tr(StringId::OnlineCatalog)).c_str(), &m_settings.onlineCatalogCheck);
    secondaryText(m_ui.tr(StringId::OnlineCatalogNote));
    ImGui::Checkbox(cstr(m_ui.tr(StringId::OnlineSky)).c_str(), &m_settings.onlineSkyCheck);
    secondaryText(m_ui.tr(StringId::OnlineSkyNote));
    ImGui::Checkbox(cstr(m_ui.tr(StringId::OnlineRoutes)).c_str(), &m_settings.onlineRoutes);
    secondaryText(m_ui.tr(StringId::OnlineRoutesNote));
    ImGui::Checkbox(cstr(m_ui.tr(StringId::OnlineMap)).c_str(), &m_settings.onlineMap);
    secondaryText(m_ui.tr(StringId::OnlineMapNote));
}

// Settings › Updates: the daily check (off by default), what it sends, a
// check on demand, and the state: checking, a newer version with its
// download button, or when the last check got through.
void MainWindow::drawUpdateSettings() {
    app::UpdateChecker& updates = *m_services.updates;
    auto secondaryText = [&](std::string_view text, std::string_view token = "text/secondary") {
        ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + kPopoverWidth);
        ImGui::PushStyleColor(ImGuiCol_Text, m_ui.colorVec(token));
        ImGui::TextUnformatted(text.data(), text.data() + text.size());
        ImGui::PopStyleColor();
        ImGui::PopTextWrapPos();
    };
    ImGui::TextUnformatted(cstr(m_ui.tr(StringId::UpdatesLabel)).c_str());
    if (ImGui::Checkbox(cstr(m_ui.tr(StringId::UpdatesAutomatic)).c_str(),
                        &m_settings.checkUpdates)) {
        updates.setAutomatic(m_settings.checkUpdates);
    }
    secondaryText(m_ui.tr(StringId::UpdatesPrivacy));

    // The state first, then what can be done about it.
    if (m_updates.available) {
        secondaryText(
            m_ui.trf(StringId::UpdatesAvailable, m_updates.latestVersion, m_services.about.version),
            "accent");
    } else if (!m_updates.checking) {
        secondaryText(m_updates.lastChecked ? m_ui.trf(StringId::UpdatesLastChecked,
                                                       formatLocalDateTime(*m_updates.lastChecked))
                                            : std::string(m_ui.tr(StringId::UpdatesNeverChecked)));
    }
    if (m_updates.available) {
        if (ImGui::Button(cstr(m_ui.tr(StringId::UpdatesDownload)).c_str())) {
            openDownloadPage();
        }
        ImGui::SameLine();
    }
    ImGui::BeginDisabled(m_updates.checking);
    const std::string checkLabel =
        cstr(m_ui.tr(m_updates.checking ? StringId::UpdatesChecking : StringId::UpdatesCheckNow)) +
        "##checkUpdates";
    if (ImGui::Button(checkLabel.c_str())) {
        updates.checkNow();
    }
    ImGui::EndDisabled();
}

}  // namespace zarescope::ui
