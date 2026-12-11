# SPDX-License-Identifier: GPL-3.0-or-later
#
# Zarescope's libraries. Each one is small and has a clear dependency
# direction, so the parts without a UI can be tested on their own:
#
#   zarescope_dsp       FFT, spectrum, queues    → KissFFT
#   zarescope_adsb      Mode S / ADS-B decoder   → zarescope_dsp
#   zarescope_rds       RDS (FM station data)    → zarescope_dsp
#   zarescope_net       small HTTPS downloads    → libcurl (system)
#   zarescope_sat       catalog, TLE, SGP4, passes, pass scheduler → sgp4, zarescope_net
#   zarescope_online    space weather, sky check, catalog check, map tiles → zarescope_adsb,
#                                                  zarescope_device (timestamps)
#   zarescope_os        running external programs (POSIX), tool locations
#   zarescope_integrations  SatDump, rtl_433    → zarescope_os
#   zarescope_store     the journal (SQLite)     → SQLite (system)
#   zarescope_appcore   pass automation, settings, update check
#                                                → zarescope_device, zarescope_sat,
#                                                  zarescope_integrations, zarescope_net
#   zarescope_audio     sound output             → miniaudio
#   zarescope_device    sample sources, IQ files → zarescope_dsp, librtlsdr
#   zarescope_theme     design tokens            → nlohmann/json
#   zarescope_ui        ImGui screens and style  → zarescope_theme, Dear ImGui
#   zarescope_platform  Metal, macOS paths       → Dear ImGui's Metal backend
#   Zarescope (app)     main() and the loop      → all of the above

add_library(zarescope_dsp STATIC
    dsp/AudioDemodulator.cpp
    dsp/BandSurvey.cpp
    dsp/ChannelWatch.cpp
    dsp/ClipMeter.cpp
    dsp/Filters.cpp
    dsp/IqConvert.cpp
    dsp/IqTap.cpp
    dsp/KissFftEngine.cpp
    dsp/SignalGenerator.cpp
    dsp/SpectrumAnalyzer.cpp
    dsp/Window.cpp)
target_include_directories(zarescope_dsp PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(zarescope_dsp PRIVATE zs_kissfft)
zarescope_set_warnings(zarescope_dsp)

add_library(zarescope_audio STATIC
    audio/AudioOutput.cpp)
target_include_directories(zarescope_audio PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(zarescope_audio PRIVATE zs_miniaudio)
zarescope_set_warnings(zarescope_audio)

add_library(zarescope_device STATIC
    device/Antenna.cpp
    device/BandPlan.cpp
    device/ChannelLists.cpp
    device/DeviceArbiter.cpp
    device/DeviceIdentity.cpp
    device/FileSource.cpp
    device/IqMetadata.cpp
    device/IqRecorder.cpp
    device/PresetGain.cpp
    device/Presets.cpp
    device/Receiver.cpp
    device/RtlSdrSource.cpp
    device/SampleSource.cpp
    device/SimulatedSource.cpp)
target_link_libraries(zarescope_device
    PUBLIC zarescope_dsp zarescope_audio zarescope_adsb zarescope_rds
    PRIVATE nlohmann_json::nlohmann_json zs_rtlsdr)
zarescope_set_warnings(zarescope_device)

add_library(zarescope_rds STATIC
    decoders/rds/Demodulator.cpp
    decoders/rds/Rds.cpp
    decoders/rds/Station.cpp)
target_include_directories(zarescope_rds PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(zarescope_rds PUBLIC zarescope_dsp)
zarescope_set_warnings(zarescope_rds)

add_library(zarescope_adsb STATIC
    decoders/adsb/AircraftStore.cpp
    decoders/adsb/Cpr.cpp
    decoders/adsb/Demodulator.cpp
    decoders/adsb/Encoder.cpp
    decoders/adsb/ModeS.cpp)
target_include_directories(zarescope_adsb PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(zarescope_adsb PUBLIC zarescope_dsp)
zarescope_set_warnings(zarescope_adsb)

# The few small HTTPS downloads (orbits, the version file), through libcurl.
add_library(zarescope_net STATIC
    net/HttpGet.cpp)
target_include_directories(zarescope_net PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(zarescope_net PRIVATE CURL::libcurl)
zarescope_set_warnings(zarescope_net)

# The free online services (space weather, sky check, catalog check): the
# parsers and the worker. The download itself is handed in (net::httpGet in
# the app, a fake in the tests).
add_library(zarescope_online STATIC
    online/OnlineData.cpp
    online/OnlineService.cpp
    online/Tiles.cpp
    online/TileService.cpp)
target_include_directories(zarescope_online PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(zarescope_online
    PUBLIC zarescope_adsb
    PRIVATE zarescope_device nlohmann_json::nlohmann_json zs_stb_image)
zarescope_set_warnings(zarescope_online)

add_library(zarescope_sat STATIC
    sat/Orbit.cpp
    sat/PassScheduler.cpp
    sat/SatCatalog.cpp
    sat/SatelliteService.cpp)
target_include_directories(zarescope_sat PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(zarescope_sat
    PUBLIC zarescope_device
    PRIVATE zs_sgp4 nlohmann_json::nlohmann_json zarescope_net)
zarescope_set_warnings(zarescope_sat)

# Plain C++ against POSIX and the OS's tool locations: no UI, so the tests
# can link it.
if(APPLE)
    add_library(zarescope_os STATIC
        platform/posix/PosixProcess.cpp
        platform/macos/MacExternalTools.cpp)
endif()
target_include_directories(zarescope_os PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
zarescope_set_warnings(zarescope_os)

add_library(zarescope_integrations STATIC
    integrations/Rtl433Runner.cpp
    integrations/SatDumpRunner.cpp)
target_include_directories(zarescope_integrations PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(zarescope_integrations
    PUBLIC nlohmann_json::nlohmann_json
    PRIVATE zarescope_os zarescope_device)
zarescope_set_warnings(zarescope_integrations)

add_library(zarescope_store STATIC
    store/Journal.cpp)
target_include_directories(zarescope_store PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(zarescope_store
    PUBLIC nlohmann_json::nlohmann_json
    PRIVATE zarescope_device SQLite3::SQLite3)
zarescope_set_warnings(zarescope_store)

add_library(zarescope_appcore STATIC
    app/PassAutomation.cpp
    app/Settings.cpp
    app/UpdateCheck.cpp)
target_include_directories(zarescope_appcore PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(zarescope_appcore
    PUBLIC zarescope_device zarescope_sat zarescope_integrations
    PRIVATE nlohmann_json::nlohmann_json zarescope_net)
zarescope_set_warnings(zarescope_appcore)

add_library(zarescope_theme STATIC
    ui/theme/DesignTokens.cpp)
target_include_directories(zarescope_theme PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(zarescope_theme PUBLIC nlohmann_json::nlohmann_json)
zarescope_set_warnings(zarescope_theme)

add_library(zarescope_ui STATIC
    ui/theme/ImGuiTheme.cpp
    ui/AboutView.cpp
    ui/AircraftView.cpp
    ui/AntennaPanel.cpp
    ui/AppMenuModel.cpp
    ui/ChannelView.cpp
    ui/DeviceView.cpp
    ui/RdsView.cpp
    ui/MapLayer.cpp
    ui/Guide.cpp
    ui/HelpView.cpp
    ui/theme/PlotTheme.cpp
    ui/Clock.cpp
    ui/Format.cpp
    ui/DiscoveryView.cpp
    ui/FrequencyDisplay.cpp
    ui/JournalView.cpp
    ui/LogoMark.cpp
    ui/MainWindow.cpp
    ui/SatelliteView.cpp
    ui/ScannerView.cpp
    ui/SpectrumView.cpp
    ui/Strings.cpp
    ui/Typography.cpp
    ui/UiKit.cpp
    ui/Units.cpp
    ui/WaterfallColors.cpp)
target_link_libraries(zarescope_ui PUBLIC zarescope_theme zarescope_device zarescope_integrations zarescope_adsb zarescope_sat zarescope_appcore zarescope_store zarescope_online zs_imgui zs_implot)
zarescope_set_warnings(zarescope_ui)

if(APPLE)
    add_library(zarescope_platform STATIC
        platform/macos/MacAppMenu.mm
        platform/macos/MacAppPaths.mm
        platform/macos/MacDesktop.mm
        platform/macos/MacFileDialog.mm
        platform/macos/MacLocation.mm
        platform/macos/MacNotifier.mm
        platform/macos/MacWindowAppearance.mm
        platform/macos/MetalRenderer.mm)
    target_compile_options(zarescope_platform PRIVATE -fobjc-arc)
    target_include_directories(zarescope_platform PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
    target_link_libraries(zarescope_platform
        PUBLIC zs_imgui_metal
        PRIVATE "-framework Cocoa" "-framework Foundation" "-framework UniformTypeIdentifiers"
                "-framework UserNotifications" "-framework CoreLocation")
    zarescope_set_warnings(zarescope_platform)
else()
    message(FATAL_ERROR "Zarescope v1 builds on macOS (Apple Silicon) only; Linux and Windows are later targets")
endif()

add_subdirectory(app)
