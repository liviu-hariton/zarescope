// SPDX-License-Identifier: GPL-3.0-or-later
//
// App: start-up, the frame loop and shutdown.
//
// Start-up order matters: GLFW, the window (with the renderer's hints), the
// ImGui context, the design tokens and fonts, then the backends. Shutdown
// runs in reverse. A missing or broken token file or font stops start-up
// with a message, because a half-styled window would be worse than none.

#pragma once

#include "ui/theme/DesignTokens.h"

#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <utility>

namespace zarescope::app {

// Start-up choices from the command line (see main.cpp).
struct Options {
    // Start in this theme instead of the token file's default.
    std::optional<theme::ThemeVariant> variant;
    // Open this .cu8 recording at start-up.
    std::optional<std::filesystem::path> recording;
    // The tab to open on: "discover", "spectrum", "aircraft", "satellites",
    // "scanner", "journal" or "help".
    std::string tab;
    // The station's location (latitude, longitude in degrees).
    std::optional<std::pair<double, double>> station;
    // Make up a pass starting 20 s after start-up and lasting this many
    // seconds, with automatic recording on: the whole record-and-decode
    // chain without waiting for a real pass (best with --open on a
    // 137.9 MHz recording).
    std::optional<int> simulatePassSeconds;
    // Print the menu bar's structure and exit (a quick check, no window).
    bool printMenus = false;
    // Start on a simulated receiver with made-up transmitters (FM radio,
    // airband, PMR446, 433/868 MHz sensors…): the scanner without a stick.
    bool simulateBand = false;
    // Start scanning this scanner range at start-up (needs a receiver or
    // --simulate-band): pmr446, 433, 868, airband, marine, vhf, uhf or all.
    std::string scan;
    // Start watching this channel list at start-up (pmr446, lpd433, marine).
    std::string watch;
    // Start listening for devices at start-up (433 or 868; needs rtl_433).
    std::string devices;
    // Listen to an FM station at start-up, in Hz (wideband FM); 0 = no.
    int64_t listenHz = 0;
};

class App {
public:
    explicit App(const Options& options);
    ~App();
    App(const App&) = delete;
    App& operator=(const App&) = delete;
    App(App&&) = delete;
    App& operator=(App&&) = delete;

    // Runs until the window closes. Returns the process exit code.
    int run();

private:
    struct State;
    std::unique_ptr<State> m_state;
};

}  // namespace zarescope::app
