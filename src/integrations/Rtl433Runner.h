// SPDX-License-Identifier: GPL-3.0-or-later
//
// Rtl433Runner: the scanner's devices. rtl_433 decodes the sensors around
// (weather stations, thermometers, door and tyre sensors, meters) from a
// slice of Zarescope's own samples, in a separate process (docs/DECISIONS.md,
// 2026-12-11).
//
// rtl_433 isn't part of Zarescope: the user installs it (on macOS, `brew
// install rtl_433`). Checked against rtl_433 25.12 on the development
// machine:
//
//   rtl_433 -r cu8:- -s <S/s> -f <Hz> -F json -M level -M time:off -C si
//
//   - `-r cu8:-` reads cu8 samples from stdin; `-s` gives their rate and
//     `-f` the frequency they are centred on (only for the output's "freq").
//   - Each decoded message is one JSON object on one line of stdout, printed
//     as soon as it is decoded; rtl_433 exits at the end of its input.
//   - `-M level` adds "rssi", "snr" and "noise" (dB); `-C si` gives SI units
//     (temperature_C, wind_avg_km_h, pressure_kPa…).
//
// The stick stays Zarescope's: the receiver's IQ tap cuts the slice (about
// 250 kS/s around 433.92 or 868.3 MHz) and `feed` hands it over. A worker
// thread pulls slices and writes them to rtl_433, starting it at the first
// slice and again if their rate changes; a reader thread turns its lines
// into events for the UI.

#pragma once

#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <deque>
#include <filesystem>
#include <functional>
#include <map>
#include <mutex>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

#include <nlohmann/json.hpp>

namespace zarescope::integrations {

using Clock = std::chrono::system_clock;

// One message rtl_433 decoded.
struct Rtl433Event {
    std::string model;              // "Nexus-TH"
    std::string id;                 // "185", or empty
    std::string channel;            // "1", or empty
    std::string key;                // model/channel/id: one device
    nlohmann::ordered_json fields;  // the readings, without rtl_433's metadata
    std::optional<float> rssiDb;
    std::optional<float> snrDb;
    int64_t frequencyHz = 0;  // as rtl_433 measured it, or 0
    Clock::time_point time;
};

// One line of rtl_433's JSON output → an event; std::nullopt for anything
// else (its notices, a line that isn't a JSON object, one without a model).
std::optional<Rtl433Event> parseRtl433Line(std::string_view line);

// "rtl_433 version 25.12 (2025-12-12) inputs …" → "25.12".
std::optional<std::string> parseRtl433Version(std::string_view line);

// The arguments rtl_433 is run with (after the program name).
std::vector<std::string> rtl433Arguments(uint32_t sampleRateSps, int64_t frequencyHz,
                                         const std::vector<std::string>& extra);

// The devices heard: one entry per device key, with its latest readings.
class Rtl433Devices {
public:
    struct Device {
        std::string model;
        std::string id;
        std::string channel;
        nlohmann::ordered_json fields;  // the latest message's readings
        std::optional<float> snrDb;
        uint64_t messages = 0;
        Clock::time_point firstHeard;
        Clock::time_point lastHeard;
    };

    // Folds an event in; returns its device.
    const Device& add(const Rtl433Event& event);
    void clear() { m_devices.clear(); }
    [[nodiscard]] const std::map<std::string, Device>& devices() const { return m_devices; }
    // Most recently heard first.
    [[nodiscard]] std::vector<const Device*> byLastHeard() const;

private:
    std::map<std::string, Device> m_devices;
};

struct Rtl433Status {
    bool probed = false;  // the search for rtl_433 has run
    std::optional<std::filesystem::path> executable;
    std::string version;   // "25.12"
    bool wanted = false;   // start() was called, stop() wasn't
    bool running = false;  // rtl_433 is running
    uint32_t sampleRateSps = 0;
    int64_t frequencyHz = 0;
    std::string error;       // why it isn't running, in English (empty: fine)
    std::string lastNotice;  // its last line that wasn't a message
    uint64_t messages = 0;
    uint64_t bytesFed = 0;
};

class Rtl433Runner {
public:
    // Hands over every slice since the last call, calling `sink(bytes,
    // sampleRateSps)` for each; returns how many. Called on the worker
    // thread only (the receiver's drainTap).
    using Sink = std::function<void(std::span<const uint8_t> bytes, uint32_t sampleRateSps)>;
    using Feed = std::function<size_t(const Sink& sink)>;

    // `candidates`: where rtl_433 may be (platform::rtl433Candidates(), or a
    // fake script in tests); the first executable one wins. `extra`: more
    // arguments (tests use a flex decoder).
    Rtl433Runner(std::vector<std::filesystem::path> candidates, Feed feed,
                 std::vector<std::string> extra = {});
    ~Rtl433Runner();
    Rtl433Runner(const Rtl433Runner&) = delete;
    Rtl433Runner& operator=(const Rtl433Runner&) = delete;
    Rtl433Runner(Rtl433Runner&&) = delete;
    Rtl433Runner& operator=(Rtl433Runner&&) = delete;

    // Any thread; return at once. start() decodes around `frequencyHz`
    // (rtl_433 starts with the first slice); stop() ends it.
    void start(int64_t frequencyHz);
    void stop();
    // Looks for rtl_433 again (after the user installed it).
    void probe();

    [[nodiscard]] Rtl433Status status() const;
    // Calls `visit` for every event since the last call (UI thread).
    size_t drainEvents(const std::function<void(const Rtl433Event&)>& visit);

    // Blocks until a probe asked for has run. For tests.
    void waitProbed();

private:
    void run();
    void probeNow();
    void readOutput();  // the reader thread

    const std::vector<std::filesystem::path> m_candidates;
    const Feed m_feed;
    const std::vector<std::string> m_extra;

    mutable std::mutex m_mutex;  // guards everything below
    std::condition_variable m_wake;
    std::condition_variable m_probed;
    bool m_probeRequested = true;
    bool m_quit = false;
    int64_t m_wantedHz = 0;  // 0: stopped
    Rtl433Status m_status;
    std::deque<Rtl433Event> m_events;

    std::thread m_worker;
};

}  // namespace zarescope::integrations
