# Dependencies

Every third-party component, with its version, licence and reason. A new dependency gets a row here in the same commit that adds it. Archives fetched by CMake are pinned by SHA-256 in `cmake/Dependencies.cmake`.

## Linked into the app

| Component | Version | Licence | Why | How |
|---|---|---|---|---|
| [Dear ImGui](https://github.com/ocornut/imgui) | 1.93.0, docking branch | MIT | The UI; docking for the later panel layout | FetchContent, built as `zs_imgui` (+ `zs_imgui_metal`) |
| [GLFW](https://www.glfw.org) | 3.5.1 | zlib | Window, input and monitors on every platform | FetchContent |
| [nlohmann/json](https://github.com/nlohmann/json) | 3.12.0 | MIT | Design tokens, IQ sidecar files, settings, the satellite catalog and presets | FetchContent (header-only) |
| [ImPlot](https://github.com/epezent/implot) | 1.1 | MIT | The spectrum plot and its frequency axis | FetchContent, built as `zs_implot` |
| [KissFFT](https://github.com/mborgerding/kissfft) | 131.1.0 | BSD-3-Clause | FFT behind `dsp::FftEngine` (vDSP may follow in v2) | FetchContent, `kiss_fft.c` only, as `zs_kissfft` |
| [librtlsdr, RTL-SDR Blog fork](https://github.com/rtlsdrblog/rtl-sdr-blog) | V1.4.0 (2026-08) | GPL-2.0-or-later | Access to the RTL-SDR stick; this release recognises the Blog V4 (R828D) and V4 Lite (R828S) | FetchContent, the library and tuner sources built as static `zs_rtlsdr` (no pkg-config needed) |
| [miniaudio](https://miniaud.io) | 0.11.26 | Public domain (Unlicense) or MIT-0 | Sound output on every platform (CoreAudio on macOS) | FetchContent, `miniaudio.c` built as `zs_miniaudio`, playback only, system frameworks linked directly |
| [sgp4](https://github.com/dnwrnr/sgp4) | 3.0 (2026-09) | Apache-2.0 | SGP4/SDP4 orbit propagation from TLEs (Vallado 2006) | FetchContent, `libsgp4/*.cpp` built as `zs_sgp4` |
| [libcurl](https://curl.se) | the system's (macOS SDK) | curl (MIT-style) | TLE downloads from CelesTrak, the update check and the online services (`src/net/HttpGet`) | `find_package(CURL)`; on Linux and Windows a system or vcpkg package |
| [SQLite](https://sqlite.org) | the system's (macOS SDK, 3.54 at build time) | Public domain | The journal | `find_package(SQLite3)`; on Linux and Windows a system or vcpkg package |
| [stb_image](https://github.com/nothings/stb) | 2.34 (commit 6b5799b, 2026-11-19; stb has no release tags) | MIT or public domain (Unlicense) | Decoding the map's PNG tiles, on every platform | FetchContent, built as `zs_stb_image` with `STBI_ONLY_PNG` and `STBI_NO_STDIO` |
| [libusb](https://libusb.info) | 1.0.30 (via [libusb-cmake](https://github.com/libusb/libusb-cmake) v1.0.30-0) | LGPL-2.1-or-later | USB access for librtlsdr | FetchContent, built static for our deployment target (Homebrew's static library targets the newest macOS only) |

## Tests only

| Component | Version | Licence | Why | How |
|---|---|---|---|---|
| [doctest](https://github.com/doctest/doctest) | 2.5.3 | MIT | Unit tests | FetchContent (header-only) |

## Bundled files

| Component | Version | Licence | Where |
|---|---|---|---|
| [Inter](https://rsms.me/inter/) | 4.1 (static TTF: Regular, Medium, SemiBold) | SIL OFL 1.1 | `resources/fonts/`, licence in `Inter-OFL.txt`, copied into the app bundle |
| [JetBrains Mono](https://www.jetbrains.com/lp/mono/) | 2.304 (NL static TTF: Regular, Medium) | SIL OFL 1.1 | `resources/fonts/`, licence in `JetBrainsMono-OFL.txt`, copied into the app bundle |

## System frameworks (macOS)

Cocoa, CoreLocation, Foundation, Metal, QuartzCore, UniformTypeIdentifiers and UserNotifications are part of macOS and are linked from `src/platform/macos`. IOKit, CoreFoundation and Security come in through libusb, CoreAudio and AudioToolbox through miniaudio.

## External programs (not linked)

| Program | Version checked | Licence | Why | How |
|---|---|---|---|---|
| [SatDump](https://www.satdump.org) | 1.2.2 | GPL-3.0 | Decodes Meteor-M LRPT recordings into images (delegated to it in v1) | The user installs it (`brew install --cask satdump`). Run as a separate process; found in `/Applications/SatDump.app`, `~/Applications`, Homebrew's bin or `PATH`. The app works without it and says how to install it. |
| [rtl_433](https://github.com/merbanan/rtl_433) | 25.12 | GPL-2.0-or-later | Decodes the scanner's devices (sensors at 433.92 and 868.3 MHz) from a slice of the receiver's samples (v2) | The user installs it (`brew install rtl_433`). Run as a separate process fed through its standard input; found in Homebrew's bin or `PATH`. It never opens the stick. The app works without it and says how to install it. |

## Online data sources (not linked)

Asked over HTTPS (adsb.im: HTTP, as it asks) by `src/online/OnlineService` with the app's User-Agent; each has its own switch in Settings › Online services. Checked 2026-12-10.

| Service | Data licence | What the app asks | Default |
|---|---|---|---|
| [NOAA SWPC](https://www.swpc.noaa.gov) | US government data | `noaa-scales.json` and `noaa-planetary-k-index.json`, at most every 30 min | on (sends nothing about the user) |
| [SatNOGS DB](https://db.satnogs.org) (Libre Space Foundation) | CC BY-SA 4.0 | the transmitters of each catalog satellite, once a day | on (sends only NORAD ids) |
| [adsb.im](https://adsb.im) | not published (non-commercial use, per its API messages) | `POST http://adsb.im/api/0/routeset` with the callsigns and positions of the aircraft on screen, at most every 30 s, plain HTTP as it asks | off (sends aircraft positions near the station) |
| [adsb.lol](https://www.adsb.lol) | ODbL 1.0 | `/v2/point/<lat>/<lon>/100`, every 5 min while the Aircraft tab is open; 500 requests a day per IP without a key | off (sends the station rounded to 0.1°) |
| [OpenStreetMap](https://www.openstreetmap.org) standard tiles (OSMF) | data ODbL 1.0, "© OpenStreetMap contributors" | `https://tile.openstreetmap.org/{z}/{x}/{y}.png`, only the tiles on screen while the Aircraft tab is open, cached as the [tile usage policy](https://operations.osmfoundation.org/policies/tiles/) asks (read 2026-12-11) | off (the tiles around the station show roughly where it is) |

Attribution is shown in the app: next to the data (sky check tooltip, SatNOGS tooltip, Settings) and in About.

## The website (`site/`, not part of the app)

Installed by npm from `site/package.json` (versions locked in `site/package-lock.json`); used only to build the static zarescope.eu pages.

| Component | Version | Licence | Why |
|---|---|---|---|
| [Astro](https://astro.build) | 7.4 | MIT | Static site generator: the pages, the screenshots' WebP sizes, the sitemap (`@astrojs/sitemap` 3.7) |
| [sharp](https://sharp.pixelplumbing.com) | 0.35 | Apache-2.0 | Image conversion during the build |
| [Fontsource](https://fontsource.org) Inter and JetBrains Mono (variable) | 5.3 | SIL OFL 1.1 | The same typefaces as the app, served from the site itself |

## Planned

Every dependency the plan lists is now in place. Heavy frameworks (Qt, Boost, GNU Radio) are deliberately not used.
