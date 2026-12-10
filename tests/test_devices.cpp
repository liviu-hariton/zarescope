// SPDX-License-Identifier: GPL-3.0-or-later
//
// The scanner's devices: the IQ tap that cuts a slice for rtl_433, its
// output parsed into devices, and Rtl433Runner against a fake `rtl_433`
// (a shell script) and, when it is installed, the real one fed synthetic
// on-off-keyed bursts through a flex decoder of our own (no third-party
// recordings needed). No stick needed; the real-rtl_433 check skips itself
// when rtl_433 is missing.

#include "device/Receiver.h"
#include "device/SimulatedSource.h"
#include "dsp/IqConvert.h"
#include "dsp/IqTap.h"
#include "dsp/SignalGenerator.h"
#include "integrations/Rtl433Runner.h"
#include "platform/Process.h"
#include "ui/DeviceView.h"

#include <doctest/doctest.h>

#include <chrono>
#include <cmath>
#include <complex>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <numbers>
#include <random>
#include <thread>
#include <vector>

using namespace zarescope;
namespace fs = std::filesystem;
using namespace std::chrono_literals;

namespace {

struct TempDir {
    fs::path path;
    TempDir() {
        std::random_device random;
        path = fs::temp_directory_path() /
               ("zarescope-test-" + std::to_string(random()) + std::to_string(random()));
        fs::create_directories(path);
    }
    ~TempDir() {
        std::error_code ignored;
        fs::remove_all(path, ignored);
    }
    TempDir(const TempDir&) = delete;
    TempDir& operator=(const TempDir&) = delete;
    TempDir(TempDir&&) = delete;
    TempDir& operator=(TempDir&&) = delete;
};

template <typename Predicate>
bool waitFor(Predicate done, std::chrono::milliseconds limit = 10s) {
    const auto deadline = std::chrono::steady_clock::now() + limit;
    while (!done()) {
        if (std::chrono::steady_clock::now() > deadline) {
            return false;
        }
        std::this_thread::sleep_for(10ms);
    }
    return true;
}

// The tap's output for a carrier `offsetHz` from the capture's centre, with
// the tap at `tapHz` from it: its mean power and its frequency (from the
// phase step between samples).
struct TapOut {
    double power = 0.0;
    double frequencyHz = 0.0;
    uint32_t rate = 0;
};
TapOut tapOf(double carrierHz, double tapHz) {
    constexpr uint32_t kRate = 2'400'000;
    dsp::IqTap tap;
    tap.configure(kRate, 65'536);
    tap.setOffset(tapHz);
    tap.setLevelling(false);  // the filter alone
    dsp::SignalGenerator generator(kRate, 0.0F, 1);
    const std::vector<dsp::Carrier> carriers{{carrierHz, 0.5F}};
    std::vector<uint8_t> iq(65'536);
    std::vector<uint8_t> out(tap.maxOutputBytes(iq.size()));
    std::vector<std::complex<float>> samples;
    for (int block = 0; block < 6; ++block) {
        generator.generate(carriers, iq);
        const size_t n = tap.process(iq, out);
        if (block < 2) {
            continue;  // the filters fill
        }
        for (size_t i = 0; i + 1 < n; i += 2) {
            samples.emplace_back(dsp::cu8ToFloat(out[i]), dsp::cu8ToFloat(out[i + 1]));
        }
    }
    TapOut result;
    result.rate = tap.outputRateSps();
    std::complex<double> rotation{};
    for (size_t i = 0; i < samples.size(); ++i) {
        result.power += std::norm(samples[i]);
        if (i > 0) {
            rotation +=
                std::complex<double>(samples[i]) * std::conj(std::complex<double>(samples[i - 1]));
        }
    }
    result.power /= static_cast<double>(samples.size());
    result.frequencyHz = std::arg(rotation) * result.rate / (2.0 * std::numbers::pi);
    return result;
}

// A fake `rtl_433`: answers -V, notes its arguments, prints a notice and a
// weather station's message at once, then keeps what it is fed until the
// end of its input.
fs::path writeFakeRtl433(const fs::path& dir) {
    const fs::path script = dir / "rtl_433";
    std::ofstream out(script);
    out << "#!/bin/sh\n"
           "if [ \"$1\" = \"-V\" ]; then echo 'rtl_433 version 99.1 (2099-01-01) inputs file'; "
           "exit 0; fi\n"
           "echo \"$@\" > \"$(dirname \"$0\")/args.txt\"\n"
           "echo 'Use \"-F log\" if you want any messages.'\n"
           "echo '{\"model\" : \"Nexus-TH\", \"id\" : 185, \"channel\" : 1, \"battery_ok\" : 1, "
           "\"temperature_C\" : 21.4, \"humidity\" : 56, \"mod\" : \"ASK\", \"freq\" : 433.918, "
           "\"rssi\" : -12.1, \"snr\" : 18.5, \"noise\" : -30.6}'\n"
           "cat > \"$(dirname \"$0\")/fed.cu8\"\n";
    out.close();
    fs::permissions(script, fs::perms::owner_all);
    return script;
}

// Slices handed to the runner, as the receiver's drainTap would.
struct SliceQueue {
    std::mutex mutex;
    std::vector<std::vector<uint8_t>> slices;
    uint32_t rate = 240'000;
    size_t drain(const integrations::Rtl433Runner::Sink& sink) {
        std::vector<std::vector<uint8_t>> taken;
        {
            const std::scoped_lock lock(mutex);
            taken.swap(slices);
        }
        for (const auto& slice : taken) {
            sink(slice, rate);
        }
        return taken.size();
    }
    void push(std::vector<uint8_t> slice) {
        const std::scoped_lock lock(mutex);
        slices.push_back(std::move(slice));
    }
};

// On-off-keyed PWM bursts at 240 kS/s, as cu8: a short pulse (200 µs) is a
// 1, a long one (600 µs) a 0, each followed by 400 µs of quiet; the message
// three times, then quiet. A carrier 20 kHz off the slice's centre.
std::vector<uint8_t> ookBursts(std::string_view bits) {
    constexpr double kRate = 240'000.0;
    std::vector<uint8_t> out;
    std::mt19937 rng(7);
    std::normal_distribution<float> noise(0.0F, 0.015F);
    double phase = 0.0;
    const auto emit = [&](double micros, bool on) {
        const auto count = static_cast<size_t>(kRate * micros / 1e6);
        for (size_t i = 0; i < count; ++i) {
            const float amplitude = on ? 0.47F : 0.0F;
            phase += 2.0 * std::numbers::pi * 20'000.0 / kRate;
            out.push_back(
                dsp::floatToCu8(amplitude * static_cast<float>(std::cos(phase)) + noise(rng)));
            out.push_back(
                dsp::floatToCu8(amplitude * static_cast<float>(std::sin(phase)) + noise(rng)));
        }
    };
    emit(200'000, false);
    for (int repeat = 0; repeat < 3; ++repeat) {
        for (const char bit : bits) {
            emit(bit == '1' ? 200 : 600, true);
            emit(400, false);
        }
        emit(3'000, false);
    }
    emit(300'000, false);
    return out;
}

}  // namespace

TEST_CASE("devices: the IQ tap keeps its slice and moves it to the middle") {
    // A sensor 5 kHz above the tap's frequency, the tap 300 kHz below the
    // capture's centre: it comes out at +5 kHz, at 240 kS/s.
    const TapOut inside = tapOf(-300'000.0 + 5'000.0, -300'000.0);
    CHECK(inside.rate == 240'000);
    CHECK(inside.frequencyHz == doctest::Approx(5'000.0).epsilon(0.02));
    CHECK(inside.power > 0.15);
    // A drifting sensor 80 kHz off is still in the slice.
    CHECK(tapOf(-300'000.0 + 80'000.0, -300'000.0).power > 0.1);
    // A signal 400 kHz away is filtered out (it would fold into the slice):
    // down to the cu8 output's own quantisation floor, about 44 dB below.
    const TapOut outside = tapOf(100'000.0, -300'000.0);
    CHECK(10.0 * std::log10(inside.power / std::max(outside.power, 1e-12)) > 35.0);
}

TEST_CASE("devices: the IQ tap lifts a quiet slice's noise to rtl_433's level") {
    // Noise far below what rtl_433 expects (−40 dBFS in the capture, lower
    // still after the decimation); then a strong sensor.
    constexpr uint32_t kRate = 2'400'000;
    dsp::IqTap tap;
    tap.configure(kRate, 65'536);
    tap.setOffset(-300'000.0);
    dsp::SignalGenerator generator(kRate, 0.007F, 3);
    std::vector<uint8_t> iq(65'536);
    std::vector<uint8_t> out(tap.maxOutputBytes(iq.size()));
    const auto powers = [&](size_t n) {
        double sum = 0.0;
        double peak = 0.0;
        for (size_t i = 0; i + 1 < n; i += 2) {
            const double p = std::norm(
                std::complex<double>(dsp::cu8ToFloat(out[i]), dsp::cu8ToFloat(out[i + 1])));
            sum += p;
            peak = std::max(peak, p);
        }
        return std::pair{10.0 * std::log10(sum / static_cast<double>(n / 2)),
                         10.0 * std::log10(peak)};
    };
    double floorDbfs = 0.0;
    for (int block = 0; block < 60; ++block) {
        generator.generate({}, iq);
        floorDbfs = powers(tap.process(iq, out)).first;
    }
    CHECK(floorDbfs == doctest::Approx(-22.0).epsilon(0.1));  // within about 2 dB
    CHECK(tap.gainDb() > 20.0F);

    // A sensor 45 dB over the floor: the gain drops at once, nothing clips.
    const std::vector<dsp::Carrier> sensor{{-295'000.0, 0.3F}};
    for (int block = 0; block < 3; ++block) {
        generator.generate(sensor, iq);
        const size_t n = tap.process(iq, out);
        CHECK(powers(n).second < -1.0);
        CHECK(std::ranges::none_of(std::span(out).first(n),
                                   [](uint8_t v) { return v == 0 || v == 255; }));
    }
    CHECK(tap.gainDb() < 15.0F);
}

TEST_CASE("devices: rtl_433's lines become events") {
    const auto event = integrations::parseRtl433Line(
        R"({"model" : "Nexus-TH", "id" : 185, "channel" : 1, "battery_ok" : 1, "temperature_C" : 21.4, "humidity" : 56, "mic" : "CRC", "mod" : "ASK", "freq" : 433.918, "rssi" : -12.1, "snr" : 18.5, "noise" : -30.6})");
    REQUIRE(event);
    CHECK(event->model == "Nexus-TH");
    CHECK(event->id == "185");
    CHECK(event->channel == "1");
    CHECK(event->key == "Nexus-TH/1/185");
    CHECK(event->fields.size() == 3);  // battery, temperature, humidity
    CHECK(event->fields["temperature_C"].get<double>() == doctest::Approx(21.4));
    CHECK_FALSE(event->fields.contains("mic"));
    CHECK_FALSE(event->fields.contains("rssi"));
    REQUIRE(event->snrDb);
    CHECK(*event->snrDb == doctest::Approx(18.5F));
    CHECK(event->frequencyHz == 433'918'000);

    // A device with a subtype and a text id.
    const auto tyre = integrations::parseRtl433Line(
        R"({"model":"Schrader","type":"TPMS","id":"0A1B2C","pressure_kPa":230.0})");
    REQUIRE(tyre);
    CHECK(tyre->key == "Schrader/0A1B2C");
    CHECK(tyre->fields.contains("type"));

    // Not events: notices, broken lines, objects without a model.
    CHECK_FALSE(integrations::parseRtl433Line("Use \"-F log\" if you want any messages."));
    CHECK_FALSE(integrations::parseRtl433Line("{\"model\": \"x\""));
    CHECK_FALSE(integrations::parseRtl433Line(R"({"time":"@0.2s","temperature_C":3})"));
    CHECK_FALSE(integrations::parseRtl433Line("[1, 2]"));

    CHECK(integrations::parseRtl433Version(
              "rtl_433 version 25.12 (2025-12-12) inputs file rtl_tcp RTL-SDR with TLS") ==
          std::optional<std::string>("25.12"));
    CHECK_FALSE(integrations::parseRtl433Version("Generic RF data receiver"));
}

TEST_CASE("devices: one entry per device, with its latest readings") {
    integrations::Rtl433Devices devices;
    auto first = *integrations::parseRtl433Line(
        R"({"model":"Nexus-TH","id":185,"channel":1,"temperature_C":21.4})");
    first.time = integrations::Clock::time_point(std::chrono::seconds(100));
    auto second = first;
    second.fields["temperature_C"] = 21.9;
    second.time = integrations::Clock::time_point(std::chrono::seconds(160));
    auto other =
        *integrations::parseRtl433Line(R"({"model":"Acurite-Tower","id":9,"humidity":40})");
    other.time = integrations::Clock::time_point(std::chrono::seconds(130));
    devices.add(first);
    devices.add(other);
    const auto& nexus = devices.add(second);
    CHECK(devices.devices().size() == 2);
    CHECK(nexus.messages == 2);
    CHECK(nexus.fields["temperature_C"].get<double>() == doctest::Approx(21.9));
    CHECK(nexus.firstHeard == first.time);
    const auto ordered = devices.byLastHeard();
    REQUIRE(ordered.size() == 2);
    CHECK(ordered[0]->model == "Nexus-TH");
    CHECK(integrations::rtl433Arguments(240'000, 433'920'000, {}) ==
          std::vector<std::string>{"-r", "cu8:-", "-s", "240000", "-f", "433920000", "-F", "json",
                                   "-M", "level", "-M", "time:off", "-C", "si"});
}

TEST_CASE("devices: the runner feeds a fake rtl_433 and reads its messages") {
    const TempDir dir;
    const fs::path fake = writeFakeRtl433(dir.path);
    SliceQueue queue;
    integrations::Rtl433Runner runner({dir.path / "missing", fake},
                                      [&](const auto& sink) { return queue.drain(sink); });
    runner.waitProbed();
    REQUIRE(runner.status().executable);
    CHECK(runner.status().version == "99.1");
    CHECK_FALSE(runner.status().running);

    runner.start(433'920'000);
    const std::vector<uint8_t> slice(4'800, 127);
    queue.push(slice);
    queue.push(slice);
    std::vector<integrations::Rtl433Event> events;
    REQUIRE(waitFor([&] {
        runner.drainEvents([&](const auto& event) { events.push_back(event); });
        return !events.empty();
    }));
    CHECK(events[0].model == "Nexus-TH");
    CHECK(runner.status().running);
    CHECK(runner.status().sampleRateSps == 240'000);
    CHECK(waitFor([&] { return runner.status().bytesFed == 2 * slice.size(); }));

    runner.stop();
    REQUIRE(waitFor([&] { return !runner.status().running; }));
    CHECK(runner.status().error.empty());
    std::ifstream args(dir.path / "args.txt");
    std::string line;
    std::getline(args, line);
    CHECK(line == "-r cu8:- -s 240000 -f 433920000 -F json -M level -M time:off -C si");
    // Everything fed reached it, and it ended with its input.
    REQUIRE(waitFor([&] { return fs::exists(dir.path / "fed.cu8"); }));
    CHECK(fs::file_size(dir.path / "fed.cu8") == 2 * slice.size());
}

TEST_CASE("devices: without rtl_433, nothing runs") {
    const TempDir dir;
    SliceQueue queue;
    integrations::Rtl433Runner runner({dir.path / "rtl_433"},
                                      [&](const auto& sink) { return queue.drain(sink); });
    runner.waitProbed();
    CHECK(runner.status().probed);
    CHECK_FALSE(runner.status().executable);
    runner.start(433'920'000);
    queue.push(std::vector<uint8_t>(4'800, 127));
    std::this_thread::sleep_for(100ms);
    CHECK_FALSE(runner.status().running);
    // The slices are let go, not kept.
    CHECK(waitFor([&] {
        const std::scoped_lock lock(queue.mutex);
        return queue.slices.empty();
    }));
}

TEST_CASE("devices: the real rtl_433 decodes synthetic bursts through the tap's format") {
    std::optional<fs::path> real;
    for (const fs::path& candidate : platform::rtl433Candidates()) {
        std::error_code ec;
        if (fs::is_regular_file(candidate, ec)) {
            real = candidate;
            break;
        }
    }
    if (!real) {
        MESSAGE("rtl_433 isn't installed: skipped");
        return;
    }
    SliceQueue queue;
    integrations::Rtl433Runner runner(
        {*real}, [&](const auto& sink) { return queue.drain(sink); },
        {"-R", "0", "-X", "n=zs-test,m=OOK_PWM,s=200,l=600,r=2000,g=1000"});
    runner.waitProbed();
    REQUIRE(runner.status().executable);
    runner.start(433'920'000);
    queue.push(ookBursts("101100111000111100001010"));
    std::vector<integrations::Rtl433Event> events;
    REQUIRE(waitFor([&] {
        runner.drainEvents([&](const auto& event) { events.push_back(event); });
        return !events.empty();
    }));
    CHECK(events[0].model == "zs-test");
    CHECK(events[0].fields["codes"][0].get<std::string>() == "{24}b38f0a");
    REQUIRE(events[0].snrDb);
    CHECK(*events[0].snrDb > 20.0F);
    runner.stop();
    CHECK(waitFor([&] { return !runner.status().running; }));
}

TEST_CASE("devices: the receiver's tap follows its frequency") {
    device::Receiver receiver;
    device::SimulatedSourceOptions options;
    options.centerFrequencyHz = 434'220'000;  // 433.92 MHz at −300 kHz
    options.realTime = false;
    receiver.openSource(
        std::make_unique<device::SimulatedSource>(device::SimulatedSource::demoBand(), options));
    receiver.setTap(433'920'000);
    size_t blocks = 0;
    uint32_t rate = 0;
    REQUIRE(waitFor([&] {
        receiver.drainTap([&](const device::TapBlock& block) {
            ++blocks;
            rate = block.sampleRateSps;
            CHECK(block.frequencyHz == 433'920'000);
            CHECK_FALSE(block.bytes.empty());
        });
        return blocks >= 10;
    }));
    CHECK(rate == 240'000);
    CHECK(receiver.status().tapActive);
    // Tuned away (433.92 MHz outside the capture): the tap pauses.
    receiver.setCenterFrequency(446'000'000);
    REQUIRE(waitFor([&] {
        receiver.drainTap([](const device::TapBlock&) {});
        return !receiver.status().tapActive;
    }));
    receiver.drainTap([](const device::TapBlock&) {});
    std::this_thread::sleep_for(100ms);
    CHECK(receiver.drainTap([](const device::TapBlock&) {}) == 0);
    receiver.setTap(0);
    receiver.close();
}

TEST_CASE("devices: the demo band's thermometer reaches rtl_433 through the receiver's tap") {
    std::optional<fs::path> real;
    for (const fs::path& candidate : platform::rtl433Candidates()) {
        std::error_code ec;
        if (fs::is_regular_file(candidate, ec)) {
            real = candidate;
            break;
        }
    }
    if (!real) {
        MESSAGE("rtl_433 isn't installed: skipped");
        return;
    }
    // In real time, so the tap's slices are taken as fast as they come
    // (the thermometer sends its message at once, then every 30 s).
    device::Receiver receiver;
    device::SimulatedSourceOptions options;
    options.centerFrequencyHz = 434'220'000;
    receiver.openSource(
        std::make_unique<device::SimulatedSource>(device::SimulatedSource::demoBand(), options));
    receiver.setTap(433'920'000);
    integrations::Rtl433Runner runner({*real}, [&](const auto& sink) {
        return receiver.drainTap(
            [&](const device::TapBlock& block) { sink(block.bytes, block.sampleRateSps); });
    });
    runner.waitProbed();
    runner.start(433'920'000);
    std::optional<integrations::Rtl433Event> found;
    REQUIRE(waitFor(
        [&] {
            runner.drainEvents([&](const auto& event) {
                if (event.key == "Nexus-TH/1/165") {
                    found = event;
                }
            });
            return found.has_value();
        },
        15s));
    CHECK(found->fields["temperature_C"].get<double>() == doctest::Approx(21.4));
    CHECK(found->fields["humidity"].get<int>() == 56);
    // The tap's levelling lifted the slice but didn't clip the message (it
    // sat at full scale before the peak limit).
    REQUIRE(found->rssiDb);
    CHECK(*found->rssiDb < -1.0F);
    CHECK(receiver.status().tapDropped == 0);
    runner.stop();
    receiver.setTap(0);
    receiver.close();
}

TEST_CASE("devices: readings get their units, raw rows are left out") {
    const auto fields = nlohmann::ordered_json::parse(
        R"({"battery_ok":0,"temperature_C":-3.25,"humidity":81,"wind_avg_km_h":12.0,)"
        R"("wind_dir_deg":270,"button":"ring","rows":[{"len":24}],"codes":["{24}b38f0a"],"state":1})");
    const std::vector<std::string> readings =
        ui::formatReadings(fields, "battery ok", "battery low");
    CHECK(readings == std::vector<std::string>{"-3.2 °C", "81 %", "12.0 km/h", "270°",
                                               "button ring", "state 1", "battery low"});
    CHECK(ui::formatReadings(nlohmann::ordered_json::object(), "ok", "low").empty());
}

TEST_CASE("devices: a weak sensor decodes once the tap has levelled its slice") {
    // At the stick's own levels this sensor (about 15 dB over the noise)
    // sits far under rtl_433's default minimum level and isn't decoded.
    std::optional<fs::path> real;
    for (const fs::path& candidate : platform::rtl433Candidates()) {
        std::error_code ec;
        if (fs::is_regular_file(candidate, ec)) {
            real = candidate;
            break;
        }
    }
    if (!real) {
        MESSAGE("rtl_433 isn't installed: skipped");
        return;
    }
    device::Receiver receiver;
    device::SimulatedSourceOptions options;
    options.centerFrequencyHz = 434'220'000;
    std::vector<device::SimulatedTransmitter> band{
        {433'905'000, 0.05F, 0.0, 0.0, 0.0F, 0.0, 3.0, device::nexusKeying(42, 2, 48, 81)}};
    receiver.openSource(std::make_unique<device::SimulatedSource>(band, options));
    receiver.setTap(433'920'000);
    integrations::Rtl433Runner runner({*real}, [&](const auto& sink) {
        return receiver.drainTap(
            [&](const device::TapBlock& block) { sink(block.bytes, block.sampleRateSps); });
    });
    runner.waitProbed();
    runner.start(433'920'000);
    std::vector<integrations::Rtl433Event> events;
    REQUIRE(waitFor(
        [&] {
            runner.drainEvents([&](const auto& event) { events.push_back(event); });
            return !events.empty();
        },
        10s));
    CHECK(events[0].key == "Nexus-TH/2/42");
    CHECK(events[0].fields["temperature_C"].get<double>() == doctest::Approx(4.8));
    runner.stop();
    receiver.setTap(0);
    receiver.close();
}
