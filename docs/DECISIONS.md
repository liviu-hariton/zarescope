# Decisions

Architecture choices and notable trade-offs, newest last. Each entry gives the date, the decision, the reason and the alternatives that were turned down.

## 2026-11-11 — The development receiver is the RTL-SDR Blog V3; the code assumes no model

- **Decision.** Support any RTL2832U dongle that librtlsdr supports. The tuner is detected at run time, and nothing depends on a specific model. The RTL-SDR Blog V3 (R820T2, 1 ppm TCXO) is the reference for development.
- **Why.** The RTL-SDR Blog V4 is end-of-life: its R828D tuner is no longer made, and the last stock has been used. Its successor, the V4 Lite (R828S), is not reliably available yet and needs a newer driver. The V3 is what RTL-SDR Blog itself recommends in the meantime. Its weaknesses (HF reception, filtering, heat) don't affect FM, airband, ADS-B or Meteor at 137 MHz.
- **Rejected.** Waiting for the V4 Lite. Requiring a V4.

## 2026-11-11 — No CI; every check runs locally

- **Decision.** There is no GitHub Actions workflow. Build, tests and formatting are verified on the development Mac before each commit. `-Werror` is on for every local build of our own code (`ZARESCOPE_WERROR`, default `ON`).
- **Why.** This follows Obdaryn. A single developer on a single platform gets nothing from CI that a local `ctest` doesn't already give. Turning `-Werror` on locally keeps the code as strict as CI would.
- **Rejected.** A macOS arm64 runner on GitHub Actions (the original M0 plan).

## 2026-11-11 — Dependencies are pinned archives with SHA-256 hashes

- **Decision.** `FetchContent` downloads release archives by URL, each with `URL_HASH SHA256=…`. This covers GLFW 3.5.1, Dear ImGui 1.93.0-docking, nlohmann/json 3.12.0 and doctest 2.5.3.
- **Why.** Builds are reproducible, and a tampered or changed archive fails the build. Tags can move; a hash can't.
- **Rejected.**
  - Git tags via `GIT_TAG`: slower, and a tag can be moved.
  - Homebrew packages: versions drift, and Linux and Windows wouldn't follow.
  - Vendoring the sources into the repo: noise in diffs.

## 2026-11-11 — Dear ImGui on Metal through a Renderer interface

- **Decision.**
  - The platform layer exposes `platform::Renderer`. `renderFrame()` takes a callback that runs the whole ImGui frame.
  - The macOS implementation uses a `CAMetalLayer` on the GLFW window's content view, following ImGui's `example_glfw_metal`.
  - Objective-C++ is compiled with ARC, only under `src/platform/macos`.
- **Why.**
  - OpenGL is deprecated on macOS.
  - The callback lets the renderer wrap the frame in an `@autoreleasepool` and skip it when the window is minimised, without the app knowing about Metal.
  - A port adds a Vulkan or OpenGL `Renderer` and changes nothing else.
- **Rejected.**
  - OpenGL 3.2 core: deprecated, and would need a later rewrite.
  - Making the app call `ImGui_ImplMetal_*` directly: this puts Apple code outside `src/platform`.

## 2026-11-11 — Design tokens are loaded at run time and validated

- **Decision.**
  - The app reads `zarescope.tokens.json` from the bundle at start-up, through `DesignTokens`, which has no ImGui dependency.
  - Start-up stops if the file breaks a rule: a missing section, a bad hex value, a token in only one theme, an ImGui mapping to an unknown token, or a LUT that isn't 256 entries.
  - ImGuiCol entries newer than the token file (CheckboxSelectedBg, InputTextCursor, TabDimmedSelectedOverline, DockingPreview, DockingEmptyBg, TextLink, TreeLines, DragDropTargetBg, UnsavedMarker) borrow the token of their closest neighbour, listed in `ImGuiTheme.cpp`.
- **Why.**
  - The token file stays the only place colours are defined, as the design system requires.
  - Validating at start-up turns a typo into a clear message instead of a wrong colour on screen.
  - The fallbacks keep the design package unchanged. A test fails if a future ImGui adds a slot with no colour.
- **Rejected.**
  - Generating C++ from the JSON at build time: one more tool, and the data is tiny.
  - Hard-coding a C++ palette: two sources of truth.
  - Editing the design package's token file to add the new slots: it belongs to the design package and is versioned with it.

## 2026-11-11 — Fonts: dynamic glyphs, JetBrains Mono NL, thin spaces from Inter

- **Decision.**
  - Load each TTF once, with no fixed size and no glyph ranges; Dear ImGui ≥ 1.92 rasterizes glyphs on demand at the drawn size and density.
  - Use the NL (no ligatures) cut of JetBrains Mono.
  - Merge U+2009 (thin space) and U+202F (narrow no-break space) from Inter of the same weight into each mono font.
- **Why.**
  - Glyphs:
    - DESIGN.md's "load at size × scale and set FontGlobalScale = 1/scale" applies to ImGui before 1.92; 1.92 handles Retina density itself.
    - Romanian Ș ș Ț ț are picked up the first time they appear.
  - Ligatures add nothing for numbers and could join characters like `->`.
  - JetBrains Mono has no thin spaces, and the frequency format `137.900 000 MHz` needs one. The glyph test caught this.
- **Rejected.**
  - Fixed-size atlases per role: blurry on Retina and more memory.
  - Drawing the frequency gap as a manual offset: every number format would need its own workaround.

## 2026-11-11 — The logo is drawn with vector primitives

- **Decision.** `LogoMark` draws the Polar Sky symbol with `ImDrawList` circles, Bézier curves and dots. The geometry is copied from `design/brand/logo/symbol-*.svg`, and the drawing switches from the full to the small version below 40 px, as the brand rules say. The knockout gap is drawn as a disc in the surface colour.
- **Why.** The logo stays sharp at any size and density without an SVG rasterizer. Two shapes don't justify a new dependency.
- **Rejected.**
  - nanosvg: worth adding when the 12 line icons arrive (M1); revisit then.
  - PNG textures: blurry when scaled.

## 2026-11-11 — Local time without the C++20 time-zone database

- **Decision.** UTC is formatted with `std::format` on `sys_time`. Local time uses `std::localtime`, called only from the UI thread.
- **Why.** Apple's libc++ does not ship `std::chrono::zoned_time` / `current_zone()`. `std::localtime` exists on every platform.
- **Rejected.**
  - Platform code for one clock.
  - Howard Hinnant's `date` library: a dependency for one line.

## 2026-11-11 — Apple Silicon only, macOS 14 and later

- **Decision.** `CMAKE_OSX_ARCHITECTURES=arm64`, `CMAKE_OSX_DEPLOYMENT_TARGET=14.0`.
- **Why.** The v1 target is Apple Silicon. macOS 14 covers every Apple Silicon Mac that is still updated and allows `std::format`.
- **Rejected.** A universal binary: no Intel Mac to test on.

## 2026-11-11 — The development stick is an RTL-SDR Blog V4

- **Decision.** The stick bought for development is an RTL-SDR Blog V4 (R828D). It hasn't arrived yet; its authenticity is checked on arrival. The code still assumes no model, and the V3 stays the recommendation for users, because the V4 is out of production.
- **Why.** A V4 turned up for sale after the end-of-life notice. The V4 needs the RTL-SDR Blog fork of librtlsdr, which the brief already requires.
- **Rejected.** Changing the reference stick in the code: the earlier "assume no model" decision covers both.

## 2026-11-11 — libusb is built from source, not taken from Homebrew

- **Decision.** Build libusb 1.0.30 statically through the libusb project's own CMake build (libusb-cmake v1.0.30-0), pinned by hash.
- **Why.** Homebrew's static `libusb-1.0.a` targets the newest macOS only (the linker warned "built for macOS 26, linking for 14"). A bundle carrying it could fail on older Macs, which would break M7's acceptance. Building it ourselves also removes a Homebrew dependency.
- **Rejected.**
  - Homebrew's dylib: the same minimum-version problem, plus bundling.
  - Raising the deployment target: excludes users for no reason.

## 2026-11-11 — The receive chain: blocks, queues and threads

- **Decision.**
  - **Blocks and queues:**
    - Blocks are 64 KiB (32 768 complex samples, 13.7 ms at 2.4 MS/s), a multiple of librtlsdr's 512-byte USB granularity.
    - Source → DSP uses a 128-slot SPSC queue (about 1.7 s of slack).
    - DSP → UI uses a 64-slot queue of rows, plus a triple buffer for the trace.
  - **Threads:**
    - A control thread runs every librtlsdr control call.
    - The recorder has its own writer thread.
  - **Tuning coalesces:** only the newest requested frequency is sent.
- **Why.**
  - **Hand-offs:** SPSC queues and a triple buffer need neither locks nor allocation, as the sample path requires (ARCHITECTURE.md).
  - **Slack:** 1.7 s absorbs a busy DSP thread or a slow frame without dropping samples.
  - **USB calls:** control transfers take milliseconds to tens of milliseconds, so they must not run on the UI thread.
  - **Disk:** a stalled disk must not stall the DSP chain.
  - **Retunes:** scrolling over the frequency would otherwise queue dozens of USB retunes.
- **Rejected.**
  - A mutex-protected ring: contention on the hot path.
  - Writing recordings on the DSP thread: one slow write would drop samples.

## 2026-11-11 — A retune ends a recording

- **Decision.** If a block arrives with a different frequency or sample rate than the recording's, the recording ends there, and the UI says so.
- **Why.** A `.cu8` file has one sidecar, so one frequency and one rate. Splitting into several files silently would surprise; mixing frequencies in one file would corrupt it for SatDump (M5).
- **Rejected.**
  - Refusing to tune while recording: it blocks the user for a reason they can't see.
  - Splitting into numbered files.

## 2026-11-11 — The waterfall uses Dear ImGui's user textures

- **Decision.**
  - **Texture:** the waterfall is a 2048 × 1024 RGBA ring texture, an `ImTextureData` registered with `ImGui::RegisterUserTexture`.
  - **Uploads:** each new row is uploaded alone with `ImTextureDataQueueUpload`, and the renderer backend (Metal today) updates the GPU copy.
  - **Resampling:** FFT bins are max-resampled to 2048 columns.
  - **Storage:** levels are stored at that width so a range change can repaint.
- **Why.**
  - The waterfall needs no graphics-API code, so a port only needs a `Renderer`.
  - One-row uploads keep the GPU traffic at 8 KB per row.
  - Max-resampling keeps narrow carriers visible at any FFT size.
- **Risk.** `RegisterUserTexture` is marked experimental in ImGui 1.93. If it changes, the fallback is a small `TextureUploader` in `src/platform`.
- **Rejected.**
  - A Metal texture managed by hand: platform code in the UI.
  - Re-uploading the whole texture each frame: 8 MB per frame.

## 2026-11-11 — The spectrum uses ImPlot for the plot, with hand-drawn axes

- **Decision.**
  - ImPlot draws the trace (shaded fill and line), the grid and the plot area. Its tick labels are turned off.
  - The dBFS labels, the frequency axis under the waterfall and the time labels are drawn by `SpectrumView`.
  - ImPlot's colours come from tokens (`PlotTheme.cpp`).
- **Why.** The spectrum and waterfall must share exact pixel columns, and the design puts the frequency axis below the waterfall. ImPlot's own axis gutter would shift the plot against the waterfall.
- **Rejected.** Drawing the spectrum entirely by hand: ImPlot is the stack's choice (DEPENDENCIES.md) and handles lines and fills well.

## 2026-11-11 — The level range fits the signal at first

- **Decision.** The first trace of each new source sets the waterfall's dBFS range:
  - the floor 10 dB under the noise (its 20th percentile);
  - the ceiling 5 dB over the strongest signal;
  - both on 5-dB steps, at least 30 dB apart.

  "Fit to signal" redoes it on demand. Retuning keeps the user's range.
- **Why.** The design's default of −120…−20 dBFS suits no real stick. With an 8-bit RTL-SDR the noise per bin sits around −80 to −90 dBFS, so the default showed bright blue noise and a heavy fill.
- **Rejected.**
  - A fixed range tuned to one stick.
  - Continuous automatic ranging: the picture would breathe.

## 2026-11-11 — Hardware tests are a separate executable

- **Decision.** Tests that need a stick are named `[hardware] …` and built as `zarescope_hardware_tests`, which CTest doesn't run.
- **Why.** `ctest` must pass on any machine without hardware, and a separate binary can't be run by accident.
- **Rejected.** Excluding test cases by doctest filter in CTest: easy to get wrong silently.

## 2026-11-11 — Listening: the VFO moves, the stick retunes only when it must

- **Decision.**
  - The frequency display, clicks and the scroll wheel move a VFO inside the captured span.
  - The stick retunes only when the VFO leaves the span (minus a margin), and then lands an eighth of the span off centre.
  - In a recording the VFO is clamped to the captured span.
- **Why.**
  - Retuning is a USB transaction and resets the waterfall; moving within the span is free.
  - The RTL-SDR has a DC spike at the centre, so a station there would sit on it.
  - Moving the VFO makes recordings listenable station by station.
- **Rejected.** Always retuning so the VFO is at the centre (the SDR# "centre tuning" mode): the DC spike, and a waterfall that resets on every step.

## 2026-11-11 — The audio chain decimates in stages and resamples last

- **Decision.**
  - **Channel rate.** Decimate by integer factors of at most 8 down to a channel rate (WFM ≥ 200 kHz, NFM and AM ≥ 24 kHz), with one windowed-sinc low-pass per stage.
  - **Audio.** After demodulation, a low-pass at 15 kHz (WFM) or 4 kHz (voice), then Catmull-Rom resampling to the sound card's own rate.
- **Why.**
  - Short filters per stage cost about 2.5 % of a core for WFM at 2.4 MS/s, against roughly 6× more for one long filter.
  - Resampling last adapts to any sound card rate (44.1, 48, 96 kHz) and any capture rate (2.048 MS/s isn't a multiple of 48 kHz).
- **Rejected.**
  - A polyphase rational resampler: more code for no audible gain at these bandwidths.
  - Asking the sound card for 48 kHz: macOS would resample anyway.

## 2026-11-11 — Sound through miniaudio, with latency bounded in the ring

- **Decision.**
  - Sound goes through miniaudio's default playback device (mono, float, native rate), fed by a lock-free ring.
  - When more than 150 ms are waiting, the audio callback skips the oldest samples. When the ring runs dry, it plays silence.
  - The device opens the first time a mode is chosen, on the control thread.
- **Why.**
  - The stick's clock and the sound card's never agree, so the fill drifts; skipping keeps the delay between waterfall and sound short.
  - Opening lazily means the app never holds the sound device unless asked to.
- **Rejected.** Adaptive resampling to track the clock drift: better, but more complex. It is worth revisiting if the skips become audible.

## 2026-11-11 — ADS-B decoding: our own decoder, at 2 MS/s

- **Decision.**
  - The Mode S demodulator and decoder are Zarescope's own (M3), using the classic 2 MS/s method: two samples per bit, comparing the halves of each microsecond.
  - Decoding runs on the DSP thread whenever the source is at 2 MS/s with 1090 MHz within 250 kHz of the centre.
  - The ADS-B preset sets that up.
- **Why.**
  - At 2 MS/s each 0.5 µs pulse is one sample, so the method needs no interpolation.
  - It is well documented and cheap.
  - Tying decoding to the source's setup means recordings decode too.
- **Rejected.**
  - Embedding readsb: its licence is compatible, but the brief asks for our own decoder.
  - 2.4 MS/s with phase tracking: better weak-signal performance, worth adding later.

## 2026-11-11 — Aircraft age by arrival time

- **Decision.** The UI hands messages to the `AircraftStore` stamped with the time they arrived, not the samples' timestamp.
- **Why.** A replayed recording carries its original times, so expiry would remove every aircraft on arrival. Live, the two times are the same.
- **Rejected.** A replay clock in the store: more state for no visible gain.

## 2026-11-11 — Orbits with dnwrnr/sgp4, TLEs from CelesTrak

- **Decision.**
  - **Propagation.** dnwrnr/sgp4 3.0 (Apache-2.0), pinned.
  - **Downloads.** TLEs are fetched one satellite at a time from `gp.php?CATNR=<id>&FORMAT=TLE`, with the system's libcurl:
    - at most every 12 h per satellite;
    - HTTPS only;
    - answers capped at 16 KiB;
    - an identifiable User-Agent;
    - cached as JSON with the fetch time.
  - **Validation.** A TLE is accepted only when its checksums pass and SGP4 can initialise on it.
- **Why.**
  - The brief names that library, and it implements Vallado's 2006 SGP4. Our test reproduces Vallado's verification values to the metre.
  - CelesTrak's policy asks for low request rates and an identifiable client.
  - TLEs from the network are untrusted, so they are validated before the predictor uses them.
- **Rejected.**
  - Fetching the whole "weather" group: more data than two satellites need.
  - Space-Track: it requires an account.

## 2026-11-11 — Pass prediction: scan, bisect, golden-section

- **Decision.**
  - Scan elevation in 30-s steps and bisect each horizon crossing to 1 s.
  - Find the culmination by golden-section search, and drop passes under the minimum elevation.
  - Stop a day past the window at most.
- **Why.**
  - A LEO pass lasts minutes, so 30-s steps can't skip one, and bisection makes AOS and LOS exact.
  - Elevation has one maximum per pass.
  - The hard stop protects against orbits that never set.
- **Rejected.** Analytic pass prediction: fragile with real TLEs, and this costs a few milliseconds per satellite per 48 h on the worker.

## 2026-11-11 — The tabs show without a receiver

- **Decision.** Spectrum, Aircraft and Satellites are always reachable. Without a source, Spectrum and Aircraft show the empty state; Satellites works fully.
- **Why.** Pass prediction needs only a station and TLEs. Planning a Meteor pass shouldn't require plugging in the stick first.

## 2026-11-12 — SatDump 1.2.2's command line, checked on the machine

- **Decision.** Decoding runs `satdump meteor_m2-x_lrpt baseband <file.cu8> <output dir> --samplerate <S/s> --baseband_format cu8 --dc_block`. The pipeline and `--dc_block` come from the catalog.
- **Checked.**
  - `satdump --help` prints the usage `satdump [pipeline_id] [input_level] [input_file] [output_file_or_directory]` and the options `--samplerate`, `--baseband_format [cf32/cs16/cs8/cu8]`, `--dc_block` and `--iq_swap`.
  - `Resources/pipelines/Meteor-M.json` in the app bundle defines `meteor_m2-x_lrpt` ("METEOR M2-x LRPT 72k", 137.9 MHz primary, 137.1 MHz backup, default 1 MS/s) and `meteor_m2-x_lrpt_80k`.
  - A run on noise: exit code 0 even with nothing decoded. The output folder holds `meteor_m2-x_lrpt.cadu`, `MSU-MR/product.cbor`, `dataset.json` and `telemetry.json`; images appear as PNGs under `MSU-MR/`.
  - The Homebrew link `/opt/homebrew/bin/satdump` fails ("Couldn't load config file"). SatDump finds its resources through the path it was started by, so the real binary inside `SatDump.app` must be run.
- **Consequences.**
  - Success means "at least one PNG came out", not the exit code.
  - Links are resolved (`std::filesystem::canonical`) before running SatDump.
  - Recordings are given to SatDump as they are (`cu8`); there is no conversion.
- **Rejected.** SatDump's live mode, which would take the stick from us. In v1 SatDump runs on our file after LOS (ARCHITECTURE.md).

## 2026-11-12 — Pass recordings: 1.024 MS/s, on the downlink frequency, AGC when we open the stick

- **Decision.** Recordings run at 1.024 MS/s (`recordSampleRateSps`), with the stick tuned exactly to the catalog frequency.
- **Why.**
  - **Sample rate.** SatDump's pipeline defaults to 1 MS/s. The RTL2832U makes 1.024 MS/s exactly (28.8 MHz / 28.125), while 1 MS/s is approximated. Either rate is far above the 72 k symbols/s OQPSK signal's ~120 kHz.
  - **Tuning.** SatDump expects the signal centred. `--dc_block` removes the RTL-SDR's DC spike under it.
  - **Gain.** The user's gain is kept if a stick was already open. Otherwise the tuner's AGC is used (no gain setting exists before M6).
- **Size.** 2 MB/s, about 1.8 GB for a 15-min pass. The free space is checked before recording, with a 512 MiB margin.
- **Rejected.** Tuning off-centre to dodge the DC spike: SatDump would then need a frequency shift we can't pass on its command line.

## 2026-11-12 — After a decode: images kept, baseband deleted

- **Decision.** The PNGs, `satdump.log` and `pass.json` go to `products/<YYYY-MM-DD_HHMMZ>_<satellite>/`. SatDump's scratch folder is deleted. The baseband is deleted when images came out and kept when none did.
- **Why.** Unattended, a day of passes would fill about 10 GB with recordings nobody needs once decoded. A failed pass is worth keeping for another try.
- **Rejected.** Keeping everything. That will be a Settings option (`AutomationConfig::keepBaseband`, M6).

## 2026-11-12 — The pass automation runs on the UI thread's frame and only posts commands

- **Decision.** `PassAutomation::update(now, passes)` is called every frame. It reads statuses and posts commands; SatDump runs on the runner's own thread.
- **Why.**
  - The receiver's commands already return at once, so nothing new has to be synchronised.
  - The time comes in as a parameter, so tests drive a whole pass with a fake clock.
  - The idle loop still wakes four times a second, and App Nap is held off while automatic recording is on, so passes start within a fraction of a second.
- **Rejected.** A scheduler thread of its own, which would need locking around the receiver and the arbiter for no gain.

## 2026-11-12 — One events table for the journal, versioned with user_version

- **Decision.** The journal is one SQLite table of events with a `kind`. Rows with a `key` are updated in place: one aircraft per UTC day. The schema version lives in `PRAGMA user_version`. Migrations are an append-only list, each applied in a transaction, and a file from a newer Zarescope is refused untouched.
- **Why.** Every event the brief lists has a time, a title, a detail line and maybe a file; anything else fits a JSON `data` column. One table keeps filtering and export simple.
- **Rejected.**
  - A table per kind: more joins and migrations for the same queries.
  - The `aircraft_days` aggregate as its own table: the keyed row does the same job.

## 2026-11-12 — Settings are forgiving and written off the UI thread

- **Decision.**
  - `settings.json` is read once at start-up. A missing, invalid or out-of-range value keeps its default, with a warning on stderr; the app never refuses to start over it.
  - Changes are saved from the frame loop when the settings differ from the last saved copy. A worker thread writes the latest copy to a temporary file and renames it over the old one.
  - Command-line choices (`--theme`, `--station`) are remembered like any other change.
- **Why.** A crash or power cut mid-write leaves either the old file or the new one, never half of each. The UI never waits on the disk.

## 2026-11-12 — The data folder changes after a restart

- **Decision.** Recordings, products, the TLE cache and the journal live in the data folder: the default (Application Support) or the one chosen in Settings. A change takes effect on the next start. `settings.json` itself always stays in Application Support.
- **Why.** Moving an open journal, a recording in progress and the TLE cache under running threads is risky for little benefit.
- **Rejected.** Moving the existing files automatically: the user decides what to carry over.

## 2026-11-12 — Discovery is a tab, and the first run opens on it

- **Decision.** Discover is the first tab. A new user lands on it (`discoverySeen` in the settings); later runs open on Spectrum.
- **Why.**
  - It stays reachable after the first run, which a one-off dialog wouldn't.
  - It ticks its steps off from the app's real state (location set, receiver running), so it doubles as a checklist.
  - Its texts live in the string table, not in `presets.json`, so they are translated with everything else.

## 2026-11-12 — Packaging: ad-hoc signature with the hardened runtime, notarization on hold

- **Decision.** `tools/package.sh` builds Release in `build-release/`, strips local symbols, and signs the bundle ad hoc (`codesign --sign - --options runtime`). It then checks the result and makes a `.zip` (ditto) and a `.dmg`. Developer ID signing and notarization are on hold, as the user decided on 2026-11-12. `docs/RELEASE.md` has the steps for later.
- **Why.**
  - Everything is static or part of macOS, so the bundle needs no embedding or RPATH work.
  - The hardened runtime now means notarization later only changes the signing identity.
  - Ad hoc is enough for the user's own Macs, after Gatekeeper's one-time confirmation.
- **Rejected.**
  - CPack: a few lines of shell show each step plainly and check the result.
  - A universal (x86_64) build: the target is Apple Silicon.

## 2026-11-12 — A bigger type scale, and a Text size setting that scales everything

- **Decision.**
  - **Type scale.** Every role moved up one step: body 13 → 15, label 12 → 14, caption 11 → 12, heading 15 → 17, mono data 13 → 14. Controls went 32 → 36, rows 36/40 → 40/44, the side panel 380 → 420, and the minimum window 1120 → 1200 wide.
  - **Text size.** Settings › Text size (Standard / Large / Larger) draws the whole interface at 100 / 110 / 120 %.
  - **How it scales.** Before each frame, Dear ImGui is told the window is that much smaller and its pixels that much denser. Mouse positions are converted to match, and input trickling is off so each is converted once.
- **Why.**
  - The user found the text too small and hard to read.
  - Scaling at the display level keeps every proportion: text, controls, spacing, plots and the waterfall.
  - ImGui 1.92+ rasterizes glyphs at the framebuffer density, so text stays sharp instead of being stretched.
  - Larger is capped at 120 % so the minimum window (1440 points) still fits a 13-inch MacBook Air's default resolution.
- **Rejected.**
  - Scaling only the fonts (`FontScaleMain`): controls and spacing would no longer fit their text.
  - Multiplying every size in the code: easy to miss one, and every new view would have to remember.

## 2026-11-12 — "Use my current location" through Core Location

- **Decision.** Settings › Station has a button that asks macOS for one location fix.
  - **Precision.** Core Location is Wi-Fi based, usually within tens of metres.
  - **Result.** It fills latitude, longitude and, when the fix has it, the altitude, and applies them at once.
  - **Plumbing.** `platform::LocationFinder` calls back exactly once: a fix, permission denied, Location Services off, a failure, or no fix within 30 s.
  - **Permissions.** The prompt text is in the Info.plist. The packaged app carries the `com.apple.security.personal-information.location` entitlement, which the hardened runtime requires.
- **Why.** Typing coordinates is the step new users stumble on. Core Location is precise, needs no network service of ours, and keeps the location on the Mac.
- **Rejected.** An IP geolocation web service: it sends the user's IP to a third party and is only city-level accurate (often 10–50 km off), which matters for aircraft distances.

## 2026-11-12 — A native menu bar, the user guide in Markdown, About as a modal

- **Decision.**
  - **Menu bar.** The menu bar is a real NSMenu (`platform::AppMenu`), built from plain data (`ui::buildMenus`); GLFW's default menu is turned off (`GLFW_COCOA_MENUBAR`).
    - Commands come back as numbers, and `MainWindow` runs them on its next frame.
    - `validateMenuItem:` reads a per-frame state, so items are enabled, checked and retitled when a menu opens.
    - Edit commands reach the focused text field as ⌘-key presses: down on one frame, up on the next.
  - **User guide.** It lives in `resources/help/guide.en.md` and `guide.ro.md`, a small Markdown subset parsed by `ui::parseGuide`. A test keeps the two languages' sections, order and ids in step.
  - **About.** The About window is a Dear ImGui modal in the app's own style.
- **Why.**
  - The menu bar is what Mac users look for. Shortcuts are found there, and AppKit routes ⌘-keys to it before the window sees them.
  - A guide of some three thousand words doesn't belong in the string table row by row. Markdown files can be read and reviewed on GitHub as they are, and the same file is the document (`docs/USER_GUIDE.md` points to it).
  - The modal keeps About consistent with the rest of the design.
- **Rejected.**
  - Qt or another toolkit for these windows: the project avoids heavy dependencies (DEPENDENCIES.md), and the app stays a 3 MB bundle.
  - The standard `orderFrontStandardAboutPanel`: it can't show the receive-only note or Copy version info in our style.
  - A second native window for Help: Dear ImGui here draws into one window.

## 2026-11-12 — The website: Astro, static, the app's design system, "the horizon line"

- **Decision.** zarescope.eu is a static Astro site in `site/`, the same setup as obdaryn.eu.
  - **Languages.** English at `/`, Romanian at `/ro/`.
  - **Pages.** Home, Download, Guide, Privacy and the 404.
  - **Look.** The app's tokens: dark by default, light when the visitor's system or the theme button asks.
  - **Fonts.** Inter and JetBrains Mono, served from the site.
  - **Home page.** It opens on "the horizon line", chosen by the user from three dealt structures. A Meteor-M pass arcs over a horizon, aircraft cross, and a live waterfall in the Zare Deep ramp shows FM stations below it. The scene is labelled as an illustration.
  - **Sources.** The version comes from `CMakeLists.txt`, the guide from `resources/help`, the waterfall colours from the tokens.
- **Why.**
  - The audience the user chose is curious newcomers, so the first screen shows what they could receive, not the software.
  - Reading the facts from the repo keeps the site and the app from drifting apart.
- **Rejected.**
  - A headline beside a floating screenshot: the category default.
  - Hosted fonts or analytics: no third-party requests (PRODUCT.md).

## 2026-11-12 — An update check that only asks for a version number, and is off by default

- **Decision.** Zarescope can ask `https://zarescope.eu/latest.json` whether a newer version exists.
  - **Off by default.** The daily check runs only after the user turns it on (Settings › Updates). Check for Updates… in the Zarescope menu, or Check now in Settings, asks at once.
  - **What it asks.** One HTTPS GET with the app's usual User-Agent (`Zarescope/<version> (+https://zarescope.eu)`), at most 4 KB read, nothing about the user, the station or the receiver.
  - **What it does with the answer.** It compares the version number, and that is all. A newer one lights a pill in the status bar and a line in About. Both open the download page, whose address is fixed in the app. Nothing is downloaded or installed.
  - **Timing.** At most once a day when a check gets through, 10 s after start-up at the earliest; a failed automatic check is retried an hour later, silently. A check the user asks for always runs and reports its outcome in a banner.
  - **The file.** The website build writes it from `CMakeLists.txt`, so it moves with the site, which is deployed after the release exists (docs/RELEASE.md).
- **Why.** The app isn't in an app store and has no other way to tell people a fix is out. Obdaryn does the same. The privacy page says exactly what is sent.
- **Rejected.**
  - The GitHub releases API: a third party sees every check, the answer is large, and it has rate limits.
  - Sparkle (automatic download and install): it needs a Developer ID-signed, notarized app and an appcast to serve. Too much for an ad-hoc signed app whose users install from a disk image.
  - On by default: an app that receives must not call home unasked.

## 2026-11-12 — A Units setting: metric by default, aviation and imperial on request

- **Decision.** Settings › Units chooses how altitudes, speeds and distances are shown.
  - **Metric** (the default): m, km/h, km.
  - **Aviation:** ft, kt, NM, as ADS-B sends them and as pilots and air traffic control use them.
  - **Imperial:** ft, mph, mi.
  - **Display only.** Decoders, `settings.json` and the journal keep their units (`altitudeFt`, `groundSpeedKt`, km, `altitudeM`); `ui/Units` converts at the last step. The station's altitude is stored in metres and edited in the chosen unit, written back only when the field changes, so switching units never rounds it.
  - **Radar.** Range choices are round numbers in each unit, divisible by 4 so the quarter rings get whole-number labels, and each list reaches about 400 km.
- **Why.** Before this, the Aircraft tab mixed ft, kt and km. The main audience is newcomers in Europe, who read metres and km/h; hobbyists who follow flight trackers expect ft, kt and NM.
- **Rejected.**
  - Separate choices per quantity: three settings where one covers what people actually want.
  - Following the macOS measurement system: macOS has no "aviation" choice, and the app keeps its settings portable to Linux and Windows.
  - Aviation as the default: it matches the raw data but not what a newcomer reads.


## 2026-12-10 — Warn when the converter clips, next to the gain

- **Decision.** The DSP thread counts complex samples whose I or Q is at 0 or 255 (`dsp::ClipMeter`), in quarter-second windows.
  - **On** as soon as one window has at least 0.1 % clipped. **Off** after four windows in a row (one second) below 0.01 %, so the warning doesn't flicker while the gain comes down.
  - **Where.** A warning chip ("Overload", with the alert icon on warning/soft) right after the gain button. Its tooltip gives the clipped share, and a click opens the gain popover. The popover always shows "Clipped samples" with the live share, as a number to watch while moving the slider. When it's too high, that row becomes a warning box that says what to do. In automatic mode the box says to turn automatic gain off first.
  - **Nothing automatic.** The app never changes the gain by itself, and automatic stays the default.
- **Why.** The first live test of the V4 (kit dipole, indoors, near strong FM transmitters) showed automatic gain leaving 67–78 % of samples clipped. That spreads false signals across the spectrum and raises the floor, and a newcomer has no way to tell. At 12.5 dB nothing clipped and the stations stood 30–50 dB above the noise.
- **Rejected.**
  - A lower default gain instead of automatic: the right gain depends on the antenna and on what is nearby. A fixed default would be too low in the countryside and still too high in a city.
  - Lowering the gain automatically: it would fight the user's setting and hide the cause.
  - Hardware AGC in the RTL2832U (`rtlsdr_set_agc_mode`): it scales digitally after the ADC, so it can't prevent the clipping.
  - A peak-level meter: the share of clipped samples is what predicts false signals, and it is a number a newcomer can act on ("bring it to 0 %").

## 2026-12-10 — The ADS-B preset uses the tuner's highest gain, and gives the gain back

- **Decision.** A preset may ask for `"gain": "max"` (`docs/FORMATS.md`); the ADS-B preset does. Picking it sets the tuner's highest gain (49.6 dB on the R820T/R828D). `device::PresetGain` remembers the gain from before and puts it back when the stick leaves the preset: once the stick has been seen on 1090 MHz at that gain, tuning away (by hand, through another preset, or for a satellite pass) restores the earlier gain, automatic included.
  - **The user's choice wins.** Moving the gain by hand while on the preset ends it: the new gain stays, nothing is restored. Closing the device forgets it.
  - **Not automatic gain control.** The gain changes only because the user picked the preset, so this keeps the rule from the clipping decision above: the app never changes the gain on its own.
- **Why.** The second live ADS-B attempt (kit dipole) showed that at a manual 42.1 dB the noise at 1090 MHz stays under one converter step (−45 dBFS median); weak replies disappear in quantisation. Automatic gain gave −29 dBFS, about where dump1090 expects it, and dump1090 starts at the highest gain for the same reason. The preset used to keep whatever gain was set, often a low one picked to stop FM overload, which leaves the Aircraft tab nearly deaf. If the highest gain does clip at some location, the overload chip says so, and moving the gain by hand keeps the new value.
- **Rejected.**
  - Automatic (tuner AGC) for ADS-B: it worked in this test, but it chases strong nearby signals and gives no fixed level to compare across sessions.
  - A fixed gain value in `presets.json`: the gain steps differ between tuners, and "highest" means the same thing on all of them.
  - Leaving the highest gain in place after ADS-B: it overloads the converter near FM stations, which is where the user goes next.

## 2026-12-10 — Online services: space weather, sky check, catalog check

- **Decision.** Three free online services, each with its own switch in Settings › Online services, all through `src/online/` (pure parsers + `OnlineService`, one worker thread per service, the download handed in):
  - **Space weather** (NOAA SWPC, on by default). `noaa-scales.json` (current R/S/G) and the planetary Kp, at most every 30 minutes, cached on disk. The status bar shows `Space weather R0 S0 G0 · Kp 2.0`; when any scale is 1 or more, or Kp is 5 or more, the alert icon leads the values and both turn warning. The tooltip explains each letter and says what it means for reception.
  - **Catalog check** (SatNOGS DB, on by default). Once a day, the transmitters of each active catalog satellite. The Satellites tab says whether SatNOGS lists each catalog downlink as alive and active (within 5 kHz); if not, a warning with its icon. Other frequencies in the same band are in the tooltip. **It never changes the catalog**: SatNOGS lists 137.1 and 137.9 MHz, 72k and 80k, all as active for both Meteor-M N2-3 and N2-4, so it can't tell which one is in use.
  - **Sky check** (adsb.lol, off by default). While the Aircraft tab is open, every 5 minutes (or "Check now", at most every 30 s): the aircraft within 100 NM of the station. The station is rounded to 0.1° before it is sent. The Aircraft tab says how many adsb.lol sees and how many of those are received; aircraft only adsb.lol sees are small grey rings on the radar (no labels, a tooltip names each; never in the table, never selectable); received aircraft get their type after the callsign and their registration in the tooltip.
  - **Attribution** next to the data and in About (ODbL, CC BY-SA 4.0).
- **Why.** The second live ADS-B attempt ended in "is nothing flying, or is it my antenna?", answered only by opening Flightradar24. The sky check answers it inside the app, and gives every received aircraft a type and registration without bundling an aircraft database. Space weather explains HF days now that the V4 receives HF. The catalog check flags a Meteor frequency change before a pass is wasted.
- **Rejected.**
  - Callsign → route from adsb.lol: its `/api/0/routeset` answers 201 with an empty body. adsb.im's is used instead (next entry).
  - A bundled aircraft database (tar1090-db / Mictronics): no licence found, so it can't be redistributed in a GPL app. The sky check's `r`/`t` fields cover the aircraft that matter.
  - OpenSky Network: needs an account (OAuth) and is research/non-commercial only.
  - Updating the catalog from SatNOGS automatically: see above; the catalog stays the single source of frequencies (CLAUDE.md §5 M4).
  - The sky check on by default: it sends a location, so it waits for the user.
  - One shared worker: SatNOGS took over 30 s to answer during testing and held up the sky check.

## 2026-12-10 — Flight routes from adsb.im, over plain HTTP

- **Decision.** A fourth online service, **Flight routes** (Settings › Online services, off by default). While the Aircraft tab is open, the callsigns and positions of the aircraft on screen (received, and the sky check's) go to `http://adsb.im/api/0/routeset` in one POST, at most every 30 s, at most 50 a batch, each callsign at most once an hour; a failed batch waits 15 minutes. Answers stay in memory. The route shows in the aircraft's tooltip (`Route OTP → IST · Bucharest → Istanbul (adsb.im)`, with a note when adsb.im says it doesn't fit the position) and, when it fits, as a third line of the radar label.
- **Why.** The user asked for routes, accepting that the service may have to go later. adsb.im is the only free source found that answers (adsb.lol's copy returns nothing), and tar1090 installs use it the same way.
- **Its conditions, as adsb.im states them in its error messages** (no terms page exists): plain HTTP, a User-Agent with a contact, non-commercial use, batches at least 30 s apart. So:
  - `net::httpPost` accepts `http://` only when the caller passes `Scheme::AllowHttp`; only this service does. Everything else stays HTTPS-only.
  - The routes request names the project's public address (`hello@zarescope.eu`) in its User-Agent, never the user's.
  - It is off by default and on the privacy page: the positions of nearby aircraft reveal roughly where the station is, and they travel unencrypted.
- **If it has to go.** Delete the switch and the `kRoutesFeed` worker; nothing else depends on it.
- **Rejected.** HTTPS to adsb.im (its answer asks for HTTP); routes from the sky check's aircraft only (the received ones are the point); caching routes on disk (callsigns get reused, an hour in memory is enough).

## 2026-12-10 — Gear pages on the website

- **Decision.** zarescope.eu gets a Gear section (EN `/gear/`, RO `/ro/echipament/`): a hub with what every antenna shares (the kit, arm lengths, polarisation, placement, cable, amplifiers and filters, outdoor safety) and one page per goal: FM and air traffic, aircraft at 1090 MHz, Meteor-M at 137.9 MHz, nearby signals (PMR446, 433/868 MHz). Each page opens on a cross-section drawing of where its signal comes from and where the antenna goes, chosen by the user from three dealt structures. Dimensioned drawings sit inside the text. All words are in `site/src/i18n/gear.ts`; the drawings are inline SVG in the site's colours, so both themes work and nothing loads from elsewhere.
- **Why.** The app's Discover tab and guide say which antenna helps, but not how to set it up, where to put it and why. Beginners are the audience (PRODUCT.md), and placement does more for them than any purchase.
- **Content rules.**
  - Measurements come from RTL-SDR Blog's own guides (the dipole kit, the 137 MHz V-dipole, the V4 page), which the pages link to. The few general figures (quarter wave, radio horizon, cable loss) are rounded and said to be approximate.
  - Products are named as examples (RTL-SDR Blog, Nooelec, FlightAware), without prices or affiliate links.
  - Safety notes: the kit isn't for permanent outdoor use, lightning grounding for fixed antennas, the bias tee only into powered devices, and local rules on listening.
- **Rejected.** One long page (hard to scan for one goal); photos (none of our own, and others' can't be reused); a product comparison table (prices and stock change, and it isn't what beginners need first).

## 2026-12-11 — The scanner's band survey hops the stick across a range

- **Decision.** The scanner's first part, the band survey, builds one wide spectrum by hopping, the way rtl_power does: tune, wait for the stick to settle, average one capture, move on by 75% of the sample rate (1.8 MHz at 2.4 MS/s), and start again at the bottom. Only the flat middle of each capture is kept (the anti-alias filter rolls off towards the edges), and the few bins around each centre are dropped (the DC spike); every other sweep is shifted by half a step so those bins get measured too. The control thread does the hopping; the DSP thread throws away the first 3 blocks after each retune (the USB transfers in flight still hold older samples), averages the next 65 536 samples (64 frames of 1024 points, about 27 ms), and hands the row back. A hop takes about 70 ms, so 400–470 MHz is swept in about 3 s and the whole range of the stick (24 MHz–1.7 GHz) in about a minute.
- **What is kept.** `dsp::BandSurvey`, on the UI thread, keeps per bin the latest value, the highest value seen (bursts such as walkie-talkies and sensors are on air for moments, so a single sweep often misses them) and the noise floor of the hop it came from (the 20th percentile of its bins). Signals are runs of bins at least 10 dB over their floor, merged across small gaps. They are named from a European band plan (`resources/bandplan.json`, FORMATS.md), which also says when a band is data, digital or encrypted: those are shown, never decoded.
- **While it runs**, the waterfall, listening, ADS-B and recording pause; tuning by hand ends the survey, and stopping it tunes back. A recording can't be surveyed (it can't be retuned). For tests and demos without a stick, `SimulatedSource` is a tunable pretend stick with transmitters at absolute frequencies, some keying on and off.
- **Rejected (survey).** Running rtl_power as a separate process (it would need the stick, which the app holds, and adds a dependency); a wider FFT per hop instead of hopping (the stick sees 2.4 MHz at most); an average across sweeps instead of the peak hold (it hides short transmissions, which are most of what a beginner nearby will find).

## 2026-12-11 — The channel watch measures every channel from the waterfall's rows

- **Decision.** The scanner's second part watches a list of channels at once from one tuning, since the stick sees 2.4 MHz: the 16 PMR446 channels (200 kHz), the 69 LPD433 channels (1.7 MHz) or the marine simplex channels all fit. Nothing hops and the DSP thread does no extra work: the averaged FFT rows it already makes for the waterfall (4096 bins, about 30 a second) give each channel's power, summed over 80% of its width. `dsp::ChannelWatch`, on the UI thread, keeps a noise floor per channel (down to a quieter level in 0.15 s, up in 4 s, up in 2 minutes while on air, so a long call isn't taken for noise), calls a channel on air from 10 dB over it until it falls under 6 dB, and counts calls of at least 0.25 s. The busy channel plays: the VFO moves to it and the demodulator's squelch opens only while it is on air (its gain ramp avoids clicks). The channel is kept for 2 s after it goes quiet, as scanners do, because the reply usually comes back on the same channel; then the strongest channel on air takes over. Hold listens to one channel only, Skip never plays one (still counted), data channels (marine 70, DSC) are never played. Each call goes into the journal, one row per channel per day.
- **Where to tune.** The middle of the list if the DC spike falls clear of every channel, else a gap between two channels, else just outside the list (PMR446's channels are edge to edge, so its centre sits 10 kHz below channel 1).
- **Lists.** `resources/channels.json` (FORMATS.md) holds PMR446, LPD433 and marine. Airband has no fixed list (each airport uses its own frequencies), so Watch these on the Bands page turns the voice signals a sweep found into the list Found: those of the commonest mode that fit in one tuning, snapped to their channel grid (6.25 kHz for NFM, 8.33 kHz for AM).
- **Rejected.** Hopping from channel to channel like a hardware scanner (slow, and it misses short calls; the stick sees them all at once); a channelizer or one demodulator per channel on the DSP thread (more work and memory for what the rows already show; only one channel is heard at a time anyway); one journal row per call (a busy PMR446 channel would fill the journal).

## 2026-12-11 — The scanner's devices: rtl_433 is fed a slice of our samples, the stick is never handed over

- **Decision.** The scanner's third part lists the sensors around (weather stations, thermometers, doorbells, tyre-pressure sensors, meters) with their readings, decoded by rtl_433, which the user installs (`brew install rtl_433`; checked with 25.12). rtl_433 runs as a separate process and never opens the stick: the receiver's DSP thread cuts a narrow slice around 433.92 or 868.3 MHz (`dsp::IqTap`: shift to the middle, staged low-pass filters, decimate 2.4 MS/s by 10 to 240 kS/s, back to cu8) and `integrations::Rtl433Runner` writes it to rtl_433's input (`-r cu8:- -s <rate> -f <Hz> -F json -M level -M time:off -C si`), reading one JSON message per line from its output. A worker thread feeds it; a reader thread parses its lines. rtl_433 is started with the first slice, restarted if the sample rate changes, and retried after 5 s if it stops by itself (its last line is shown as the reason).
- **Why not the handoff planned in CLAUDE.md §4** (the stick passed to rtl_433 through `DeviceArbiter`'s External state): while rtl_433 held the stick, the spectrum, waterfall and listening would stop, and the user couldn't see what the sensors were doing. Fed our samples, rtl_433 works alongside everything else, on a recording as well as on the stick, and needs no USB access at all. The tap follows the frequency of each block, so it pauses by itself while the receiver is tuned elsewhere (a band sweep, a pass, the user) and resumes when it comes back; Listen for devices tunes so the slice lies inside the capture and clear of the DC spike (300 kHz off centre at 2.4 MS/s).
- **The slice is levelled.** rtl_433's pulse detector expects a stick at its own automatic gain, with signals near full scale: by default it ignores pulses under −12 dBFS, and lowering that limit (`-Y minlevel`, `-Y autolevel`) let noise break up even strong messages in our checks. A slice decimated from the stick at the user's gain is far quieter, so weak sensors were missed (a synthetic sensor at 15 dB SNR wasn't decoded). `IqTap` therefore scales the slice so its noise floor sits at about −22 dBFS (the 20th percentile of each block's power, followed in dB: down within 0.1 s, up over about 10 s, gain −12 to +40 dB), where rtl_433 decoded sensors down to 8–12 dB SNR. A strong sensor would then clip (rtl_433 read one at +1.3 dBFS, its SNR capped), so a peak limit lowers the gain at once when a block would pass −3 dBFS and lets it recover over about 10 s. rtl_433's "rssi" becomes relative, and the page doesn't show it.
- **What is kept.** One entry per device, keyed by rtl_433's model, subtype, channel and id, with its latest readings (rtl_433's metadata — time, frequency, levels, integrity check — kept apart), how far its last message stood above the noise, and how many were heard. In the journal: one row per device per UTC day, at the time it was first heard that day, with its latest readings and the day's messages. Nothing leaves the Mac.
- **Tests without a stick.** The simulated band now has two thermometers keyed on and off in a common 433.92 MHz format (Nexus-style PPM), so the whole chain — simulated stick, tap, real rtl_433, page — runs without hardware; the unit tests also feed the real rtl_433 synthetic bursts through a flex decoder of our own, and skip themselves when it isn't installed.
- **Rejected.** Handing the stick over (above); linking rtl_433 as a library (it is a program, GPL-2.0-or-later, with no stable library interface; running it keeps it the user's install and its decoders current); rtl_433's own rtl_tcp input fed by an rtl_tcp server of ours (more moving parts for the same samples).

## 2026-12-11 — The journal adds up a day's counts

- **Decision.** A keyed journal event can name number fields of its data (`calls` and `airtimeSeconds` for a channel, `messages` for a device) that the journal adds to the stored row's before replacing it, and a function that makes the row's detail from the totals. The app sends each call or message as 1, never a running total.
- **Why.** The counts were kept in the app's memory and written over the row, so after a restart the day's count began again at 1 while the row stayed. Adding in the journal keeps one source of truth, which survives a restart or a crash.
- **Rejected.** Reading the row back into the app at start (two copies of the same count); a separate counts table (a schema migration for three numbers); dropping the counts (they are what the rows are for).

## 2026-12-11 — RDS: what an FM station says about itself

- **Decision.** In wideband FM, a decoder of our own (`src/decoders/rds`) reads the station's RDS from the demodulated multiplex, before de-emphasis, and the Spectrum tab shows its name, programme type and radiotext on a row over the plot, with a chip during a traffic report or an alarm and the station's own clock. The journal keeps one row per station per UTC day (key: day, frequency and PI code), with the latest radiotext. `--listen MHZ` starts in wideband FM on a frequency, for tests and demonstrations.
- **How.** Following IEC 62106 (and the redsea decoder as a reference, not linked): the 57 kHz subcarrier is shifted to 0 Hz and filtered to 2.6 kHz at about 16 kS/s; a slow AGC, a Costas loop for the carrier, a one-symbol matched filter and Gardner timing recover the 2375 baud biphase symbols; pairs of symbols become bits (the pairing chosen by which phase carries more energy), then differential decoding gives the 1187.5 bit/s stream. Blocks are found by their offset words' syndromes; once three agree, the decoder stays in sync until more than 42 of the last 50 blocks fail. Bursts of 1 or 2 bits are corrected by a syndrome table; block C' is tried only when block B announces a version B group, which halves the wrong corrections (a test keeps them under 8 % of random 3-bit errors; measured 4 %).
- **What is shown.** Groups 0A/0B (name, traffic flags, other frequencies), 2A/2B (radiotext) and 4A (clock). A name or text shows only once every segment has arrived since the last change, so a half-received name never flickers; the station counts as heard once its PI code has been seen twice. Characters use RDS's own table (it has ş, â and î but no ă or ţ; a station's name is shown as it is sent). TMC (group 8A) is ignored: it is sometimes encrypted, and the rule is never to decode what is private.
- **Tests without a stick.** `SignalGenerator` adds a 19 kHz pilot and an RDS subcarrier to a carrier, zarescope-synth's 99.1 and 99.6 MHz stations and three of the simulated band's stations carry RDS, and the tests decode it exactly through the whole chain (2.4 MS/s, 300 kHz offset), with 80 ppm of clock error and at a weak level.
- **Rejected.** Linking redsea (a program, with its own dependencies; the decoder is a few hundred lines); decoding TMC; showing partial names (they flicker on a weak station); a separate page for RDS (it belongs where one listens).

## 2026-12-11 — A map under the radar, from OpenStreetMap

- **Decision.** With a new switch in Settings › Online services (off by default), the Aircraft tab's radar lies on OpenStreetMap's standard tiles from `https://tile.openstreetmap.org/{z}/{x}/{y}.png`. The map follows the radar's automatic range: no panning or zooming of its own, only the tiles on screen are asked for, nearest the station first, two downloads at most at once. Tiles are cached in `online_cache/tiles/` as the server's headers say (Cache-Control, else Expires, else 7 days), checked again with If-None-Match / If-Modified-Since once stale, and a stale tile is still shown when the network is down. The tile address is a setting (`mapTileUrl`, settings.json only), so it can change without a release.
- **Why these rules.** OSM's tile usage policy (read 2026-12-11): a User-Agent that names the app (ours: `Zarescope/<version> (+https://zarescope.eu)`), the attribution on the map, honouring the cache headers with 7 days as the floor when there are none, no bulk downloads, prefetching or offline packs, the one hostname without a/b/c subdomains, and the address not hard-wired. A view at the radar's ranges takes 9–20 tiles (16 around Bucharest at 300 km), downloaded once a day at most.
- **Privacy.** The tiles around the station tell the tile server roughly where it is. So the switch is off by default, its note in Settings says so, and the website's privacy page lists it.
- **Look.** Each tile is recoloured to the theme (its darkness mixes bg/surface towards text/disabled, at 0.8), so the map stays under the rings and aircraft; the rings and axes step up to border/input while it's on. Tiles are drawn in 4 × 4 pieces whose corners go through the radar's own projection (distance and bearing from the station), so coastlines meet the rings exactly; the radar is azimuthal and the tiles Web Mercator, and over 300 km the two would otherwise drift apart by several kilometres. "© OpenStreetMap contributors" sits in the bottom-right corner, always visible, a link to the licence.
- **PNG decoding.** stb_image (MIT or public domain, one file, on every platform), PNG only, from memory.
- **Rejected.** Another tile provider (dark styles exist, but each has its own terms and keys; OSM's are public and fit); vector tiles (a renderer to write); tinting by the GPU alone (ImGui can only multiply colours, which can't turn a light map dark); panning and zooming (more tiles, and the radar's range already follows the aircraft); a separate map tab (the map is there to place the aircraft).

## 2026-12-11 — A page of antennas to build, with prices

- **Decision.** The website's Gear section gets a build page (EN `/gear/build/`, RO `/ro/echipament/construieste/`), linked under the hub's goals and from each goal page's antenna section: a 1090 MHz ground plane (with lengths for the other bands), a V-dipole that stays outdoors, a discone and a QFH. Each has a dimensioned drawing, a parts list, numbered steps and a check in Zarescope; the page opens on a plate of the four in place. The parts are DIY-store and electronics-shop items, chosen so nothing has to be ordered from abroad.
- **Prices, an exception to the gear rule above.** The user asked for them. Each part carries a range in lei (Romanian shops, December 2026) in `buildParts`, once; Romanian shows lei and names the shops (Dedeman, eMAG, Conex Electronic), English shows euros at about 5 lei each and names only the kind of shop, and says where the prices come from. Totals are computed from the same list, so they can't disagree with it. Prices still have no links and no affiliate codes.
- **Dimensions.** The V-dipole as RTL-SDR Blog's guide; the discone by the classic rules (cone a quarter wave at about 100 MHz, disc 0.7 of that); the QFH computed with John Coppens' calculator formulas as transcribed by KF8EEZ (checked against KF8EEZ's published example first), for an RG6 conductor and a 25 mm bend. Sources disagree on which twist gives right-hand polarisation, so the page links the feed diagram and tells the reader to compare the QFH with the V-dipole on a high pass, and warns that the QFH is a DC short for the bias tee.
- **Rejected.** Splitting the builds across the goal pages (the shared cable, tools and parts would repeat four times); leaving the QFH as a mention only (the user chose dimensions with a warning); a shopping-list tool on the site (the site keeps no state beyond the theme).

## 2026-12-11 — An antenna profile joins M5; several sticks stay on hold

- **Decision.** With one stick, one antenna is connected at a time, and an automatic recording on the wrong one comes out poor. M5 gains an antenna profile: the user lists their antennas in Settings (name, type, useful frequency range, polarisation, DC short yes/no) and marks the connected one; the types come from `resources/antenna_types.json` (EN/RO); each catalog satellite names the antenna types that suit it (Meteor: QFH or V-dipole, not a vertical discone or ground plane, which hear least at the zenith). Five minutes before AOS and again at AOS, an unsuitable antenna brings a warning with the next step and an "I've switched" confirmation that updates the profile; recording is never blocked. Bias-tee is refused while a DC-short antenna (a QFH) is connected. The antenna is written to the recording's sidecar, to `pass.json` and to the journal, and Discover recommends from the profile.
- **Impact on code that exists.** M5 and M6 are built, so this is new work on top of them, not built yet: a pure, tested antenna module (types, the satellite rule, the bias-tee rule); a new field in `sat_catalog.json` and `SatCatalog`; the antenna list in `settings.json` and its Settings page; the warning in the 5-minute notification and the AOS banner (`PassAutomation`); the bias-tee switch in the receiver popover, which also turns bias-tee off when a DC-short antenna becomes the connected one; an `antenna` field in `IqMetadata` and `pass.json` and in the journal rows (in their `data` JSON and detail text, so no schema migration); Discover's antenna lines; EN/RO strings and the user guide. `docs/FORMATS.md` gets the new file and fields.
- **Several sticks: on hold, no date.** One stick fixed on a QFH for satellites and another on a discone for the rest would need `DeviceArbiter` per device. Not built. Checked today: the core has no singleton for the stick (`App` owns the `Receiver` through a `unique_ptr`, and `PassAutomation` owns its `DeviceArbiter`), and that must stay so; a second stick would mean one arbiter and one receiver per device.
- **As built (same day).** The antenna list is a panel opened from Settings and from the receiver popover, where the connected antenna is picked next to the bias-tee switch (the switch is greyed, with the reason, while a DC-short antenna is connected, and bias-tee is turned off if such an antenna becomes the connected one while it is on). The warning shows as a banner from five minutes before AOS until LOS, in the 5-minute notification, in a second notification at AOS, as "wrong antenna" on the REC banner, and on the Satellites tab's next-pass card, which also says when the antenna suits; "I've switched…" opens the list of antennas with those that suit first. An antenna of type "other" is never judged: only a line saying Zarescope can't tell, no warning. With no antennas listed the profile is off and nothing is checked, so existing users see no change. The journal needed no migration: the antenna goes in the rows' `data` JSON and detail text. `pass.json` keeps the antenna at the end of the recording and, when the user switched during the pass, the one at the start.
- **Rejected.** Blocking the recording on the wrong antenna (a poor recording still beats none, and the user may have switched without telling the app); guessing the antenna from the signal (unreliable, and no help before AOS); a bias-tee warning instead of a refusal (a DC short on bias-tee is a short on the stick's supply); warning on an "other" antenna (it could be a perfectly good QFH by another name; a warning the user can't act on teaches them to ignore warnings).

## 2026-12-23 — Developer ID signing and notarization, outside the App Store

- **Decision.** Replaces the hold of 2026-11-12. `tools/package.sh --notarize` signs with the company account's Developer ID certificate, notarizes and staples the app, then does the same for the disk image. Distribution stays on GitHub and zarescope.eu. Without the option the script signs ad hoc as before, so anyone can package the app without an Apple account.
- **Why.** Downloads open without the Open Anyway step. The app is notarized on its own first, so the copy inside the `.zip` and the `.dmg` carries its ticket and opens offline.
- **Rejected.** The App Store (not wanted). Notarizing only the disk image: one upload fewer, but the app dragged out of it would have no stapled ticket. Keeping credentials in a file: the keychain holds them.
