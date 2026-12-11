// SPDX-License-Identifier: GPL-3.0-or-later
//
// The main window (design/docs/DESIGN.md §6), as far as M1 goes:
//
//   ┌ top bar (64) ────────────────────────────────────────────────────────┐
//   │ logo  98.000 000 MHz  [Gain auto ⌄]    [RTL-SDR Blog V4] (LIVE) [● Record] [⚙]        │
//   ├ banner (44): recording / an error, only when there is one ────────────┤
//   │ Spectrum                                         FFT 4096 · 586 Hz/bin │
//   │ spectrum (210)                                                         │
//   │ waterfall                                                              │
//   │ frequency axis                                                         │
//   ├ status bar (28) ──────────────────────────────────────────────────────┤
//   │ Zarescope 0.2.0  RTL-SDR Blog V4 · 2.4 MS/s       UTC 14:32:05  Local │
//   └───────────────────────────────────────────────────────────────────────┘
//
// With no source open, the body shows the empty state with two actions:
// connect a receiver, or open a recording.
//
// MainWindow never touches the device, the DSP or the disk itself: it
// posts commands to the Receiver and draws what the Receiver produced.

#pragma once

#include "app/PassAutomation.h"
#include "app/Settings.h"
#include "app/UpdateCheck.h"
#include "decoders/adsb/AircraftStore.h"
#include "device/BandPlan.h"
#include "device/PresetGain.h"
#include "device/Presets.h"
#include "device/Receiver.h"
#include "dsp/AudioDemodulator.h"
#include "integrations/Rtl433Runner.h"
#include "online/OnlineService.h"
#include "online/TileService.h"
#include "sat/SatelliteService.h"
#include "store/Journal.h"
#include "ui/AboutView.h"
#include "ui/AircraftView.h"
#include "ui/AntennaPanel.h"
#include "ui/AppMenuModel.h"
#include "ui/DiscoveryView.h"
#include "ui/FrequencyDisplay.h"
#include "ui/Guide.h"
#include "ui/HelpView.h"
#include "ui/JournalView.h"
#include "ui/RdsView.h"
#include "ui/SatelliteView.h"
#include "ui/ScannerView.h"
#include "ui/SpectrumView.h"
#include "ui/Strings.h"
#include "ui/UiKit.h"

#include <filesystem>
#include <functional>
#include <map>
#include <optional>
#include <set>
#include <string>

namespace zarescope::ui {

// What the user can change from the shell. The app re-applies the theme
// when `variant` changes, and rescales the interface when `textSize` does.
struct ShellState {
    theme::ThemeVariant variant = theme::ThemeVariant::Dark;
    Language language = Language::English;
    // The Text size setting: "standard", "large" or "larger". The app draws
    // the whole interface at app::interfaceScale(textSize).
    std::string textSize = "standard";
};

// What the window needs from the app and the platform.
struct MainWindowServices {
    device::Receiver* receiver = nullptr;
    std::filesystem::path recordingsFolder;
    // Shows the system's "open file" dialog for a .cu8 recording.
    std::function<std::optional<std::filesystem::path>()> chooseRecording;
    std::string versionText;
    std::vector<device::Preset> presets;
    // The antenna types (resources/antenna_types.json) for the antenna
    // profile; empty if the file couldn't be read (the profile is then off).
    std::vector<device::AntennaType> antennaTypes;
    // What frequencies are used for, for the scanner (empty if unreadable).
    device::BandPlan bandPlan;
    // The scanner's channel lists (empty if unreadable).
    std::vector<device::ChannelList> channelLists;
    // The station's location, if given on the command line (Settings can
    // change it; saving it arrives with M6).
    std::optional<adsb::LatLon> station;
    double stationAltitudeM = 0.0;
    // Satellites: TLEs and passes (M4); and a system notification.
    sat::SatelliteService* satellites = nullptr;
    std::function<void(const std::string& title, const std::string& body)> notify;
    std::string initialTab;  // a tab's name ("spectrum", "scanner"…) or empty
    // A scanner range to start scanning as soon as a tunable source runs
    // (--scan), or empty.
    std::string initialScan;
    // A channel list to start watching as soon as a source runs (--watch),
    // or empty.
    std::string initialWatch;
    // The scanner's devices: rtl_433, fed by the receiver's tap (null in
    // tests); and a frequency to start listening on as soon as a source
    // runs (--devices: 433 or 868), or empty.
    integrations::Rtl433Runner* rtl433 = nullptr;
    std::string initialDevices;
    // An FM station to listen to as soon as a source runs (--listen), in
    // Hz, or 0.
    int64_t initialListenHz = 0;
    // Automatic pass recording (M5); null without a satellite catalog.
    app::PassAutomation* automation = nullptr;
    // Shows a file or folder in Finder.
    std::function<void(const std::filesystem::path&)> reveal;
    // Tells the OS the app works unattended: `waiting` while automatic
    // recording is on, `busy` while a pass is recorded or decoded.
    std::function<void(bool waiting, bool busy)> keepAwake;
    // Settings (M6): what was saved last time, and how to save changes
    // (returns at once; the store writes on its own thread).
    app::Settings settings;
    std::function<void(const app::Settings&)> saveSettings;
    // The journal (M6); null when it couldn't be created.
    store::JournalService* journal = nullptr;
    // The system's "save as" dialog for an export, and its folder picker.
    std::function<std::optional<std::filesystem::path>(const std::string& defaultName)>
        chooseExportFile;
    std::function<std::optional<std::filesystem::path>()> chooseFolder;
    // Where the data actually lives this run (the default or the setting).
    std::filesystem::path dataFolder;
    // Finds this computer's location (Settings › Use my current location).
    // `done` is called exactly once, on the UI thread.
    struct LocateResult {
        enum class Error { None, Denied, Disabled, Failed } error = Error::Failed;
        double latDeg = 0.0;
        double lonDeg = 0.0;
        std::optional<double> altitudeM;
        double accuracyM = 0.0;
        std::string detail;
    };
    std::function<void(std::function<void(const LocateResult&)> done)> locate;
    // The menu bar (platform::AppMenu): install the menus, set what is
    // enabled or checked each frame, and take the commands chosen.
    std::function<void(const std::vector<platform::MenuSpec>&)> installMenu;
    std::function<void(std::map<int, platform::MenuItemState>)> setMenuState;
    std::function<std::vector<int>()> takeMenuCommands;
    // Opens a web page; ends the app (as the window's close button does).
    std::function<void(const std::string&)> openUrl;
    std::function<void()> quit;
    // The user guide in each language (null if its file couldn't be read),
    // and what the About window shows.
    const Guide* guideEnglish = nullptr;
    const Guide* guideRomanian = nullptr;
    AboutInfo about;
    // The update check (Settings › Updates, Zarescope › Check for Updates…).
    app::UpdateChecker* updates = nullptr;
    // Space weather, the sky check and the catalog check (Settings › Online
    // services); null when the app runs without them.
    online::OnlineService* online = nullptr;
    // The map tiles under the radar (Settings › Online services); null
    // without them.
    online::TileService* tiles = nullptr;
    // False for a run whose automatic recording was switched on by a test
    // flag (--simulate-pass): that switch isn't saved.
    bool saveAutoRecord = true;
};

class MainWindow {
public:
    // Needs a live ImGui context (the spectrum view registers a texture).
    MainWindow(const theme::DesignTokens& tokens, const Typography& typography,
               MainWindowServices services);

    // Draws the whole window for one frame. Call between ImGui::NewFrame()
    // and ImGui::Render().
    void draw(ShellState& state);

    // True while something on screen changes by itself (live data, a
    // recording): the app then draws at the display's rate.
    [[nodiscard]] bool wantsContinuousFrames() const;

private:
    void pullData();
    void drawTopBar(ShellState& state);
    float drawBanner(float top);
    void drawBody();
    void drawEmptyState(ImVec2 origin, ImVec2 size);
    void drawSpectrumArea(ImVec2 origin, ImVec2 size);
    void drawAircraftArea(ImVec2 origin, ImVec2 size);
    void notifyUpcomingPasses();
    // The antenna profile: hands the connected antenna to the receiver and
    // the pass automation when it changes, and keeps bias-tee off on an
    // antenna that shorts DC.
    void syncAntenna();
    // The predicted passes, plus the one the automation will record next if
    // it isn't among them (a simulated pass).
    [[nodiscard]] std::vector<sat::PlannedPass> passesToWatch() const;
    // What to say about the connected antenna before a pass of `noradId`.
    [[nodiscard]] std::optional<AntennaNotice> antennaNotice(uint32_t noradId) const;
    // The pass within five minutes of AOS, or on now, that the antenna
    // doesn't suit; for the banner.
    [[nodiscard]] std::optional<std::pair<sat::PlannedPass, AntennaNotice>> antennaWarning() const;
    void updateAutomation();
    // Journal entries for what happened this frame (M6).
    void updateJournal();
    // Saves the settings when something changed this frame.
    void saveSettingsIfChanged(const ShellState& state);
    void drawJournalArea(ImVec2 origin, ImVec2 size);
    void drawDiscoveryArea(ImVec2 origin, ImVec2 size);
    void openDevice(uint32_t index);
    // The menu bar: rebuilt when the language changes, its state set and
    // its commands handled every frame (before anything is drawn).
    void updateMenu(ShellState& state);
    void runCommand(Command command, ShellState& state);
    void updateMenuState(const ShellState& state);
    void exportJournal(bool json);
    void drawHelpArea(ImVec2 origin, ImVec2 size);
    void openSettingsFromMenu();
    // The banner text for how a pass ended.
    [[nodiscard]] std::string outcomeMessage(const app::PassOutcome& outcome) const;
    // False while a pass holds the stick: tuning, gain, device and recording
    // are locked until it ends.
    [[nodiscard]] bool userMayControl() const;
    void applyStation();
    // The tab strip; returns its height.
    float drawTabs(ImVec2 origin, float width);
    void drawStatusBar();
    // The update check: this frame's state into the settings, and the
    // download page in the current language.
    void updateUpdates();
    void openDownloadPage();
    // Settings › Updates.
    void drawUpdateSettings();
    void drawOnlineSettings();
    // The sky check's line at the top of the Aircraft tab; returns its height.
    float drawSkyStrip(ImVec2 origin, float width);
    void applyAdsbPreset();
    void drawDevicePopup();
    void drawGainPopup();
    void drawClippingReadout(float width);
    void drawFftPopup();
    void drawAudioPopup();
    void drawPresetsPopup();
    void drawSettingsPopup(ShellState& state);
    void openRecording();
    void toggleRecording();
    // Moves the VFO; retunes the stick when the VFO leaves the captured span.
    void tuneTo(int64_t frequencyHz);
    void setMode(dsp::DemodMode mode);
    void applyPreset(const device::Preset& preset);
    // The scanner's Listen: stop the scan, tune to `frequencyHz` in `mode`
    // and show the spectrum.
    void listenAt(int64_t frequencyHz, dsp::DemodMode mode);
    void drawScannerArea(ImVec2 origin, ImVec2 size);
    // The channel watch: tune so the list fits, follow the busy channel with
    // the VFO, open the squelch only while it is on air, log the calls.
    void startWatch(const device::ChannelList& list);
    void stopWatch();
    void updateWatch();
    // The devices: tune so `frequencyHz` lies inside the capture and clear
    // of the centre, cut the tap's slice there and start rtl_433 on it; each
    // device into the journal, one row per device per UTC day.
    void startDevices(int64_t frequencyHz);
    void stopDevices();
    void recordStation(std::chrono::system_clock::time_point time);
    void updateDevices();
    [[nodiscard]] Vfo vfo() const;

    UiKit m_ui;
    MainWindowServices m_services;
    FrequencyDisplay m_frequency;
    SpectrumView m_spectrum;
    AircraftView m_aircraftView;
    adsb::AircraftStore m_aircraft;
    SatelliteView m_satelliteView;
    sat::SatelliteSnapshot m_satellites;
    std::set<std::pair<uint32_t, int64_t>> m_notified;     // passes already announced
    std::set<std::pair<uint32_t, int64_t>> m_notifiedAos;  // … and warned about at AOS
    // The antenna profile on screen, and what was last handed on.
    AntennaPanel m_antennaPanel;
    bool m_antennaSynced = false;
    std::optional<device::AntennaLabel> m_syncedAntenna;
    std::pair<uint32_t, int64_t> m_dismissedAntennaPass{0, 0};  // its warning banner
    app::AutomationStatus m_automation;                         // this frame's
    uint64_t m_notifiedOutcome = 0;   // serial of the last pass outcome notified
    uint64_t m_dismissedOutcome = 0;  // … and of the last one dismissed
    // Settings: the current ones, and the last ones handed to the store.
    app::Settings m_settings;
    app::Settings m_savedSettings;
    // The journal: this frame's snapshot, its view, and what was written.
    store::JournalService::Snapshot m_journal;
    JournalView m_journalView;
    uint64_t m_journaledOutcome = 0;
    std::string m_journalDay;                             // aircraft rows are per UTC day
    std::map<uint32_t, std::string> m_journaledAircraft;  // ICAO → callsign written
    std::filesystem::path m_trackedRecording;             // the recording being watched
    bool m_trackedByUser = false;                         // … started by the user, not a pass
    bool m_trackedDone = false;
    std::optional<device::AntennaLabel> m_trackedAntenna;  // … and its antenna
    DiscoveryView m_discoveryView;
    ScannerView m_scannerView;
    RdsView m_rdsView;                    // the FM station's RDS, over the spectrum
    std::string m_pendingScan;            // services.initialScan, until it starts
    std::string m_pendingWatch;           // services.initialWatch, until it starts
    std::string m_pendingDevices;         // services.initialDevices, until it starts
    int64_t m_pendingListenHz = 0;        // services.initialListenHz, likewise
    integrations::Rtl433Status m_rtl433;  // this frame's
    // The channel watch: where it last put the VFO (another value means the
    // user tuned away) and when it started.
    int64_t m_watchVfoHz = 0;
    std::chrono::steady_clock::time_point m_watchStarted;
    HelpView m_helpView;
    AboutView m_aboutView;
    // The menu bar's language when it was last installed.
    std::optional<Language> m_menuLanguage;
    // Edit menu commands reach a text field as key presses: the keys go
    // down on one frame and up on the next, so the field sees a press.
    std::vector<ImGuiKey> m_keysToRelease;
    enum class Tab { Discover, Spectrum, Aircraft, Satellites, Scanner, Journal, Help };
    Tab m_tab = Tab::Spectrum;
    bool m_wasAdsbActive = false;
    // Station location being edited in Settings.
    double m_stationLat = 0.0;
    double m_stationLon = 0.0;
    double m_stationAlt = 0.0;
    // "Use my current location": waiting for an answer, and what came back.
    bool m_locating = false;
    std::optional<MainWindowServices::LocateResult> m_located;
    float m_minElevation = 20.0F;

    // This frame's view of the receiver.
    device::ReceiverStatus m_status;
    device::RecorderStatus m_recording;
    device::SpectrumRow m_trace;

    // Listening: the VFO (absolute frequency) and the demodulator settings.
    dsp::DemodSettings m_demod;
    int64_t m_vfoHz = 0;
    std::string m_sourceKey;          // detects a newly opened source
    device::PresetGain m_presetGain;  // a preset's gain, and the user's to put back

    // Popups are opened from inside the bars but live at window level.
    bool m_openDevices = false;
    bool m_openAudio = false;
    bool m_openPresets = false;
    bool m_openSettings = false;
    ImVec2 m_audioAnchor;
    ImVec2 m_presetsAnchor;
    ImVec2 m_settingsAnchor;
    bool m_openGain = false;
    bool m_openFft = false;
    ImVec2 m_deviceAnchor;
    ImVec2 m_gainAnchor;
    ImVec2 m_fftAnchor;
    bool m_confirmBiasTee = false;
    float m_traceSmoothing = 0.4F;

    // The online services: this frame's answers.
    online::OnlineSnapshot m_online;
    // The update check: this frame's state, and the last outcome dismissed.
    app::UpdateStatus m_updates;
    uint64_t m_dismissedUpdate = 0;

    // Banners the user dismissed, so they don't come back for the same event.
    std::string m_dismissedError;
    std::filesystem::path m_dismissedRecording;
};

}  // namespace zarescope::ui
