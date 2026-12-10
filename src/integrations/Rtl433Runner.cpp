// SPDX-License-Identifier: GPL-3.0-or-later

#include "integrations/Rtl433Runner.h"

#include "platform/Process.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <memory>

namespace zarescope::integrations {

namespace fs = std::filesystem;

namespace {

// rtl_433's metadata, kept apart from a device's readings.
constexpr std::array<std::string_view, 13> kMetadata{
    "time",  "model", "id",   "channel", "subtype", "mod",     "freq",
    "freq1", "freq2", "rssi", "snr",     "noise",   "protocol"};
// "mic" (the message's integrity check) isn't a reading either.
constexpr std::string_view kIntegrity = "mic";

// Events waiting for the UI; older ones go first when it falls behind.
constexpr size_t kMaxEvents = 1000;
// After rtl_433 fails, wait this long before starting it again.
constexpr auto kRetryAfter = std::chrono::seconds(5);
constexpr auto kIdle = std::chrono::milliseconds(5);
constexpr auto kReadPoll = std::chrono::milliseconds(200);

std::string text(const nlohmann::ordered_json& value) {
    if (value.is_string()) {
        return value.get<std::string>();
    }
    if (value.is_null()) {
        return {};
    }
    return value.dump();
}

std::optional<float> number(const nlohmann::ordered_json& object, const char* key) {
    const auto it = object.find(key);
    if (it == object.end() || !it->is_number()) {
        return std::nullopt;
    }
    return it->get<float>();
}

}  // namespace

std::optional<Rtl433Event> parseRtl433Line(std::string_view line) {
    const auto json = nlohmann::ordered_json::parse(line, nullptr, false);
    if (json.is_discarded() || !json.is_object()) {
        return std::nullopt;
    }
    const auto model = json.find("model");
    if (model == json.end() || !model->is_string() || model->get<std::string>().empty()) {
        return std::nullopt;
    }
    Rtl433Event event;
    event.model = model->get<std::string>();
    event.id = json.contains("id") ? text(json["id"]) : std::string();
    event.channel = json.contains("channel") ? text(json["channel"]) : std::string();
    const std::string subtype = json.contains("subtype") ? text(json["subtype"]) : std::string();
    event.key = event.model;
    for (const std::string* part :
         std::array<const std::string*, 3>{&subtype, &event.channel, &event.id}) {
        if (!part->empty()) {
            event.key += "/" + *part;
        }
    }
    event.fields = nlohmann::ordered_json::object();
    for (const auto& [key, value] : json.items()) {
        if (key != kIntegrity &&
            std::ranges::find(kMetadata, std::string_view(key)) == kMetadata.end()) {
            event.fields[key] = value;
        }
    }
    event.rssiDb = number(json, "rssi");
    event.snrDb = number(json, "snr");
    if (const auto freq = json.find("freq"); freq != json.end() && freq->is_number()) {
        event.frequencyHz = std::llround(freq->get<double>() * 1e6);  // MHz, as -C si gives it
    }
    event.time = Clock::now();
    return event;
}

std::optional<std::string> parseRtl433Version(std::string_view line) {
    constexpr std::string_view kPrefix = "rtl_433 version ";
    const size_t at = line.find(kPrefix);
    if (at == std::string_view::npos) {
        return std::nullopt;
    }
    std::string_view rest = line.substr(at + kPrefix.size());
    rest = rest.substr(0, rest.find(' '));
    if (rest.empty()) {
        return std::nullopt;
    }
    return std::string(rest);
}

std::vector<std::string> rtl433Arguments(uint32_t sampleRateSps, int64_t frequencyHz,
                                         const std::vector<std::string>& extra) {
    std::vector<std::string> arguments{"-r", "cu8:-",
                                       "-s", std::to_string(sampleRateSps),
                                       "-f", std::to_string(frequencyHz),
                                       "-F", "json",
                                       "-M", "level",
                                       "-M", "time:off",
                                       "-C", "si"};
    arguments.insert(arguments.end(), extra.begin(), extra.end());
    return arguments;
}

const Rtl433Devices::Device& Rtl433Devices::add(const Rtl433Event& event) {
    auto [it, added] = m_devices.try_emplace(event.key);
    Device& device = it->second;
    if (added) {
        device.model = event.model;
        device.id = event.id;
        device.channel = event.channel;
        device.firstHeard = event.time;
    }
    device.fields = event.fields;
    device.snrDb = event.snrDb;
    device.lastHeard = event.time;
    ++device.messages;
    return device;
}

std::vector<const Rtl433Devices::Device*> Rtl433Devices::byLastHeard() const {
    std::vector<const Device*> list;
    list.reserve(m_devices.size());
    for (const auto& [key, device] : m_devices) {
        list.push_back(&device);
    }
    std::ranges::sort(list,
                      [](const Device* a, const Device* b) { return a->lastHeard > b->lastHeard; });
    return list;
}

Rtl433Runner::Rtl433Runner(std::vector<fs::path> candidates, Feed feed,
                           std::vector<std::string> extra)
    : m_candidates(std::move(candidates)), m_feed(std::move(feed)), m_extra(std::move(extra)) {
    m_worker = std::thread([this] { run(); });
}

Rtl433Runner::~Rtl433Runner() {
    {
        const std::scoped_lock lock(m_mutex);
        m_quit = true;
    }
    m_wake.notify_all();
    m_worker.join();
}

void Rtl433Runner::start(int64_t frequencyHz) {
    {
        const std::scoped_lock lock(m_mutex);
        m_wantedHz = frequencyHz;
        m_status.wanted = true;
        m_status.error.clear();
    }
    m_wake.notify_all();
}

void Rtl433Runner::stop() {
    {
        const std::scoped_lock lock(m_mutex);
        m_wantedHz = 0;
        m_status.wanted = false;
    }
    m_wake.notify_all();
}

void Rtl433Runner::probe() {
    {
        const std::scoped_lock lock(m_mutex);
        m_probeRequested = true;
    }
    m_wake.notify_all();
}

void Rtl433Runner::waitProbed() {
    std::unique_lock lock(m_mutex);
    m_probed.wait(lock, [this] { return !m_probeRequested && m_status.probed; });
}

Rtl433Status Rtl433Runner::status() const {
    const std::scoped_lock lock(m_mutex);
    return m_status;
}

size_t Rtl433Runner::drainEvents(const std::function<void(const Rtl433Event&)>& visit) {
    std::deque<Rtl433Event> events;
    {
        const std::scoped_lock lock(m_mutex);
        events.swap(m_events);
    }
    for (const Rtl433Event& event : events) {
        visit(event);
    }
    return events.size();
}

void Rtl433Runner::probeNow() {
    std::optional<fs::path> found;
    for (const fs::path& candidate : m_candidates) {
        std::error_code ec;
        const fs::path real = fs::canonical(candidate, ec);
        if (ec || !fs::is_regular_file(real, ec)) {
            continue;
        }
        const auto perms = fs::status(real, ec).permissions();
        if (!ec && (perms & fs::perms::owner_exec) != fs::perms::none) {
            found = candidate;  // run by its own name: Homebrew's link is fine
            break;
        }
    }
    std::string version;
    if (found) {
        const std::atomic<bool> never{false};
        platform::runProcess(
            *found, {"-V"}, fs::temp_directory_path(), std::chrono::seconds(5),
            [&](std::string_view line) {
                if (auto parsed = parseRtl433Version(line)) {
                    version = *parsed;
                }
            },
            never);
    }
    {
        const std::scoped_lock lock(m_mutex);
        m_status.probed = true;
        m_status.executable = found;
        m_status.version = version;
    }
    m_probed.notify_all();
}

void Rtl433Runner::run() {
    std::unique_ptr<platform::StreamingProcess> process;
    std::thread reader;
    std::atomic<bool> readerStop{false};
    uint32_t rate = 0;
    int64_t frequency = 0;
    bool failed = false;
    auto retryAt = std::chrono::steady_clock::time_point{};

    // Ends rtl_433: end of input lets it finish; the reader then sees the
    // end of its output (or is told to stop), and the process is reaped.
    const auto stopProcess = [&] {
        if (!process) {
            return;
        }
        process->closeInput();
        const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(2);
        while (reader.joinable() && std::chrono::steady_clock::now() < deadline) {
            std::unique_lock lock(m_mutex);
            if (!m_status.running) {
                break;
            }
            lock.unlock();
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
        }
        readerStop = true;
        if (reader.joinable()) {
            reader.join();
        }
        const auto code = process->exitCode();
        process.reset();
        const std::scoped_lock lock(m_mutex);
        m_status.running = false;
        if (failed && m_status.error.empty()) {
            m_status.error = "rtl_433 stopped" +
                             (code ? " (exit code " + std::to_string(*code) + ")" : std::string()) +
                             (m_status.lastNotice.empty() ? "" : ": " + m_status.lastNotice);
        }
    };

    const auto startProcess = [&](uint32_t sliceRate, int64_t wantedHz,
                                  const fs::path& executable) {
        std::string error;
        process = platform::StreamingProcess::start(
            executable, rtl433Arguments(sliceRate, wantedHz, m_extra), error);
        failed = false;
        if (!process) {
            const std::scoped_lock lock(m_mutex);
            m_status.error = error;
            retryAt = std::chrono::steady_clock::now() + kRetryAfter;
            return;
        }
        rate = sliceRate;
        frequency = wantedHz;
        readerStop = false;
        {
            const std::scoped_lock lock(m_mutex);
            m_status.running = true;
            m_status.sampleRateSps = sliceRate;
            m_status.frequencyHz = wantedHz;
            m_status.error.clear();
            m_status.lastNotice.clear();
        }
        platform::StreamingProcess* running = process.get();
        reader = std::thread([this, running, &readerStop] {
            while (!readerStop.load()) {
                const bool open = running->readLines(kReadPoll, [this](std::string_view line) {
                    if (auto event = parseRtl433Line(line)) {
                        const std::scoped_lock lock(m_mutex);
                        if (m_events.size() >= kMaxEvents) {
                            m_events.pop_front();
                        }
                        m_events.push_back(std::move(*event));
                        ++m_status.messages;
                    } else if (!line.empty()) {
                        const std::scoped_lock lock(m_mutex);
                        m_status.lastNotice = std::string(line);
                    }
                });
                if (!open) {
                    break;
                }
            }
            const std::scoped_lock lock(m_mutex);
            m_status.running = false;
        });
    };

    while (true) {
        bool probeWanted = false;
        int64_t wantedHz = 0;
        std::optional<fs::path> executable;
        {
            std::unique_lock lock(m_mutex);
            if (m_quit) {
                break;
            }
            probeWanted = m_probeRequested;
            wantedHz = m_wantedHz;
            executable = m_status.executable;
        }
        if (probeWanted) {
            probeNow();
            {
                const std::scoped_lock lock(m_mutex);
                m_probeRequested = false;
            }
            m_probed.notify_all();
            continue;
        }
        // Stopped, or nothing to run: end rtl_433 and let the slices go.
        if (wantedHz == 0 || !executable) {
            stopProcess();
            m_feed([](std::span<const uint8_t>, uint32_t) {});
            std::unique_lock lock(m_mutex);
            m_wake.wait_for(lock, std::chrono::milliseconds(50));
            continue;
        }
        if (process && wantedHz != frequency) {
            stopProcess();  // another band: start afresh
        }
        // rtl_433 went away by itself: say why, and try again later.
        bool alive = true;
        if (process) {
            const std::scoped_lock lock(m_mutex);
            alive = m_status.running;
        }
        if (process && !alive) {
            failed = true;
            stopProcess();
            retryAt = std::chrono::steady_clock::now() + kRetryAfter;
        }
        const size_t pulled = m_feed([&](std::span<const uint8_t> bytes, uint32_t sliceRate) {
            if (process && sliceRate != rate) {
                stopProcess();  // the receiver's rate changed
            }
            if (!process) {
                if (std::chrono::steady_clock::now() < retryAt) {
                    return;
                }
                startProcess(sliceRate, wantedHz, *executable);
                if (!process) {
                    return;
                }
            }
            if (!process->write(bytes)) {
                failed = true;
                return;
            }
            const std::scoped_lock lock(m_mutex);
            m_status.bytesFed += bytes.size();
        });
        if (failed && process) {
            stopProcess();
            retryAt = std::chrono::steady_clock::now() + kRetryAfter;
        }
        if (pulled == 0) {
            std::this_thread::sleep_for(kIdle);
        }
    }
    stopProcess();
}

}  // namespace zarescope::integrations
