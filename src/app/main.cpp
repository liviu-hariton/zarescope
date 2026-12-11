// SPDX-License-Identifier: GPL-3.0-or-later
//
// Zarescope's entry point.
//
// Command line (all optional; Finder passes none):
//   --theme dark|light   start in this theme
//                        (open build/Zarescope.app --args --theme light)
//   --open FILE.cu8      play this recording at start-up
//   --station LAT,LON    the station's location (degrees; north and east positive)
//   --tab NAME           open on discover, spectrum, aircraft, satellites, scanner,
//                        journal or help
//   --simulate-band      start on a simulated receiver with made-up transmitters
//                        (the scanner without a stick)
//   --scan RANGE         start scanning RANGE once a receiver runs: pmr446, 433,
//                        868, airband, marine, vhf, uhf or all
//   --watch LIST         start watching a channel list once a receiver runs:
//                        pmr446, lpd433 or marine (resources/channels.json)
//   --devices 433|868    start listening for devices (rtl_433, installed
//                        separately) once a receiver runs
//   --listen MHZ         listen to the FM station at MHZ (wideband FM) once a
//                        source runs, e.g. --listen 99.6
//   --print-menus        print the menu bar (English) and exit
//   --simulate-pass SECONDS
//                        a made-up Meteor pass from 20 s after start-up, recorded
//                        and decoded automatically (pair it with --open on a
//                        137.9 MHz recording)

#include "app/App.h"
#include "ui/AppMenuModel.h"
#include "ui/ScannerView.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <exception>
#include <string_view>

namespace {

// Returns false (and says why) on an argument it doesn't understand.
bool parseArguments(int argc, char** argv, zarescope::app::Options& options) {
    for (int i = 1; i < argc; ++i) {
        const std::string_view arg = argv[i];
        if (arg == "--theme" && i + 1 < argc) {
            const std::string_view value = argv[++i];
            if (value == "dark") {
                options.variant = zarescope::theme::ThemeVariant::Dark;
            } else if (value == "light") {
                options.variant = zarescope::theme::ThemeVariant::Light;
            } else {
                std::fprintf(stderr, "--theme takes dark or light, not %.*s\n",
                             static_cast<int>(value.size()), value.data());
                return false;
            }
        } else if (arg == "--station" && i + 1 < argc) {
            double lat = 0.0;
            double lon = 0.0;
            if (std::sscanf(argv[++i], "%lf,%lf", &lat, &lon) != 2 || lat < -90.0 || lat > 90.0 ||
                lon < -180.0 || lon > 180.0) {
                std::fprintf(stderr, "--station takes LAT,LON in degrees\n");
                return false;
            }
            options.station = std::make_pair(lat, lon);
        } else if (arg == "--tab" && i + 1 < argc) {
            const std::string_view tab = argv[++i];
            if (tab != "discover" && tab != "spectrum" && tab != "aircraft" &&
                tab != "satellites" && tab != "scanner" && tab != "journal" && tab != "help") {
                std::fprintf(stderr,
                             "--tab takes discover, spectrum, aircraft, satellites, "
                             "scanner, journal or help\n");
                return false;
            }
            options.tab = std::string(tab);
        } else if (arg == "--simulate-pass" && i + 1 < argc) {
            int seconds = 0;
            if (std::sscanf(argv[++i], "%d", &seconds) != 1 || seconds < 60 || seconds > 3600) {
                std::fprintf(stderr, "--simulate-pass takes a length in seconds (60 to 3600)\n");
                return false;
            }
            options.simulatePassSeconds = seconds;
        } else if (arg == "--scan" && i + 1 < argc) {
            const std::string_view range = argv[++i];
            if (!zarescope::ui::scanRangeExists(range)) {
                std::fprintf(stderr,
                             "--scan takes pmr446, 433, 868, airband, marine, vhf, "
                             "uhf or all\n");
                return false;
            }
            options.scan = std::string(range);
        } else if (arg == "--watch" && i + 1 < argc) {
            // The lists come from channels.json; an unknown id is ignored then.
            options.watch = argv[++i];
        } else if (arg == "--devices" && i + 1 < argc) {
            const std::string_view band = argv[++i];
            if (band != "433" && band != "868") {
                std::fprintf(stderr, "--devices takes 433 or 868\n");
                return false;
            }
            options.devices = std::string(band);
        } else if (arg == "--listen" && i + 1 < argc) {
            const std::string text = argv[++i];
            char* end = nullptr;
            const double mhz = std::strtod(text.c_str(), &end);
            if (end == text.c_str() || *end != '\0' || mhz < 24.0 || mhz > 1766.0) {
                std::fprintf(stderr, "--listen takes a frequency in MHz, e.g. 99.6\n");
                return false;
            }
            options.listenHz = std::llround(mhz * 1e6);
        } else if (arg == "--simulate-band") {
            options.simulateBand = true;
        } else if (arg == "--print-menus") {
            options.printMenus = true;
        } else if (arg == "--open" && i + 1 < argc) {
            options.recording = std::filesystem::path(argv[++i]);
        } else if (arg.starts_with("-psn_")) {
            // Older macOS versions pass a process serial number; ignore it.
        } else {
            std::fprintf(stderr, "unknown argument: %.*s\n", static_cast<int>(arg.size()),
                         arg.data());
            return false;
        }
    }
    return true;
}

}  // namespace

int main(int argc, char** argv) {
    zarescope::app::Options options;
    if (!parseArguments(argc, argv, options)) {
        return 2;
    }
    if (options.printMenus) {
        // The structure only; the presets appear by their ids here.
        std::fputs(zarescope::ui::describeMenus(
                       zarescope::ui::buildMenus(zarescope::ui::Language::English,
                                                 {"fm-broadcast", "airband", "amateur-2m",
                                                  "pmr446", "adsb", "meteor"}))
                       .c_str(),
                   stdout);
        return 0;
    }
    try {
        zarescope::app::App app(options);
        return app.run();
    } catch (const std::exception& e) {
        // Start-up failures (missing token file or font, no Metal device).
        // Launched from Finder this goes to the system log; from a terminal,
        // `build/Zarescope.app/Contents/MacOS/Zarescope` shows it.
        std::fprintf(stderr, "Zarescope could not start: %s\n", e.what());
        return 1;
    }
}
