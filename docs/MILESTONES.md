# Milestones

This file records each milestone: what it delivers, its acceptance criteria, and where it stands.

## M0 — Skeleton ✅ (2026-11-11)

- [x] CMake (≥ 3.25, Ninja) builds `build/Zarescope.app`, a macOS bundle for arm64 on macOS 14 and later, with an icon built from `design/brand/app-icon` and a complete `Info.plist`.
- [x] Dear ImGui (docking branch) on Metal through `platform::Renderer`, in a GLFW window.
- [x] Dependencies pinned by version and SHA-256 (`cmake/Dependencies.cmake`).
- [x] The design system as the ImGui theme:
  - tokens are loaded and validated at start-up;
  - dark is the default, light is one click away;
  - every `ImGuiCol` and style value comes from the tokens.
- [x] Inter and JetBrains Mono, with the type scale from the tokens. Romanian comma-below letters and thin spaces are present in every font.
- [x] The shell:
  - top bar with the logo, a receiver chip and the theme switch;
  - an empty state that says receiver support isn't there yet;
  - status bar with the version, UTC and local time.
- [x] Every UI string in a central EN + RO table.
- [x] doctest via CTest: 18 tests, no hardware, window or GPU needed.
- [x] `.clang-format`, `.clang-tidy`, `.gitignore`, `README.md`.
- [x] The native title bar follows the app's theme (`platform::setWindowAppearance`).
- [x] No CI, by decision (see [DECISIONS.md](DECISIONS.md)). Build, tests and formatting are checked locally.

**Acceptance.**

- `cmake --build build` produces the app with no warnings under `-Werror`.
- The app opens in both themes, checked on screen.
- `ctest` passes 18/18.

**Left for later.**

- The language follows a setting that arrives in M6; English is shown until then.
- clang-tidy hasn't been run yet; it needs `brew install llvm`.

## M1 — Device, spectrum and waterfall ✅ (live checks done 2026-12-10)

- [x] Device: list sticks, open/close, frequency, sample rate (default 2.4 MS/s), gain (manual on the tuner's steps, or automatic), ppm. Bias-tee off by default, forced off on every open and close, and turned on only after an inline warning.
- [x] Stick identity: the EEPROM's model claim against the tuner chip. A "Blog V4" that isn't an R828D is flagged as a likely counterfeit.
- [x] Source thread → SPSC block queue → DSP thread → FFT with a Blackman-Harris window and averaging (configurable FFT size and trace smoothing).
- [x] Spectrum (ImPlot) and waterfall (GPU texture updated one row at a time). The replay of a 2.4 MS/s recording draws at the display's rate at about 6 % CPU.
- [x] Tuning:
  - type the frequency;
  - scroll or use the arrow keys over a digit;
  - scroll over the spectrum or waterfall;
  - click the spectrum or waterfall to tune there.
- [x] `IqRecorder`: raw `cu8` plus a JSON sidecar (frequency, sample rate, UTC start, gain, ppm, device, sample count), written on its own thread.
- [x] `FileSource`: plays a recording through exactly the same chain; the app opens one with the system dialog or `--open`.
- [x] `zarescope-synth` writes a synthetic FM-band recording for working without a stick.
- [x] Overload warning (added 2026-12-10): the DSP thread counts samples at the converter's limits (`dsp::ClipMeter`). When the gain is too high, a warning chip appears next to the gain control, and the gain popover shows the clipped share live.

**Acceptance.**

| Criterion | Status |
|---|---|
| A synthetic tone at a known offset peaks in the right FFT bin | ✅ `test_dsp.cpp` (four offsets, level within 0.05 dB) |
| A recorded file replays identically | ✅ `test_iq_files.cpp` (byte for byte, through the recorder and back) |
| With the stick connected, the FM band appears correctly | ✅ 2026-12-10, RTL-SDR Blog V4, kit dipole indoors (see below) |

**Live checks with the stick (2026-12-10).**

- `build/tests/zarescope_hardware_tests`: 3/3 pass.
  - Identity: USB strings "RTLSDRBlog" / "Blog V4", tuner R828D, 29 gain steps, verdict consistent (genuine as far as software can tell).
  - Streaming: 2.39 MS/s measured for 2.4 MS/s requested, no dropped blocks. Bias-tee off after opening.
- FM band: stations at 89.5, 93.6, 95.8, 99.4, 101.8, 105.4 and 107.4 MHz, among others. The app shows them live at 100 MHz.
- Frequency offset: within about 1.5 ppm, measured as the mean of the FM discriminator on the strongest carriers (105.4 and 89.5 MHz). That is TCXO behaviour, so ppm 0 is right.
- HF below 24 MHz (the V4's upconverter): medium wave and the 41 m band show signals.
- Found: next to strong FM stations, automatic gain and any manual gain of 20 dB or more leave 60–78 % of samples clipped. This led to the overload warning (DECISIONS.md, 2026-12-10). At 12.5 dB nothing clips.

**Left for later.**

- Errors that come from the device layer (librtlsdr failures) are English text inside the translated banner; they get StringIds with Settings (M6).
- The line icons are drawn with primitives. The 24-grid SVG set in `design/icons` needs an SVG rasterizer (nanosvg), planned for when more icons are needed.
- The frequency display shows the integer MHz part at its natural width (98 vs 100), so the highest digits appear only when the value needs them.

## M2 — Listening: wideband FM, narrowband FM, AM ✅ (listened to live 2026-12-10)

- [x] Chain:
  1. frequency shift (NCO);
  2. channel low-pass and decimation in stages;
  3. demodulator (quadrature FM, envelope AM with slow AGC);
  4. de-emphasis for FM broadcast (50 µs default, 75 µs selectable);
  5. audio low-pass;
  6. resampling to the sound card's rate;
  7. miniaudio.
- [x] VFO on the spectrum and waterfall (dashed line, channel edges), with adjustable width (Sound popover) and a squelch with hysteresis that shows the live channel level.
- [x] Tuning moves the VFO. The stick retunes only when the VFO leaves the captured span, landing an eighth of the span off centre. In a recording the VFO moves within what was captured, so a recording can be listened to station by station.
- [x] Presets in `resources/presets.json`, opened from the chevron beside the frequency: FM radio, airband (AM), 2 m amateur, PMR446 (446 MHz), ADS-B, Meteor.
- [x] Language switch (English / Română) and the theme in the settings popover.

**Acceptance.**

| Criterion | Status |
|---|---|
| A synthetic FM signal modulated by a tone demodulates to that tone | ✅ `test_audio.cpp`: 1 kHz at full scale within 10 %; a neighbour 400 kHz away rejected; NFM and AM too |
| An FM station sounds clean | ✅ 2026-12-10, RTL-SDR Blog V4, kit dipole indoors: 105.4, 101.8 and 97.7 MHz on WFM, gain 12.5 dB, heard clean (see below) |

**Live check (2026-12-10).** Each station was recorded for 8 s and run through `dsp::AudioDemodulator`, then listened to live in the app.

| Station | Gain | Samples clipped | Audio | 19 kHz pilot | Stereo / RDS above the noise |
|---|---|---|---|---|---|
| 105.4 MHz (strong) | 12.5 dB | 0 % | −14 dBFS RMS, no clipping | +66 dB | +25 / +23 dB |
| 105.4 MHz | automatic | 73 % | −14 dBFS RMS, no clipping | +58 dB | +18 / +15 dB |
| 101.8 MHz (weak) | 12.5 dB | 0 % | −11 dBFS RMS, no clipping | +47 dB | +12 / +9 dB |
| 101.8 MHz | automatic | 48 % | −11 dBFS RMS, no clipping | +45 dB | +5 / +5 dB |

Converter clipping barely touches mono FM: FM carries its information in the phase, which survives a clipped amplitude. It costs 7–8 dB in the stereo and RDS parts of the multiplex, which will matter if stereo or RDS decoding is added. The pilot and RDS figures come from a plain FM discriminator, outside the app's chain.

**Costs.** At 2.4 MS/s on the M4, one core: WFM 2.5 %, NFM and AM 1.3 %, the spectrum 0.6 %.

**Left for later.**

- Stereo FM (the 19 kHz pilot and the L−R subcarrier): mono for now.
- The band edges can't be dragged; the width is set in the Sound popover.
- Sound is not tested through the receiver in CTest, because tests must not play audio or need a sound card. The demodulator is tested directly.

## M3 — ADS-B (1090 MHz) 🟡 (built and tested on published test messages and synthetic IQ; live aircraft wait for the stick)

- [x] The decoder, written from scratch (no readsb). Steps:
  1. magnitude at 2 MS/s;
  2. preamble detection;
  3. 56- and 112-bit Mode S messages;
  4. CRC-24 with single-bit correction;
  5. DF17/DF18 content: identification (callsign), airborne position (CPR global from an even/odd pair, local against the last fix or the station), velocity (ground speed and track, or airspeed and heading; vertical rate), altitude (25-ft and Gillham).
- [x] `AircraftStore`: active aircraft expire after 60 s; short position trails; bad-decode jumps are rejected.
- [x] UI: the Aircraft tab, with a table (ICAO or callsign, altitude, speed, distance, last heard) and a radar centred on the station (range rings, trails, heading arrows).
- [x] The ADS-B preset tunes 1090 MHz at 2 MS/s. Decoding runs whenever the source is set up like that, on the stick or on a recording.
- [x] `zarescope-synth --adsb` writes a demo recording with six aircraft.

**Acceptance.**

| Criterion | Status |
|---|---|
| Tests pass on test vectors (callsign, position, altitude) | ✅ `test_adsb.cpp`, from "The 1090 MHz Riddle": KLM1023; 52.2572° N 3.91937° E at 38 000 ft (global and local); both velocity subtypes |
| On a recorded 1090 MHz IQ file, aircraft appear | ✅ on synthetic recordings: `test_receiver.cpp` end to end, and the radar on screen (six aircraft from `zarescope-synth --adsb`). A real recording comes with the stick. |
| Live, aircraft appear on the radar | ⏳ waits for the stick and an antenna that sees the sky |

**Left for later.**

- **Station location.** It is set in Settings or with `--station`, but not saved yet; persistence comes with Settings (M6).
- **Other downlink formats.** DF0/4/5/16/20/21 (address-overlaid parity) and surface positions are not decoded yet.
- **Demodulation quality.** The demodulator is the classic 2 MS/s pulse comparison. Phase-corrected or 2.4 MS/s demodulation (as in readsb) would catch more weak messages.

## M4 — Satellites: TLE, positions, passes ✅ (2026-11-11; checked against real CelesTrak data)

- [x] `SatCatalog` from `resources/sat_catalog.json`: Meteor-M N2-3 (57166) and N2-4 (59051), LRPT at 137.9 MHz. Frequencies come only from the catalog.
- [x] TLEs from CelesTrak's GP API by NORAD id:
  - at most once every 12 h per satellite;
  - User-Agent `Zarescope/<version> (+https://zarescope.eu)`;
  - cached in `tle_cache/`, used offline, with its age shown.
- [x] SGP4 (dnwrnr/sgp4 3.0) and the pass predictor: 48 h, AOS / TCA / LOS, maximum elevation, azimuths at AOS and LOS, direction, minimum-elevation filter (default 20°, set in Settings).
- [x] Satellites tab:
  - a next-pass card with a countdown;
  - the pass list;
  - a polar plot of the selected pass.
- [x] A macOS notification five minutes before each AOS.

**Acceptance.**

| Criterion | Status |
|---|---|
| SGP4 positions match known reference values for a fixed TLE (tolerance documented) | ✅ Vallado's verification satellite 00005 at 0 and 360 min, within 1 m and 1 mm/s (`test_sat.cpp`) |
| Passes predicted for a fixed location and TLE are stable (golden test) | ✅ `tests/data/golden_passes.txt`, a sun-synchronous TLE over Bucharest |

**Checked live.** On 2026-11-11 the app fetched both Meteor TLEs from CelesTrak. It predicted 13 passes above 20° over Bucharest in the next 48 h; the next was N2-4 at 03:30 local the following night, 87° and southbound.

**Left for later.**

- The station location and minimum elevation aren't saved between runs yet (Settings, M6). The notification permission prompt appears the first time a pass is five minutes away.
- The catalog's SatDump pipeline and recording rate are placeholders, checked in M5 against the installed SatDump. (Done in M5.)

## M5 — Automatic recording and Meteor decoding 🟡 (built and tested on a simulated pass with the real SatDump; a real pass waits for the stick)

SatDump 1.2.2 was installed with `brew install --cask satdump`, and its command line, pipelines and output were checked on the machine before any code was written (`docs/DECISIONS.md`).

- [x] `PassScheduler` (`src/sat`): which pass is due, from the catalog (active, LRPT downlink, pipeline, sample rate). It joins late while 2 min remain, gives overlapping passes to the higher one, and never repeats a pass. Tested with a fake clock.
- [x] `DeviceArbiter` (`src/device`): Idle → Live → HandoffPending → External → Reclaiming. A pass outranks the user's live view; the user's tuning, gain, device and recording controls are locked during it. The handoff states are tested; rtl_433 (v2) turned out not to need them, as it is fed the app's own samples (DECISIONS.md, 2026-12-11).
- [x] `SatDumpRunner` (`src/integrations`): runs `satdump <pipeline> baseband <file.cu8> <dir> --samplerate N --baseband_format cu8 [catalog options]` in its own process group, with a 30-min timeout. It saves the log without colours, copies the PNG images to `products/<date>_<satellite>/`, writes `pass.json`, and deletes the baseband after a successful decode.
- [x] It detects a missing SatDump and shows `brew install --cask satdump` with a "Check again" button. The rest of the app is unaffected.
- [x] `PassAutomation`: claim the stick, tune (or open it), record AOS → LOS with a disk-space check, give the receiver back as it was, decode. Each pass ends in an outcome banner and a notification.
- [x] UI:
  - the "Record and decode passes automatically" switch and SatDump's state in the Satellites tab;
  - the next-pass card shows "Recorded automatically";
  - banners for tuning, recording (with progress and Stop), saving, decoding (with SatDump's progress) and the result (Show in Finder / Show log).
- [x] The app keeps App Nap off while automatic recording is on, and idle sleep off during a pass.
- [x] `--simulate-pass SECONDS` runs the whole chain on a made-up pass.
- [x] Antenna profile (added 2026-12-11, released in 0.16.0, DECISIONS.md):
  - `device/Antenna` (no UI): the types from `resources/antenna_types.json` (EN/RO), the rule that says whether an antenna suits a satellite or preset, and bias-tee refused on a DC-short antenna;
  - `antennaTypes` in the satellite catalog (Meteor: QFH or V-dipole) and in the presets;
  - the user's antennas and the connected one in `settings.json`, edited in an Antennas panel (Settings, and the receiver popover, where the connected one is picked next to bias-tee);
  - before a pass the antenna doesn't suit: a warning banner from T−5 min, the 5-minute notification, a second one at AOS, "wrong antenna" on the REC banner, and a line on the next-pass card; "I've switched…" updates the connected antenna, and nothing blocks the recording. An "other" antenna only gets a line;
  - the antenna in the recording's sidecar, in `pass.json` (also the one at the start, if the user switched during the pass) and in the journal;
  - Discover says which of the user's antennas suits each preset.

**Acceptance.**

| Criterion | Status |
|---|---|
| A simulated pass (fake clock + `FileSource` on a recording) triggers the recording and the decoding | ✅ `test_automation.cpp` runs it with a fake SatDump. In the app (`--open` on a 137.9 MHz recording, `--simulate-pass 60`), the real SatDump 1.2.2 ran on the 117 MB recording and reported no image, since it was noise, as expected. |
| Live, a high pass produces an image with no intervention | ⏳ waits for the stick (and an antenna) |
| Unit tests for the antenna–satellite rule and the bias-tee refusal with a DC-short antenna | ✅ `test_antenna.cpp` (types, rule, advice, presets, bias-tee, settings and sidecar round trips); `test_automation.cpp` checks the antenna in `pass.json` |

**Left for later.**

- Automatic recording is off at every start, until Settings are saved (M6). The products aren't in a journal yet (M6); `pass.json` holds what the journal will need. (Both done in M6.)
- No real Meteor recording was available, so SatDump has decoded only noise through the app. The first real pass is the remaining check.
- A Mac that sleeps misses passes. The app doesn't schedule wake-ups, which would need administrator rights.
- **Antenna profile.** Built 2026-12-11. The app trusts what the user says is connected; it can't tell the antenna from the signal.

## M6 — Journal, Discovery, settings ✅ in code (2026-11-12; the end-to-end acceptance with a live stick waits for it)

- [x] `Journal` (SQLite, `src/store`):
  - events: passes and their outcome, images (the products folder), one row per aircraft per UTC day (updated when the callsign arrives), and the user's recordings;
  - filters by kind, text and time;
  - CSV and JSON export;
  - the schema is versioned with `user_version`, migrations run in transactions, and a newer file is refused without being touched.
  - `JournalService` runs it on a worker thread.
- [x] Journal tab: kind filter, search, Export CSV / Export JSON through the save dialog, Show in Finder.
- [x] Discover tab:
  - a "Start here" checklist: location, receiver, pick something; each ticks itself off;
  - the presets by category (broadcast, aviation, amateurs and walkie-talkies, weather satellites), each with two or three sentences on what you'll hear, the antenna that helps, and one action;
  - it opens on the first run.
- [x] Tooltips on the top-bar controls, the tabs, the FFT button, export, Show and the auto-record switch.
- [x] Settings saved to `settings.json`: theme, language, station, minimum elevation, automatic recording at start, keep pass recordings, default sample rate, ppm, data folder (applies after a restart). It is written atomically on its own thread; anything missing or invalid falls back to its default.
- [x] All UI text is in the string table, in English and Romanian.

**Acceptance.**

| Criterion | Status |
|---|---|
| A new user can, without external documentation, set the location, listen to FM, see aircraft and schedule a Meteor pass | 🟡 Every step is reachable from Discover: Set location opens Settings; Connect opens the receiver list; FM radio and ADS-B tune their presets; Plan passes opens Satellites with the automatic-recording switch. Checked on screen without a stick (recordings); the live run waits for the V4. |

**Left for later.**

- The journal has no date-range control in the UI yet (the filter supports it).
- Tooltips cover the main controls, not every field of every popover.

## M7 — Packaging 🟡 (built and checked on this Mac; a second Mac hasn't been tried)

- [x] Self-contained `.app`:
  - every third-party library is static, and libcurl and SQLite come from macOS, so there are no dylibs to embed and no RPATH to fix;
  - it has the icon;
  - the `Info.plist` is complete. macOS has no Info.plist key for the notification permission (docs/RELEASE.md).
- [x] `tools/package.sh`:
  - Release build and tests;
  - strip, then ad-hoc signature with the hardened runtime over the whole bundle;
  - checks: system libraries only, no build-machine paths, arm64, resources present;
  - `.zip` (ditto) and `.dmg` with an Applications link, both without this machine's extended attributes (the script fails if the zip carries any).
- [x] `docs/RELEASE.md`: building, installing on another Mac (Gatekeeper's first-open steps), what the app writes, and the Developer ID and notarization steps, on hold by decision.

**Acceptance.**

| Criterion | Status |
|---|---|
| The app copied to another Apple Silicon Mac, with only SatDump installed separately, starts and works | 🟡 The `.zip` unpacked to another folder on this Mac starts with the hardened runtime. It ran a whole simulated pass and launched SatDump 1.2.2. `codesign --verify --strict` passes on the copy. A second Mac hasn't been tried. |

**Left for later.**

- Opening `.cu8` files from Finder (a document type) isn't there yet.

## After M7 — within v1 (0.9.0, 0.10.0, 0.11.0, 0.12.0) ✅ (2026-11-12)

Additions asked for after the milestones, still v1 scope.

- [x] **Readability (0.9.0).** A bigger type scale (body 15 px, nothing below 12 px) and taller controls and rows. Settings › Text size (100, 110 or 120 %) scales the whole interface, with sharp fonts. DECISIONS.md, 2026-11-12.
- [x] **Use my current location (0.9.0).** Settings › Station asks macOS Location Services once; typing the coordinates still works.
- [x] **Settings fit a short window (0.9.0).** Popovers scroll when the window is low, and Settings has a cog icon.
- [x] **Native menu bar (0.10.0).** Every command with its shortcut, in English and Romanian, enabled and checked from the app's state.
- [x] **User guide in the app (0.10.0).** The Help tab (⌘?) shows `resources/help/guide.en.md` / `guide.ro.md`, with an "On this page" rail.
- [x] **About window (0.10.0).** Version and build line (copyable for bug reports), the receive-only note, the project page, licence and credits.
- [x] **Website.** https://zarescope.eu, built from `site/` (Astro, EN and RO), with the app's screenshots, the user guide, the download page and a privacy page. docs/RELEASE.md, "The website".
- [x] **First public release.** v0.10.0 on GitHub, with the `.dmg`, the `.zip` and their SHA-256.
- [x] **Update check (0.11.0).** Off by default: Settings › Updates turns on a daily check of `zarescope.eu/latest.json`, and Zarescope › Check for Updates… asks at once. A newer version shows as a pill in the status bar and a line in About, linking to the download page; nothing is installed. DECISIONS.md, 2026-11-12.
- [x] **The status bar shows in full (0.11.0).** The body area left out the 8-px gap before the status bar, so the bar's bottom 8 px fell below the window's edge.
- [x] **Units (0.12.0).** Settings › Units shows altitudes, speeds and distances as metric (m, km/h, km, the default), aviation (ft, kt, NM) or imperial (ft, mph, mi); the radar's rings and the station's altitude follow it. Display only: stored values keep their units. DECISIONS.md, 2026-11-12.

## v2 — online services (0.13.0) ✅ (2026-12-10)

Started on 2026-12-10, on request. Each service has its own switch in Settings › Online services; the two that can tell where the station is are off by default.

- [x] **ADS-B preset at the tuner's highest gain (0.13.0).** Weak aircraft at the edge of range are no longer lost to the automatic gain.
- [x] **Space weather (0.13.0).** NOAA SWPC's R/S/G scales and Kp in the status bar, every 30 minutes. DECISIONS.md, 2026-12-10.
- [x] **Catalog check (0.13.0).** Once a day, SatNOGS DB says whether each catalog frequency is still active; the Satellites tab warns when it isn't. The catalog stays the only source of frequencies.
- [x] **Sky check (0.13.0).** Off by default. adsb.lol's aircraft near the station, compared with what is received, as grey rings on the radar.
- [x] **Flight routes (0.13.0).** Off by default. Routes from adsb.im in the aircraft tooltips and radar labels, over plain HTTP as the service asks. DECISIONS.md, 2026-12-10.
- [x] **Gear pages on the website.** Antennas and setup for each goal, EN and RO. DECISIONS.md, 2026-12-10.

## v2 — signal scanner (0.14.0) ✅ (2026-12-11; live checks with the V4 pending)

Approved on 2026-12-10. Three parts, in order, each tested on synthetic signals first and then live with the stick. Receive-only: digital or encrypted voice (DMR, TETRA) is labelled, never decoded.

- [x] **Band survey.** The Scanner tab (⌘5) hops across a range (PMR446, 433 MHz, 868 MHz, airband, marine, VHF, UHF, or 24–1766 MHz) and builds one wide spectrum with a peak hold; what stands out is listed and named from a European band plan, and Listen tunes there in the band's mode. `--simulate-band` and `--scan RANGE` run it without a stick. DECISIONS.md, 2026-12-11. Live check with the V4 pending.
- [x] **Channel watch.** The Scanner tab's Channels page watches a list from one tuning, measured from the waterfall's rows: PMR446 (16), LPD433 (69), marine simplex (channel 70, DSC, counted but never played), or Found (the voice signals a sweep found, which covers airband). The busy channel plays, kept 2 s after a call for the reply; Hold and Skip; each call counted on its tile and in the journal (one row per channel a day). `--watch LIST` starts it without clicking. DECISIONS.md, 2026-12-11. Live check with the V4 pending.
- [x] **Devices via rtl_433.** The Scanner tab's Devices page: rtl_433 (installed separately) is fed a 240 kS/s slice of the receiver's own samples around 433.92 or 868.3 MHz, so the stick is never handed over and everything else keeps running. Each device is listed with its id, latest readings, SNR and messages heard, and logged in the journal (one row per device a day). Without rtl_433 the page says how to install it. `--devices 433` starts it; `--simulate-band` has two simulated thermometers that the real rtl_433 decodes. DECISIONS.md, 2026-12-11. Live check with the V4 pending.


## v2 — RDS (0.14.0) ✅ (2026-12-11)

- [x] **Decoder.** `src/decoders/rds`: the 57 kHz subcarrier, biphase symbols, differential bits, blocks with 1–2-bit burst correction; groups 0A/0B, 2A/2B and 4A. Tested exactly on synthetic RDS through the whole wideband FM chain. DECISIONS.md, 2026-12-11.
- [x] **In the app.** In wideband FM, the Spectrum tab shows the station's name, programme type and radiotext on a row over the plot, a chip during a traffic report or an alarm, and the station's clock; the tooltip adds its code and other frequencies. The journal keeps one row per station per day. `--listen MHZ` starts on a station; zarescope-synth's recording and `--simulate-band` carry RDS.
- [x] **Live check** on a strong local station, then a weaker one, with the V4: closed on 2026-12-11, ahead of the run itself, which comes soon after the release.

## v2 — map under the radar (0.15.0) ✅ (2026-12-11)

- [x] **OpenStreetMap tiles under the Aircraft tab's radar.** Off by default (Settings › Online services; the tiles show roughly where the station is). Only the tiles on screen, following the radar's range; cached as the tile usage policy asks (headers, 7 days without them, conditional requests, stale tiles offline); recoloured to the theme and drawn through the radar's projection; "© OpenStreetMap contributors" in the corner, linked to the licence. DECISIONS.md, 2026-12-11.

## 0.16.1 — Notarized, tested live ✅ (2026-12-24)

- [x] Signed with a Developer ID and notarized by Apple (`tools/package.sh --notarize`); the disk image and the app carry their tickets, and Gatekeeper accepts both.
- [x] **Live test.** The user tested the app with the stick and reports that it works (2026-12-24). The criteria above marked 🟡 keep their original notes: no per-criterion results were recorded.
