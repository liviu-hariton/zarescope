// SPDX-License-Identifier: GPL-3.0-or-later
//
// DeviceView: the Scanner tab's Devices page (docs/DECISIONS.md,
// 2026-12-11). The sensors around: weather stations, thermometers, doorbells,
// tyre-pressure sensors, meters, decoded by rtl_433 from a slice of the
// receiver's samples (integrations::Rtl433Runner).
//
//   controls   the frequency (433.92 MHz, 868.3 MHz), Listen for devices /
//              Stop listening
//   status     the frequency and rtl_433's version; while listening, that
//              tuning elsewhere pauses it, and the devices and messages so
//              far
//   state      what is happening: listening (a live dot, when the last
//              message came), paused (the frequency is outside the
//              receiver's span; Tune there), rtl_433 missing (how to install
//              it; Look again) or failed (why); before listening, what the
//              page does
//   devices    one row per device, most recently heard first: its model,
//              id and channel, its latest readings (°C, %, km/h…), how far
//              its last message stood above the noise, messages heard, and
//              when last (a live dot for the last 10 s)
//
// MainWindow starts and stops the runner and the receiver's tap, and hands
// each decoded message to add().

#pragma once

#include "device/Receiver.h"
#include "integrations/Rtl433Runner.h"
#include "ui/UiKit.h"

#include <nlohmann/json.hpp>

#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace zarescope::ui {

// A device's readings for the table: "21.4 °C · 56 % · battery ok". Known
// fields get their unit; other plain values show as "name value"; lists and
// objects (a flex decoder's raw rows) are left out.
std::vector<std::string> formatReadings(const nlohmann::ordered_json& fields,
                                        std::string_view batteryOk, std::string_view batteryLow);

// What the user asked for on the Devices page this frame.
struct DeviceActions {
    std::optional<int64_t> start;  // listen around this frequency
    bool stop = false;
    bool probe = false;             // look for rtl_433 again
    std::optional<int64_t> tuneTo;  // paused: tune so the frequency fits
};

class DeviceView {
public:
    // `allowed`: the user may control the receiver.
    DeviceActions draw(UiKit& ui, ImVec2 pos, ImVec2 size, float controlsX,
                       const device::ReceiverStatus& status,
                       const integrations::Rtl433Status& rtl433, bool allowed);

    // Listening around `frequencyHz` (0: stopped); the devices so far stay.
    void setListening(int64_t frequencyHz) { m_listeningHz = frequencyHz; }
    [[nodiscard]] int64_t listeningHz() const { return m_listeningHz; }
    // Folds a decoded message in; returns its device.
    const integrations::Rtl433Devices::Device& add(const integrations::Rtl433Event& event);

    // Picks the frequency by id (433, 868; for the command line).
    bool selectBand(std::string_view id);
    [[nodiscard]] int64_t selectedHz() const;
    [[nodiscard]] size_t deviceCount() const { return m_devices.devices().size(); }

private:
    void drawControls(UiKit& ui, ImVec2 pos, float right, const device::ReceiverStatus& status,
                      const integrations::Rtl433Status& rtl433, bool allowed,
                      DeviceActions& actions);
    void drawState(UiKit& ui, ImVec2 pos, float width, const device::ReceiverStatus& status,
                   const integrations::Rtl433Status& rtl433, DeviceActions& actions);
    void drawDevices(UiKit& ui, ImVec2 pos, ImVec2 size);

    int m_band = 0;  // 0: 433.92 MHz, 1: 868.3 MHz
    int64_t m_listeningHz = 0;
    integrations::Rtl433Devices m_devices;
    uint64_t m_messages = 0;
    std::optional<integrations::Clock::time_point> m_lastMessage;
};

}  // namespace zarescope::ui
