# Zarescope architecture

This describes what exists today: version 0.16.0, with all of v1 (M0–M7, including M5's antenna profile) and, from v2, the online services, the signal scanner, RDS and the map under the radar. Each milestone adds its part here when it lands ([MILESTONES.md](MILESTONES.md)).

## Threads and data flow

```
                         control thread (Receiver)
                         opens/closes sources, every librtlsdr control call
                                     │
 ┌──────────── source thread ────────▼──────┐
 │ RtlSdrSource: rtlsdr_read_async callback │
 │ FileSource:   reads a .cu8, real-time    │
 └───────────────┬──────────────────────────┘
                 │ SampleBlock (64 KiB cu8 + frequency, rate, UTC time)
                 ▼ SpscSlots, 128 slots ≈ 1.7 s, lock-free, preallocated
 ┌──────────── DSP thread (Receiver) ───────┐
 │ IqRecorder::offer ──▶ recorder queue ──▶ writer thread ──▶ .cu8 + .json
 │ SpectrumAnalyzer: window, FFT, average   │
 │ AudioDemodulator ──▶ AudioRing ──▶ sound card callback (miniaudio thread)
 │ ModeSDemodulator (2 MS/s, 1090 MHz) ──▶ SpscSlots of messages ──▶ UI: AircraftStore
 └───────┬──────────────────────┬───────────┘
         │ every row            │ smoothed trace (latest only)
         ▼ SpscSlots (64)       ▼ TripleBuffer
 ┌──────────── UI thread ───────────────────┐
 │ MainWindow → SpectrumView (waterfall texture, spectrum plot) │
 │ posts commands to the Receiver; never waits on it            │
 └──────────────────────────────────────────┘
```

These rules hold:

- **The UI thread never blocks.** It only posts commands, which return at once, and reads results through lock-free queues. A short status copy is guarded by a mutex that no thread holds across I/O.
- **The DSP path doesn't allocate.** After setup it never allocates; only a change of FFT size rebuilds the analyser.
- **Errors travel as data.** They are reported as status (`ReceiverStatus::error`, `RecorderStatus::error`), never as exceptions crossing threads.

## Libraries

| Target | Holds | Depends on |
|---|---|---|
| `zarescope_dsp` | `SpscSlots`, `TripleBuffer`, `blackmanHarris`, `FftEngine` (KissFFT), `SpectrumAnalyzer`, the filters, `AudioDemodulator`, `SignalGenerator`, cu8 conversion | KissFFT |
| `zarescope_adsb` | `ModeS`, `Cpr`, `ModeSDemodulator`, `AircraftStore`, `Encoder` | `zarescope_dsp` |
| `zarescope_rds` | `Rds` (blocks, `BlockSync`, characters, the test encoder), `Demodulator`, `Station` | `zarescope_dsp` |
| `zarescope_net` | `httpGet`: one small HTTPS download, size-capped, HTTPS-only redirects | libcurl (system) |
| `zarescope_online` | `OnlineData` (the services' answers), `OnlineService` (space weather, catalog check, sky check, routes), `Tiles` and `TileService` (the map) | `zarescope_adsb`, `zarescope_device` (timestamps), nlohmann/json, stb_image |
| `zarescope_sat` | `SatCatalog`, `Orbit` (TLE, propagator, passes), `SatelliteService`, `PassScheduler` | sgp4, `zarescope_net`, nlohmann/json, `zarescope_device` (timestamps) |
| `zarescope_audio` | `AudioOutput`, `AudioRing` | miniaudio |
| `zarescope_device` | `SampleSource`, `RtlSdrSource`, `FileSource`, `IqMetadata`, `IqRecorder`, `DeviceIdentity`, `Presets`, `Antenna`, `Receiver` | `zarescope_dsp`, `zarescope_audio`, librtlsdr (static), libusb (static), nlohmann/json |
| `zarescope_os` | `runProcess` and `StreamingProcess` (POSIX), where external tools live (macOS) | — |
| `zarescope_integrations` | `SatDumpRunner`, `Rtl433Runner` | `zarescope_os`, `zarescope_device`, nlohmann/json |
| `zarescope_store` | `Journal`, `JournalService` | SQLite (system), nlohmann/json, `zarescope_device` (timestamps) |
| `zarescope_appcore` | `PassAutomation`, `Settings`, `UpdateChecker` (`src/app`) | `zarescope_device`, `zarescope_sat`, `zarescope_integrations`, `zarescope_net` |
| `zarescope_theme` | `DesignTokens` | nlohmann/json |
| `zarescope_ui` | the screens, the ImGui and ImPlot themes, fonts, strings, formats | `zarescope_theme`, `zarescope_device`, Dear ImGui, ImPlot |
| `zarescope_platform` | Metal renderer, macOS paths, window appearance, file dialog, notifications, Finder and keep-awake | Dear ImGui's Metal backend, Cocoa, UniformTypeIdentifiers |
| `Zarescope` | the `.app` bundle | all of the above |
| `zarescope_tests` | doctest tests, run by CTest | `zarescope_ui` |
| `zarescope_hardware_tests` | tests that need a stick, run by hand | `zarescope_device` |
| `zarescope-synth` | writes a synthetic FM-band recording | `zarescope_device` |

Dependencies point one way. Nothing outside `src/platform/macos` includes an Apple header or uses `#ifdef __APPLE__`. Every third-party library is linked statically, so the app needs only macOS itself.

## The receive chain (`src/device`, `src/dsp`)

- **SampleSource.** It produces `SampleBlock`s on its own thread.
  - **`RtlSdrSource`** wraps librtlsdr from the RTL-SDR Blog fork.
    - Its reader thread runs `rtlsdr_read_async`; the callback copies each 64 KiB USB transfer into the block queue.
    - Controls cover tuning, sample rate, gain (automatic, or the nearest tuner step), ppm and bias-tee.
    - The bias-tee is forced off on every open and close.
  - **`FileSource`** plays a recording.
    - **Normal playback:** at the recorded rate, looping, with timestamps continuing from the recording's start.
    - **In tests:** once, as fast as the consumer allows.
  - **`SimulatedSource`** is a pretend stick with transmitters at absolute frequencies (some keying on and off), for tests and `--simulate-band`. It can be retuned, like a stick (`SampleSource::tunable()` / `tune()`).
- **Receiver** ties it together.
  - **Control thread.** Runs the command queue. Opening a stick, every USB control call and stopping all happen there.
  - **Tuning coalesces.** Only the newest requested frequency is applied, so scrolling over the frequency never queues dozens of USB retunes.
  - **DSP thread.**
    - Hands each block to the recorder.
    - Feeds the analyser.
    - Queues every finished row for the waterfall.
    - Keeps an exponentially smoothed trace for the spectrum line.
  - **Retunes.** A change of frequency or rate in the blocks resets the analyser and the trace.
  - **Band survey** (the scanner; DECISIONS.md, 2026-12-11). `startSurvey(config)` makes the control thread hop across the range (`dsp::sweepCentres`, every other sweep shifted by half a step) and wait on a 2 ms tick. For each hop the DSP thread drops 3 settling blocks, averages 65 536 samples with its own `SpectrumAnalyzer` and queues a `SurveyStep`; the hop's serial, published with release, tells the two threads which hop is measured. Meanwhile the waterfall, demodulator, ADS-B and recorder are skipped. Tuning by hand ends the survey; `stopSurvey()` tunes back.
- **BandSurvey** (`src/dsp`). Pure: folds each step's usable middle (75 %, minus the DC bins) into per-bin latest, peak hold and hop floor (20th percentile), and groups bins 10 dB over their floor into signals. Owned by `ScannerView` on the UI thread.
- **IQ tap** (`dsp::IqTap`, on the DSP thread; DECISIONS.md, 2026-12-11, devices). `Receiver::setTap(frequencyHz)` asks for a slice around an absolute frequency: whenever it fits inside the capture (`device::tapFits`) and no survey runs, each block is shifted, filtered and decimated by 10 to about 240 kS/s, levelled (noise floor at about −22 dBFS, peaks under −3 dBFS) and queued as cu8 (`SpscSlots<TapBlock>`, 128 slots, about 3.5 s). One consumer drains it with `drainTap`: the rtl_433 runner's worker thread, not the UI. It pauses by itself while the receiver is tuned elsewhere (`ReceiverStatus::tapActive`).
- **Rtl433Runner** (`src/integrations`). Finds rtl_433 (`platform::rtl433Candidates`) and reads its version on its worker thread; once started, pulls the tap's slices and writes them to rtl_433's input (`platform::StreamingProcess`: posix_spawn with an input and an output pipe, its own process group, no SIGPIPE), starting it with the first slice and again when the rate changes. A reader thread parses each output line (`parseRtl433Line`) into an `Rtl433Event` queue that `MainWindow` drains each frame into `DeviceView` and the journal.
- **ChannelWatch** (`src/dsp`; DECISIONS.md, 2026-12-11, channel watch). Pure: `watchCentre` picks where to tune so a list fits with the DC spike clear of every channel, `measureChannels` sums each channel's power from a waterfall row, and `ChannelWatch` keeps a floor per channel, decides what is on air (hysteresis), which channel plays (hang, hold, skip, data channels) and counts calls. Owned by `ChannelView`; `MainWindow` feeds it the rows it drains for the waterfall, moves the VFO to `current()`, opens the squelch only while `playing()`, and writes each ended call to the journal. **ChannelLists** (`src/device`) reads `resources/channels.json`.
- **BandPlan** (`src/device`). The European band plan from `resources/bandplan.json`: names, listening modes, and which bands are data, digital or encrypted (shown, never decoded).
- **SpectrumAnalyzer.** The pipeline is:
  1. convert cu8 to complex float;
  2. apply a 4-term Blackman-Harris window (periodic);
  3. run the FFT;
  4. take |X|² and average over the frames of one row (`framesPerRow` follows the sample rate and a 30 rows/s target);
  5. convert to dBFS (a full-scale tone reads 0 dBFS) and FFT-shift, so −fs/2 is on the left.
- **IqRecorder.**
  - The DSP thread `offer()`s blocks without waiting.
  - The recorder's own writer thread creates the folder and files, writes, and finally rewrites the sidecar with the sample count.
  - A block with another frequency or rate ends the recording.
  - A seq_cst handshake (`m_offersInFlight` against `m_recording`) guarantees the final drain sees every block.
- **DeviceIdentity.** Compares the model claimed in the EEPROM's USB strings (`RTLSDRBlog` / `Blog V4`, `Blog V4L`, `Blog V3`, matched exactly as librtlsdr does) with the tuner read over I²C. A V4 must report an R828D; anything else is flagged as a mismatch, the usual sign of a counterfeit.

## Listening (`src/dsp/AudioDemodulator`, `src/audio`)

The `AudioDemodulator` chain runs on the DSP thread:

1. **cu8 → complex.**
2. **Shift.** `FrequencyShifter` moves the VFO's offset to 0 Hz.
3. **Channel filter.** `DecimatingFir` stages (factors ≤ 8) bring the signal down to the channel rate.
4. **Squelch.** It acts on the channel's mean power, with 3 dB of hysteresis.
5. **Demodulate.** FM uses the phase difference between consecutive samples; AM uses the envelope, then a DC blocker and a slow AGC.
6. **De-emphasis.** 50 µs or 75 µs, wideband FM only.
7. **Audio low-pass.** 15 kHz for WFM, 4 kHz for voice.
8. **Resample.** `Resampler` (Catmull-Rom) to the sound card's rate.
9. **Volume.** Applied through a squelch gate ramped over 5 ms.

`configure()` allocates and `process()` never does.

Settings travel from the UI to the DSP through a `TripleBuffer`. Offset, volume and squelch apply between blocks; a mode, bandwidth or rate change reconfigures the chain.

`AudioOutput` (miniaudio) pulls from an `AudioRing` on its own real-time thread and keeps latency under 150 ms (see DECISIONS).

## RDS (`src/decoders/rds`)

In wideband FM, `AudioDemodulator::multiplex()` hands out the demodulated multiplex before de-emphasis, and the receiver's `rds::Demodulator` reads the station's data from it on the DSP thread (DECISIONS.md, 2026-12-11):

1. **Shift and filter.** The 57 kHz subcarrier to 0 Hz, `DecimatingFir` stages to about 16 kS/s, a 2.6 kHz channel filter.
2. **Carrier and timing.** A slow AGC, a Costas loop, a one-symbol matched filter and Gardner timing give the 2375 baud biphase symbols.
3. **Bits.** Symbol pairs become bits, the pairing following the phase with more energy; differential decoding gives 1187.5 bit/s.
4. **Blocks.** `BlockSync` finds the 26-bit blocks by their offset words, corrects bursts of 1–2 bits, and hands out whole groups.

Groups go to the UI through an `SpscSlots` queue (`Receiver::drainRds`), tagged with the frequency being listened to; `ui::RdsView` folds them into an `rds::Station` (name, radiotext, programme type, traffic flags, other frequencies, clock) and ignores groups still queued from before a retune. `Rds.h` also encodes groups, for the tests, zarescope-synth and the simulated band only.

## ADS-B (`src/decoders/adsb`)

- **ModeS.** Implements:
  - CRC-24 (0xFFF409), with single-bit correction by syndrome for DF17/18;
  - extended-squitter fields: identification, airborne position (25-ft/Gillham altitude, GNSS height, CPR fields), velocity.

  Layouts follow "The 1090 MHz Riddle" and DO-260B.
- **Cpr.** NL zones, global and local decoding, distance and bearing.
- **ModeSDemodulator.**
  1. Magnitude at 2 MS/s.
  2. The four-pulse preamble, with quiet between and after the pulses.
  3. Pulse-position bits.
  4. CRC check.

  The tail of each block is kept for messages that straddle blocks.
- **AircraftStore.** Owned by the UI thread and fed from the receiver's ADS-B queue. Aircraft age by arrival time.
  - Positions decode globally from an even/odd pair within 10 s, then locally against the last fix (or the station).
  - Jumps of more than 600 km are rejected.
- **Encoder.** Builds DF17 messages and modulates them into IQ, for tests and demo recordings only. Nothing is ever transmitted.

## The map under the radar (`src/online/Tiles`, `src/online/TileService`, `src/ui/MapLayer`)

With Settings › Online services › Map on, the Aircraft tab's radar lies on OpenStreetMap tiles (DECISIONS.md, 2026-12-11):

1. **Which tiles.** `MapLayer` picks the zoom whose tile pixels match the radar's km per pixel (`zoomFor`) and the tiles covering the panel (`tilesAround`, nearest the station first). Those it lacks go to `TileService::want`, which replaces the previous list.
2. **Fetching.** Two `TileService` workers take them from `TileStore`: the disk cache while fresh, else the server (conditionally when stale; a stale tile still serves when offline). They decode the PNG (stb_image) and leave the pixels for the UI. A tile that failed waits 5 minutes.
3. **Drawing.** On the UI thread, each tile goes into one of 64 ImGui textures (the waterfall's user-texture mechanism), recoloured to the theme (`tintTile`), and is drawn in 4 × 4 pieces through the radar's projection, under the rings and aircraft. The credit is drawn before the radar's own button, so it gets the mouse.

`net::httpGetConditional` sends the validators and returns the cache headers; the tests replace the download with a function and need no network.

## Satellites (`src/sat`)

- **SatCatalog.** The satellites, their downlinks, their SatDump pipeline and options, and the recording rate, from `resources/sat_catalog.json`.
- **PassScheduler.** Pure logic with the time passed in: which pass is due, which is next, and which are done.
- **Orbit.**
  - `parseTle` checks the lines' length, their start digits and checksums, and that SGP4 accepts them.
  - `Propagator` wraps libsgp4: TEME state, and look angles from the station.
  - `predictPasses` scans in 30-s steps. It refines AOS and LOS by bisection to 1 s, finds the culmination by golden-section search, and never scans more than a day past its window.
  - `passTrack` gives the polar plot's points.
- **SatelliteService.** It has its own worker thread, and the UI reads a mutex-guarded snapshot.
  - **Start-up.** It loads the cache.
  - **Downloads.** It fetches stale TLEs (older than 12 h) through `net::httpGet` (libcurl), HTTPS only, with answers capped at 16 KiB.
  - **Predictions.** It predicts 48 h of passes when its inputs change, and every 10 minutes.
- **Notifications.** `MainWindow` announces each pass five minutes before AOS through `platform::notify`.

## Automatic pass recording (M5)

```
UI thread, every frame                       runner thread         SatDump process
PassAutomation::update(now, passes)
  PassScheduler.due ─▶ DeviceArbiter.claimForPass
  Receiver: tune / open ─▶ startRecording (disk check)
  … LOS ─▶ stopRecording ─▶ restore ─▶ releasePass
  SatDumpRunner.submit ─────────────────────▶ runProcess ──────────▶ satdump … baseband …
                                              copy PNGs, pass.json ◀─ exit
  collect result (mutex slot) ◀──────────────  callback (exactly once)
```

- **`device::DeviceArbiter`.** Who owns the stick. The pass outranks the user; `MainWindow` locks tuning, gain, device and recording while the scheduler owns it, and mutes the demodulator.
- **`integrations::SatDumpRunner`.** One job at a time on its own thread.
  - `platform::runProcess` (POSIX `posix_spawn`, its own process group, a timeout, a cancel flag) runs SatDump.
  - The search for SatDump (`platform::satDumpCandidates`, links resolved) also runs on that thread.
- **`app::PassAutomation`.**
  - **Phases.** Waiting → Preparing → Recording → Finishing → Decoding.
  - **Inputs.** The receiver's status (read each frame), the arbiter, the scheduler, the runner.
  - **Output.** `AutomationStatus` for the UI. The last outcome carries a typed `PassFailure`, worded in both languages by the UI.
  - **Library.** It lives in `zarescope_appcore` so the tests can drive it.
- **`platform::KeepAwake`.** NSProcessInfo activities: no App Nap while waiting, no idle sleep during a pass.
- **The antenna profile.**
  - `device::Antenna` holds the rules, with no UI: the types from `antenna_types.json`, whether an antenna suits a satellite or preset (`fitFor`, `adviseFor`), and `biasTeeAllowed`.
  - The profile lives in `Settings`. Each frame `MainWindow::syncAntenna` hands the connected antenna to the `Receiver` (for the recording's sidecar) and to `PassAutomation` (for `pass.json` and the outcome), and turns bias-tee off if a DC-short antenna becomes the connected one.
  - `ui::AntennaPanel` draws the Antennas panel, the receiver popover's picker and the switch list, and words the warnings; `MainWindow` shows them on the banners, in the notifications and on the next-pass card.

## Settings and the journal (M6)

- **`app::Settings`.**
  - `parseSettings` and `settingsToJson` are pure.
  - `SettingsStore` writes the latest copy on its own thread, atomically.
  - `App` reads the file once at start-up and hands it to `MainWindow`.
  - `MainWindow` compares its copy with the last saved one at the end of every frame and saves when they differ.
- **`store::Journal`.** SQLite: migrations, add (keyed rows update in place), query, CSV and JSON export. `JournalService` puts it on a worker thread, and the UI reads a snapshot of the latest query.
- **Where events come from.** `MainWindow::updateJournal`, every frame:
  - each new pass outcome (and its images);
  - each recording the user finished;
  - each aircraft once per UTC day, again when its callsign arrives.
- **Views.** `JournalView` and `DiscoveryView` draw and return what the user asked for; `MainWindow` acts on it.

## The UI (`src/ui`)

- **UiKit** is the design system at the point of use. It covers:
  - colours, sizes and type by token name;
  - strings by `StringId` (EN and RO);
  - the shared widgets: buttons, status chips, segmented control, banners and a few line icons.
- **MainWindow** is the fixed layout of DESIGN.md §6.
  - **Top bar:** logo, frequency display (the VFO) with presets, gain, mode, sound, receiver chip, LIVE/REPLAY chip, record button and settings (theme, language).
  - **Tabs.** Spectrum, Aircraft (`AircraftView`: table and radar), Satellites (`SatelliteView`: next-pass card, pass list, polar plot) and Scanner (`ScannerView`, three pages: Bands, the survey's range, wide spectrum, band strip and signals; Channels, `ChannelView`'s list, now playing and channel tiles; Devices, `DeviceView`'s frequency, state and device table). They show even without a receiver.
  - **VFO.** The window keeps the VFO, an absolute frequency, and publishes its offset from the centre to the receiver every frame. Leaving the span retunes the stick off centre.
  - **Banner:** recording, or a notice or error.
  - **Body:** the spectrum area, or the empty state.
  - **Status bar.**
  - **Popovers:** receiver, gain and FFT settings.
- **FrequencyDisplay** tunes digit by digit:
  - scroll over a digit;
  - click a digit, then use ↑ ↓ ← →;
  - type digits.

  The arrow keys are claimed with `SetKeyOwner` while editing, so ImGui's keyboard navigation doesn't take them.
- **SpectrumView** draws the spectrum and the waterfall.
  - **Spectrum.** ImPlot draws the trace and the grid. The axis labels are drawn by hand so the spectrum and the waterfall share exact pixel columns.
  - **Waterfall texture.** A 2048 × 1024 RGBA ring, registered with `ImGui::RegisterUserTexture`. Each new row is written above the previous one and uploaded alone with `ImTextureDataQueueUpload`, and the renderer backend updates the GPU texture. No graphics-API code is involved.
  - **Row resampling.** FFT bins are reduced to the texture width by taking the strongest bin per column, so narrow carriers survive.
  - **Level range.** It fits the first trace of each source (`suggestRange`). Changing it repaints the texture from the stored levels.
- **Themes.** `applyTheme` (ImGui) and `applyPlotTheme` (ImPlot) map every colour slot to a token, and the native title bar follows through `platform::setWindowAppearance`.
- **Units** (`ui/Units`). Metric (m, km/h, km), aviation (ft, kt, NM) or imperial (ft, mph, mi). Only the display converts: decoders, settings and the journal keep their own units (`altitudeFt`, `groundSpeedKt`, kilometres, `altitudeM`), and `AircraftView` and Settings call `formatAltitude`, `formatSpeed`, `formatDistance` at the last step. The radar picks its range from round numbers in the displayed unit.
- **Text size** (100, 110 or 120 %). `applyInterfaceScale` tells Dear ImGui the window is that much smaller and its pixels that much denser, so every size, gap and plot grows together and the fonts are rasterized sharp at the new density. Mouse positions already queued for the frame are converted too, which is why input trickling is off.

## macOS integration (`src/platform/macos`)

- **Menu bar.** `ui::buildMenus` (`AppMenuModel`) describes the menus as data: titles, shortcuts, command ids, in English and Romanian. `platform::AppMenu` builds a native `NSMenu` from it; GLFW's default menu is turned off. A chosen item is queued and read by the window on its next frame; `validateMenuItem` reads the enabled and checked state the window publishes every frame. Edit commands (copy, paste, select all) reach ImGui's text fields as ⌘-key presses. `--print-menus` prints the structure without opening a window.
- **Help and About.** The user guide is Markdown (`resources/help/guide.en.md`, `guide.ro.md`), read once at start-up and parsed by `ui::Guide` (a small subset that still reads well on GitHub: headings, paragraphs, bullets, numbered steps and two-column tables; `**bold**` and `` `code` `` marks are dropped). `HelpView` draws it with an "On this page" rail. About is a modal with the version, the system and the copyright years. A test keeps the two guides' sections in step.
- **Location.** `platform::LocationFinder` asks Core Location once for "Use my current location" and calls back exactly once: a position, or why there isn't one (permission denied, Location Services off, or no fix). The hardened runtime needs the `personal-information.location` entitlement for it, and `Info.plist` carries the usage text.
- **Notifications, file dialogs, opening links, keeping awake during a pass**: small functions behind `platform/` headers, each with its macOS implementation here.

## The update check (`src/app/UpdateCheck`)

- **Off unless asked.** Settings › Updates turns on a daily check; Zarescope › Check for Updates… (and Check now in Settings) asks at once.
- **What it asks.** A GET of `https://zarescope.eu/latest.json` (`{"version":"0.11.0"}`, written by the site build) through `net::httpGet`, with the User-Agent CelesTrak also sees, reading at most 4 KB. It compares the three numbers with this version. Nothing is downloaded or installed, and the download page it links to is fixed in the app, never taken from the answer.
- **Timing.** `UpdateChecker` runs on its own worker thread. Automatic checks wait 10 s after start-up, then run once a day when one gets through; a failed one is tried again an hour later, silently. The worker takes the download as a function, so the tests give it a fake site.
- **What the UI shows.** `MainWindow` reads the status every frame and keeps the last good check and the newest version in `settings.json`, so the next run knows them before asking. A newer version lights a pill in the status bar (to the download page) and a line with a Download button in About. A check the user asked for shows a banner while it runs and then its outcome: up to date, available, or why it failed. `ZARESCOPE_UPDATE_URL` points the check at another file (`file://` works) to try this out.

## Start-up and frame loop

`App`'s constructor runs these steps in order:

1. GLFW (with its own menu bar off) and the window;
2. the ImGui and ImPlot contexts;
3. the paths (`ZARESCOPE_HOME` replaces Application Support, for screenshots and tests), the tokens and the fonts;
4. the settings, read once, and the store that writes them;
5. the data folder and the journal;
6. the `Receiver`;
7. the satellite catalog, `SatelliteService` and `PassAutomation`;
8. the location finder, the menu bar and the two user guides;
9. the `MainWindow`, given all of these as services;
10. the backends.

Any failure throws, and `main()` prints the reason.

Teardown order matters and lives in `App::State`'s destructor:

1. receiver threads;
2. renderer (releases GPU textures);
3. window (unregisters the waterfall texture, which still needs the ImGui context);
4. ImPlot;
5. GLFW backend;
6. ImGui;
7. the window, then GLFW.

How often the loop draws:

- **Idle:** the loop sleeps until input, waking four times a second for the clock.
- **After input:** it draws at the display's rate for half a second.
- **While live:** it draws continuously whenever data is live or a recording runs.

## Tests

`ctest --test-dir build --output-on-failure` runs 82 test cases with no stick, window, GPU or sound card. ImGui and ImPlot run headless.

| File | Checks |
|---|---|
| `test_smoke.cpp` | the runner; the version format |
| `test_design_tokens.cpp` | token parsing and validation; LUT against the CSV; WCAG AA for the pairs drawn |
| `test_imgui_theme.cpp` | every ImGui and ImPlot colour maps in both themes; values land where the design says |
| `test_typography.cpp` | fonts load; every glyph the design needs (incl. Ș ș Ț ț, thin spaces) is in every font |
| `test_strings_clock.cpp` | both languages filled in; comma-below letters; matching `{}` placeholders; clock format |
| `test_dsp.cpp` | SPSC queue across threads; window; FFT; cu8 conversion; **a tone peaks in the right bin at the right level** (M1 acceptance); split input gives identical rows |
| `test_iq_files.cpp` | sidecar format; byte-exact playback; real-time pacing; **a recording replays identically** (M1 acceptance); a retune ends a recording |
| `test_receiver.cpp` | the whole chain on recordings: rows, trace, FFT size changes, recording through the receiver; the stick identity rules |
| `test_ui_format.cpp` | number formats; axis ticks; waterfall resampling, colouring and range fitting |
| `test_audio.cpp` | FIR response; decimation; shifter; resampler; de-emphasis; **an FM tone demodulates back** (M2 acceptance) with neighbour rejection; NFM; AM; squelch |
| `test_presets.cpp` | the shipped presets file; malformed files refused |
| `test_sat.cpp` | the catalog; TLE parsing; **SGP4 against Vallado's verification values**; pass physics; **golden passes** (M4 acceptance); a never-setting orbit; the TLE cache |
| `test_antenna.cpp` | the antenna types file; the antenna–satellite rule and the advice before a pass; presets' antennas; **bias-tee refused on a DC-short antenna** (M5 acceptance); the profile in settings and the sidecar |
| `test_adsb.cpp` | **the Riddle's worked examples** (M3 acceptance); CRC and correction; Gillham altitude; encode → decode; the demodulator on noisy IQ across block edges; the store |

`build/tests/zarescope_hardware_tests` needs a stick and is run by hand. It covers:

- **identity:** what the stick claims and whether its tuner agrees;
- **streaming:** that it streams at the requested rate without drops;
- **spectrum:** a spectrum from the live receiver.
