// SPDX-License-Identifier: GPL-3.0-or-later

#include "device/Receiver.h"

#include "decoders/rds/Demodulator.h"

#include "device/FileSource.h"
#include "dsp/ClipMeter.h"
#include "dsp/SpectrumAnalyzer.h"

#include <algorithm>

namespace zarescope::device {

namespace {

constexpr size_t kRowSlots = 64;     // ~2 s of waterfall at 30 rows/s
constexpr size_t kAdsbSlots = 2048;  // a busy sky sends a few hundred messages a second
constexpr size_t kRdsSlots = 256;    // about 11 groups a second
// ADS-B decoding runs when 1090 MHz is this close to the centre.
constexpr int64_t kAdsbFrequencyHz = 1'090'000'000;
constexpr int64_t kAdsbToleranceHz = 250'000;
constexpr auto kControlTick = std::chrono::milliseconds(100);
constexpr auto kDspIdle = std::chrono::milliseconds(1);

// The survey. The control thread checks on the hop this often, and moves on
// after kHopTimeout even if the hop wasn't measured (blocks were dropped, the
// stick hiccupped).
constexpr auto kSurveyTick = std::chrono::milliseconds(2);
constexpr auto kHopTimeout = std::chrono::milliseconds(600);
// Blocks thrown away after each retune: the USB transfers in flight still
// hold samples from before it, and the tuner's PLL needs a moment to lock.
// librtlsdr has 15 transfers of one block each; those already filled when
// the stamp changed are at most two blocks behind the tune. (rtl_power,
// which reads synchronously, resets the buffer and drops one read instead.)
constexpr int kSurveySettleBlocks = 3;
// Samples averaged per hop, whatever the FFT size: 65 536 is 27 ms at
// 2.4 MS/s, 64 frames of 1024 points. The noise in each bin then varies by
// about ±0.5 dB, so 8–10 dB above the floor is clearly a signal.
constexpr size_t kSurveySamplesPerHop = 65'536;
constexpr size_t kSurveySlots = 64;

// Tap slices queued: about 3.5 s of blocks, for the feeder to catch up.
constexpr size_t kTapSlots = 128;
// The tap's frequency must lie this far inside the capture's edge (in
// shares of the sample rate): its slice is ±125 kHz around it.
constexpr double kTapUsableHalf = 0.4;

void reserveTap(TapBlock& block) { block.bytes.reserve(kBlockBytes); }
void reserveRow(SpectrumRow& row) { row.dbfs.reserve(kMaxFftSize); }
void reserveStep(SurveyStep& step) { step.dbfs.reserve(kMaxSurveyFftSize); }

}  // namespace

bool tapFits(int64_t frequencyHz, int64_t centerFrequencyHz, uint32_t sampleRateSps) {
    const auto offset = static_cast<double>(frequencyHz - centerFrequencyHz);
    return sampleRateSps > 0 &&
           std::abs(offset) <= kTapUsableHalf * sampleRateSps - dsp::IqTap::kTargetRateSps / 2.0;
}

Receiver::Receiver()
    : m_blocks(makeBlockQueue()),
      m_surveySteps(kSurveySlots, reserveStep),
      m_rows(kRowSlots, reserveRow),
      m_trace(reserveRow),
      m_adsb(kAdsbSlots),
      m_rds(kRdsSlots),
      m_tap(kTapSlots, reserveTap) {
    m_control = std::thread([this] { controlLoop(); });
}

Receiver::~Receiver() {
    {
        const std::scoped_lock lock(m_commandMutex);
        m_quit = true;
    }
    m_commandSignal.notify_all();
    m_control.join();
}

// --- Commands -----------------------------------------------------------------

void Receiver::post(std::function<void()> command) {
    {
        const std::scoped_lock lock(m_commandMutex);
        m_commands.push_back(std::move(command));
        ++m_commandsPosted;
    }
    m_commandSignal.notify_one();
}

void Receiver::waitForCommands() {
    std::unique_lock lock(m_commandMutex);
    const size_t target = m_commandsPosted;
    m_commandsDoneSignal.wait(lock, [&] { return m_commandsDone >= target; });
}

void Receiver::scanDevices() {
    m_scanning.store(true);
    post([this] {
        auto devices = listRtlSdrDevices();
        {
            const std::scoped_lock lock(m_statusMutex);
            m_devices = std::move(devices);
        }
        m_scanning.store(false);
    });
}

void Receiver::openDevice(uint32_t index, RtlSdrSettings settings) {
    {
        const std::scoped_lock lock(m_statusMutex);
        m_status.state = ReceiverState::Opening;
        m_status.error.clear();
    }
    post([this, index, settings] {
        stopStreaming();
        auto source = std::make_unique<RtlSdrSource>(index, settings);
        m_device = source.get();
        startStreaming(std::move(source));
    });
}

void Receiver::openFile(std::filesystem::path path, FileSourceOptions options) {
    {
        const std::scoped_lock lock(m_statusMutex);
        m_status.state = ReceiverState::Opening;
        m_status.error.clear();
    }
    post([this, path = std::move(path), options] {
        stopStreaming();
        try {
            startStreaming(std::make_unique<FileSource>(path, options));
        } catch (const std::exception& e) {
            setError(e.what());
        }
    });
}

void Receiver::openSource(std::unique_ptr<SampleSource> source) {
    {
        const std::scoped_lock lock(m_statusMutex);
        m_status.state = ReceiverState::Opening;
        m_status.error.clear();
    }
    // std::function needs a copyable callable: carry the source in a shared_ptr.
    auto holder = std::make_shared<std::unique_ptr<SampleSource>>(std::move(source));
    post([this, holder] {
        stopStreaming();
        startStreaming(std::move(*holder));
    });
}

void Receiver::close() {
    post([this] {
        stopStreaming();
        const std::scoped_lock lock(m_statusMutex);
        const std::string audioError = m_status.audioError;
        m_status = ReceiverStatus{};
        m_status.fftSize = m_fftSize.load();
        m_status.audioError = audioError;
    });
}

template <typename Control>
void Receiver::deviceControl(Control&& control) {
    post([this, control = std::forward<Control>(control)] {
        if (m_device == nullptr) {
            m_tunePending.store(false);
            return;  // files can't be tuned; the UI disables these controls
        }
        std::string error;
        if (!control(*m_device, error)) {
            const std::scoped_lock lock(m_statusMutex);
            m_status.error = error;
        }
        const std::scoped_lock lock(m_statusMutex);
        m_status.deviceSettings = m_device->settings();
        m_status.biasTee = m_device->biasTee();
        m_status.source = m_device->info();
    });
}

void Receiver::setCenterFrequency(int64_t frequencyHz) {
    // Scrolling over the frequency display can ask for dozens of retunes a
    // second, each a USB transaction. Keep only the newest target and post
    // one command while none is pending: latest wins, nothing piles up.
    m_pendingFrequencyHz.store(frequencyHz);
    if (m_tunePending.exchange(true)) {
        return;
    }
    // Any tunable source: a stick, or a simulation. Tuning ends a survey.
    post([this] {
        m_tunePending.store(false);
        endSurvey(false);
        if (!m_source || !m_source->tunable()) {
            return;  // files can't be tuned; the UI disables these controls
        }
        std::string error;
        const bool ok = m_source->tune(m_pendingFrequencyHz.load(), error);
        const std::scoped_lock lock(m_statusMutex);
        if (!ok) {
            m_status.error = error;
        }
        m_status.source = m_source->info();
        if (m_device != nullptr) {
            m_status.deviceSettings = m_device->settings();
        }
    });
}

void Receiver::setSampleRate(uint32_t sampleRateSps) {
    deviceControl([this, sampleRateSps](RtlSdrSource& device, std::string& error) {
        endSurvey(false);
        return device.setSampleRate(sampleRateSps, error);
    });
}

void Receiver::setGain(std::optional<int> gainTenthsDb) {
    deviceControl([gainTenthsDb](RtlSdrSource& device, std::string& error) {
        return device.setGain(gainTenthsDb, error);
    });
}

void Receiver::setPpm(int ppm) {
    deviceControl(
        [ppm](RtlSdrSource& device, std::string& error) { return device.setPpm(ppm, error); });
}

void Receiver::setBiasTee(bool on) {
    deviceControl(
        [on](RtlSdrSource& device, std::string& error) { return device.setBiasTee(on, error); });
}

void Receiver::setFftSize(size_t fftSize) {
    if (std::find(kFftSizes.begin(), kFftSizes.end(), fftSize) == kFftSizes.end()) {
        return;
    }
    m_fftSize.store(fftSize);
    const std::scoped_lock lock(m_statusMutex);
    m_status.fftSize = fftSize;
}

void Receiver::setTraceSmoothing(float weight) {
    m_traceWeight.store(std::clamp(weight, 0.01F, 1.0F));
}

void Receiver::setDemod(const dsp::DemodSettings& settings) {
    const bool changed =
        settings.mode != m_lastDemod.mode || settings.offsetHz != m_lastDemod.offsetHz ||
        settings.bandwidthHz != m_lastDemod.bandwidthHz ||
        settings.deemphasisUs != m_lastDemod.deemphasisUs ||
        settings.squelchDb != m_lastDemod.squelchDb || settings.volume != m_lastDemod.volume;
    if (!changed) {
        return;
    }
    m_lastDemod = settings;
    m_demodSettings.writeBuffer() = settings;
    m_demodSettings.publish();
    if (settings.mode != dsp::DemodMode::Off && !m_audioRequested) {
        m_audioRequested = true;
        post([this] {
            auto output = std::make_unique<audio::AudioOutput>();
            std::string error;
            if (!output->start(error)) {
                const std::scoped_lock lock(m_statusMutex);
                m_status.audioError = error;
                return;
            }
            const uint32_t rate = output->sampleRate();
            m_audio = std::move(output);
            // Publish the rate last: the DSP thread uses m_audio only after
            // it sees a non-zero rate.
            m_audioRate.store(rate, std::memory_order_release);
        });
    }
}

void Receiver::startSurvey(const dsp::SurveyConfig& config) {
    post([this, config] {
        auto fail = [this](std::string error) {
            const std::scoped_lock lock(m_statusMutex);
            m_status.error = std::move(error);
        };
        if (!m_source || !m_source->tunable()) {
            fail("Scanning needs a receiver: a recording can't be retuned.");
            return;
        }
        if (m_recorder.status().state != RecorderState::Idle) {
            fail("Stop the recording before scanning.");
            return;
        }
        if (config.fftSize == 0 || config.fftSize > kMaxSurveyFftSize ||
            config.stopHz <= config.startHz) {
            fail("Invalid scan range.");
            return;
        }
        const SourceInfo info = m_source->info();
        SurveyRun run;
        run.config = config;
        // A survey started over a running one keeps the place to go back to.
        run.restoreHz = m_survey ? m_survey->restoreHz : info.centerFrequencyHz;
        run.restoreRateSps = m_survey ? m_survey->restoreRateSps : info.sampleRateSps;
        if (info.sampleRateSps != config.sampleRateSps) {
            std::string error;
            if (m_device == nullptr || !m_device->setSampleRate(config.sampleRateSps, error)) {
                fail(error.empty() ? "The receiver can't scan at this sample rate." : error);
                return;
            }
        }
        run.centres = dsp::sweepCentres(config, false);
        m_survey = std::move(run);
        m_surveyFftSize.store(config.fftSize, std::memory_order_release);
        nextSurveyHop();
    });
}

void Receiver::stopSurvey() {
    post([this] { endSurvey(true); });
}

bool Receiver::startRecording(const std::filesystem::path& folder, const std::string& software,
                              uint64_t expectedBytes) {
    const ReceiverStatus now = status();
    if (now.state != ReceiverState::Running) {
        return false;
    }
    IqMetadata metadata;
    metadata.centerFrequencyHz = now.source.centerFrequencyHz;
    metadata.sampleRateSps = now.source.sampleRateSps;
    metadata.startUtc = std::chrono::system_clock::now();
    metadata.software = software;
    {
        const std::scoped_lock lock(m_antennaMutex);
        metadata.antenna = m_antenna;
    }
    if (now.isDevice) {
        metadata.gainTenthsDb = now.deviceSettings.gainTenthsDb;
        metadata.ppm = now.deviceSettings.ppm;
        std::string device(modelName(now.identity.claimed));
        metadata.device = (device.empty() ? now.device.product : device) + " (" +
                          std::string(tunerName(now.identity.tuner)) + ")";
    } else {
        metadata.device = "recording " + now.file.filename().string();
    }
    return m_recorder.start(folder, std::move(metadata), expectedBytes);
}

void Receiver::stopRecording() { m_recorder.requestStop(); }

void Receiver::setAntenna(std::optional<AntennaLabel> antenna) {
    const std::scoped_lock lock(m_antennaMutex);
    m_antenna = std::move(antenna);
}

// --- Results ------------------------------------------------------------------

ReceiverStatus Receiver::status() const {
    ReceiverStatus status;
    {
        const std::scoped_lock lock(m_statusMutex);
        status = m_status;
    }
    status.droppedRows = m_droppedRows.load(std::memory_order_relaxed);
    status.channelPowerDb = m_channelPowerDb.load(std::memory_order_relaxed);
    status.clippedFraction = m_clippedFraction.load(std::memory_order_relaxed);
    status.overloaded = m_overloaded.load(std::memory_order_relaxed);
    status.squelchOpen = m_squelchOpen.load(std::memory_order_relaxed);
    status.audioRateHz = m_audioRate.load(std::memory_order_acquire);
    status.adsbActive = m_adsbActive.load(std::memory_order_relaxed);
    status.adsbMessages = m_adsbMessages.load(std::memory_order_relaxed);
    status.adsbRejected = m_adsbRejected.load(std::memory_order_relaxed);
    status.tapActive = m_tapActive.load(std::memory_order_relaxed);
    status.rdsSynced = m_rdsSynced.load(std::memory_order_relaxed);
    status.tapDropped = m_tapDropped.load(std::memory_order_relaxed);
    return status;
}

std::vector<RtlSdrDeviceEntry> Receiver::devices() const {
    const std::scoped_lock lock(m_statusMutex);
    return m_devices;
}

bool Receiver::latestTrace(SpectrumRow& out) {
    if (!m_trace.update()) {
        return false;
    }
    const SpectrumRow& trace = m_trace.readBuffer();
    out.dbfs.assign(trace.dbfs.begin(), trace.dbfs.end());
    out.centerFrequencyHz = trace.centerFrequencyHz;
    out.sampleRateSps = trace.sampleRateSps;
    out.timeUtc = trace.timeUtc;
    return true;
}

size_t Receiver::drainAdsb(const std::function<void(const AdsbMessage&)>& visit) {
    size_t count = 0;
    while (AdsbMessage* message = m_adsb.beginRead()) {
        visit(*message);
        m_adsb.commitRead();
        ++count;
    }
    return count;
}

size_t Receiver::drainRds(const std::function<void(const RdsMessage&)>& visit) {
    size_t count = 0;
    while (RdsMessage* message = m_rds.beginRead()) {
        visit(*message);
        m_rds.commitRead();
        ++count;
    }
    return count;
}

void Receiver::setTap(int64_t frequencyHz) {
    m_tapHz.store(frequencyHz, std::memory_order_relaxed);
}

size_t Receiver::drainTap(const std::function<void(const TapBlock&)>& visit) {
    size_t count = 0;
    while (TapBlock* block = m_tap.beginRead()) {
        visit(*block);
        m_tap.commitRead();
        ++count;
    }
    return count;
}

size_t Receiver::drainSurvey(const std::function<void(const SurveyStep&)>& visit) {
    size_t count = 0;
    while (SurveyStep* step = m_surveySteps.beginRead()) {
        visit(*step);
        m_surveySteps.commitRead();
        ++count;
    }
    return count;
}

size_t Receiver::drainRows(const std::function<void(const SpectrumRow&)>& visit) {
    size_t count = 0;
    while (SpectrumRow* row = m_rows.beginRead()) {
        visit(*row);
        m_rows.commitRead();
        ++count;
    }
    return count;
}

// --- Control thread -----------------------------------------------------------

void Receiver::controlLoop() {
    std::unique_lock lock(m_commandMutex);
    while (!m_quit) {
        m_commandSignal.wait_for(lock, m_survey ? kSurveyTick : kControlTick,
                                 [this] { return m_quit || !m_commands.empty(); });
        while (!m_commands.empty()) {
            auto command = std::move(m_commands.front());
            m_commands.pop_front();
            lock.unlock();
            command();
            lock.lock();
            ++m_commandsDone;
        }
        m_commandsDoneSignal.notify_all();

        // Watch the running source: a stick that went away, a file that ended.
        lock.unlock();
        if (m_source && m_source->finished()) {
            const std::string error = m_source->lastError();
            stopStreaming();
            if (error.empty()) {
                const std::scoped_lock statusLock(m_statusMutex);
                m_status.state = ReceiverState::Closed;
            } else {
                setError(error);
            }
        } else if (m_source) {
            {
                const std::scoped_lock statusLock(m_statusMutex);
                m_status.droppedBlocks = m_source->droppedBlocks();
            }
            if (m_survey) {
                driveSurvey();
            }
        }
        lock.lock();
    }
    lock.unlock();
    stopStreaming();
}

void Receiver::startStreaming(std::unique_ptr<SampleSource> source) {
    std::string error;
    if (!source->start(m_blocks, error)) {
        m_device = nullptr;
        setError(error);
        return;
    }
    m_source = std::move(source);

    ReceiverStatus status;
    status.state = ReceiverState::Running;
    status.source = m_source->info();
    status.tunable = m_source->tunable();
    status.fftSize = m_fftSize.load();
    if (m_device != nullptr) {
        status.isDevice = true;
        status.device = m_device->entry();
        status.identity = m_device->identity();
        status.gainsTenthsDb = m_device->supportedGainsTenthsDb();
        status.deviceSettings = m_device->settings();
        status.biasTee = m_device->biasTee();
    } else if (auto* file = dynamic_cast<FileSource*>(m_source.get())) {
        status.file = file->path();
    }
    {
        const std::scoped_lock lock(m_statusMutex);
        status.audioError = m_status.audioError;
        m_status = std::move(status);
    }

    m_dspRunning.store(true);
    m_dsp = std::thread([this] { dspLoop(); });
}

void Receiver::stopStreaming() {
    m_recorder.requestStop();
    m_survey.reset();
    m_surveyFftSize.store(0);
    m_dspRunning.store(false);
    if (m_dsp.joinable()) {
        m_dsp.join();
    }
    if (m_source) {
        m_source->stop();
        m_source.reset();
    }
    m_device = nullptr;
    // With both threads stopped, this thread may act as the consumer.
    while (m_blocks.beginRead() != nullptr) {
        m_blocks.commitRead();
    }
}

void Receiver::setError(std::string error) {
    const std::scoped_lock lock(m_statusMutex);
    m_status.state = ReceiverState::Failed;
    m_status.error = std::move(error);
}

// --- Survey (control thread) ------------------------------------------------

void Receiver::driveSurvey() {
    SurveyRun& run = *m_survey;
    const bool measured = m_surveyDoneSerial.load(std::memory_order_acquire) == run.serial;
    if (!measured && std::chrono::steady_clock::now() - run.hopStarted < kHopTimeout) {
        return;
    }
    if (!measured) {
        ++run.missed;
    }
    nextSurveyHop();
}

void Receiver::nextSurveyHop() {
    SurveyRun& run = *m_survey;
    if (run.next >= run.centres.size()) {
        // A sweep is done: the next one is shifted by half a step, so the
        // bins lost around this sweep's centres (the DC spike) get measured.
        ++run.sweeps;
        run.shifted = !run.shifted;
        run.centres = dsp::sweepCentres(run.config, run.shifted);
        run.next = 0;
    }
    const int64_t centre = run.centres[run.next++];
    std::string error;
    if (!m_source->tune(centre, error)) {
        endSurvey(false);
        const std::scoped_lock lock(m_statusMutex);
        m_status.error = error;
        return;
    }
    ++run.serial;
    m_surveyTargetHz.store(centre, std::memory_order_relaxed);
    m_surveySerial.store(run.serial, std::memory_order_release);
    run.hopStarted = std::chrono::steady_clock::now();
    publishSurveyStatus();
}

void Receiver::endSurvey(bool restore) {
    if (!m_survey) {
        return;
    }
    const SurveyRun run = std::move(*m_survey);
    m_survey.reset();
    m_surveyFftSize.store(0, std::memory_order_release);
    if (restore && m_source) {
        std::string error;
        if (m_device != nullptr && run.restoreRateSps != 0 &&
            m_device->settings().sampleRateSps != run.restoreRateSps) {
            m_device->setSampleRate(run.restoreRateSps, error);
        }
        m_source->tune(run.restoreHz, error);
    }
    publishSurveyStatus();
}

void Receiver::publishSurveyStatus() {
    const std::scoped_lock lock(m_statusMutex);
    m_status.surveying = m_survey.has_value();
    if (m_survey) {
        m_status.surveyStartHz = m_survey->config.startHz;
        m_status.surveyStopHz = m_survey->config.stopHz;
        m_status.surveyHop = m_survey->next;
        m_status.surveyHops = m_survey->centres.size();
        m_status.surveySweeps = m_survey->sweeps;
        m_status.surveyMissedHops = m_survey->missed;
    }
    if (m_source) {
        m_status.source = m_source->info();
    }
    if (m_device != nullptr) {
        m_status.deviceSettings = m_device->settings();
    }
}

// --- DSP thread ---------------------------------------------------------------

void Receiver::dspLoop() {
    // Everything this thread needs is allocated here, before the loop, and
    // again only when the FFT size changes.
    size_t fftSize = m_fftSize.load();
    auto analyzer =
        std::make_unique<dsp::SpectrumAnalyzer>(dsp::SpectrumConfig{.fftSize = fftSize});
    std::vector<float> trace;
    trace.reserve(kMaxFftSize);
    int64_t center = 0;
    uint32_t rate = 0;
    std::chrono::system_clock::time_point blockTime;

    // Receives each finished row: queues it for the waterfall and folds it
    // into the smoothed trace.
    struct Sink final : dsp::SpectrumRowSink {
        Receiver& receiver;
        std::vector<float>& trace;
        const int64_t& center;
        const uint32_t& rate;
        const std::chrono::system_clock::time_point& time;
        Sink(Receiver& r, std::vector<float>& t, const int64_t& c, const uint32_t& s,
             const std::chrono::system_clock::time_point& tm)
            : receiver(r), trace(t), center(c), rate(s), time(tm) {}

        void onSpectrumRow(std::span<const float> dbfs) override {
            auto fill = [&](SpectrumRow& row, std::span<const float> values) {
                row.dbfs.assign(values.begin(), values.end());
                row.centerFrequencyHz = center;
                row.sampleRateSps = rate;
                row.timeUtc = time;
            };
            if (SpectrumRow* row = receiver.m_rows.beginWrite()) {
                fill(*row, dbfs);
                receiver.m_rows.commitWrite();
            } else {
                receiver.m_droppedRows.fetch_add(1, std::memory_order_relaxed);
            }
            // Exponential smoothing in dB: trace += w·(row − trace).
            const float weight = receiver.m_traceWeight.load(std::memory_order_relaxed);
            if (trace.size() != dbfs.size()) {
                trace.assign(dbfs.begin(), dbfs.end());
            } else {
                for (size_t i = 0; i < dbfs.size(); ++i) {
                    trace[i] += weight * (dbfs[i] - trace[i]);
                }
            }
            fill(receiver.m_trace.writeBuffer(), trace);
            receiver.m_trace.publish();
        }
    } sink(*this, trace, center, rate, blockTime);

    // Listening. Reconfigured (allocates) only when the mode, bandwidth,
    // de-emphasis, input rate or sound card rate change; offset, volume and
    // squelch apply between blocks for free.
    dsp::AudioDemodulator demodulator;
    dsp::DemodSettings demod;
    std::vector<float> audioBuffer;
    uint32_t demodInputRate = 0;
    uint32_t demodAudioRate = 0;
    bool demodReady = false;
    if (m_demodSettings.update()) {
        demod = m_demodSettings.readBuffer();
    }

    // Converter clipping: the gain warning next to the gain control.
    dsp::ClipMeter clipMeter;
    m_clippedFraction.store(0.0F, std::memory_order_relaxed);
    m_overloaded.store(false, std::memory_order_relaxed);

    // RDS, while listening in wideband FM: configured with the demodulator
    // (it reads its multiplex), started over when the station changes.
    rds::Demodulator rdsDemodulator;
    std::array<rds::Group, 8> rdsGroups{};
    int64_t rdsFrequencyHz = 0;
    m_rdsSynced.store(false, std::memory_order_relaxed);

    // ADS-B.
    adsb::ModeSDemodulator adsbDemodulator;
    std::vector<adsb::RawMessage> adsbFound;
    adsbFound.reserve(256);

    // The survey: its own analyser (made when a survey starts), which
    // averages one hop's worth of samples into one row.
    struct SurveySink final : dsp::SpectrumRowSink {
        std::vector<float> row;
        bool ready = false;
        void onSpectrumRow(std::span<const float> dbfs) override {
            row.assign(dbfs.begin(), dbfs.end());  // within the reserved capacity
            ready = true;
        }
    } surveySink;
    surveySink.row.reserve(kMaxSurveyFftSize);
    std::unique_ptr<dsp::SpectrumAnalyzer> surveyAnalyzer;
    size_t surveyFft = 0;
    int settle = 0;

    // The IQ tap (reconfigured, allocating, only when the rate changes).
    dsp::IqTap tap;

    while (m_dspRunning.load(std::memory_order_acquire)) {
        if (m_fftSize.load(std::memory_order_relaxed) != fftSize) {
            fftSize = m_fftSize.load();
            analyzer =
                std::make_unique<dsp::SpectrumAnalyzer>(dsp::SpectrumConfig{.fftSize = fftSize});
            analyzer->setSampleRate(rate == 0 ? 2'400'000 : rate);
            trace.clear();
        }
        if (m_surveyFftSize.load(std::memory_order_acquire) != surveyFft) {
            surveyFft = m_surveyFftSize.load();
            surveyAnalyzer.reset();
            if (surveyFft > 0) {
                surveyAnalyzer = std::make_unique<dsp::SpectrumAnalyzer>(dsp::SpectrumConfig{
                    .fftSize = surveyFft, .framesPerRow = kSurveySamplesPerHop / surveyFft});
            }
            settle = kSurveySettleBlocks;
            surveySink.ready = false;
            trace.clear();
        }
        SampleBlock* block = m_blocks.beginRead();
        if (block == nullptr) {
            std::this_thread::sleep_for(kDspIdle);
            continue;
        }
        if (block->centerFrequencyHz != center || block->sampleRateSps != rate) {
            // Retuned: start the rows and the trace afresh. The clip meter
            // keeps its verdict across a retune (the strong station that
            // overloads the stick is usually still in the span).
            center = block->centerFrequencyHz;
            if (block->sampleRateSps != rate) {
                clipMeter.setSampleRate(block->sampleRateSps);
            }
            rate = block->sampleRateSps;
            analyzer->setSampleRate(rate);
            trace.clear();
            settle = kSurveySettleBlocks;
            if (surveyAnalyzer) {
                surveyAnalyzer->setSampleRate(rate);  // also forgets the partial row
                surveySink.ready = false;
            }
        }
        blockTime = block->firstSampleUtc;
        if (surveyAnalyzer) {
            // Surveying: measure this hop once it has settled, then wait for
            // the next. Nothing else runs (the spectrum would be a blur of
            // hops, and the audio a stutter).
            clipMeter.process(block->bytes);
            m_overloaded.store(clipMeter.overloaded(), std::memory_order_relaxed);
            const uint64_t serial = m_surveySerial.load(std::memory_order_acquire);
            if (settle > 0) {
                --settle;
            } else if (serial != m_surveyDoneSerial.load(std::memory_order_relaxed) &&
                       center == m_surveyTargetHz.load(std::memory_order_relaxed)) {
                surveyAnalyzer->process(block->bytes, surveySink);
                if (surveySink.ready) {
                    surveySink.ready = false;
                    if (SurveyStep* step = m_surveySteps.beginWrite()) {
                        step->dbfs.assign(surveySink.row.begin(), surveySink.row.end());
                        step->centerFrequencyHz = center;
                        step->sampleRateSps = rate;
                        step->timeUtc = blockTime;
                        m_surveySteps.commitWrite();
                    }
                    m_surveyDoneSerial.store(serial, std::memory_order_release);
                }
            }
            m_tapActive.store(false, std::memory_order_relaxed);
            m_blocks.commitRead();
            continue;
        }
        m_recorder.offer(*block);
        analyzer->process(block->bytes, sink);
        clipMeter.process(block->bytes);
        m_clippedFraction.store(static_cast<float>(clipMeter.clippedFraction()),
                                std::memory_order_relaxed);
        m_overloaded.store(clipMeter.overloaded(), std::memory_order_relaxed);

        bool reconfigure = false;
        if (m_demodSettings.update()) {
            const dsp::DemodSettings& wanted = m_demodSettings.readBuffer();
            reconfigure = wanted.mode != demod.mode || wanted.bandwidthHz != demod.bandwidthHz ||
                          wanted.deemphasisUs != demod.deemphasisUs;
            if (!reconfigure && demodReady) {
                if (wanted.offsetHz != demod.offsetHz) {
                    demodulator.setOffset(wanted.offsetHz);
                }
                demodulator.setVolume(wanted.volume);
                demodulator.setSquelch(wanted.squelchDb);
            }
            demod = wanted;
        }
        const uint32_t audioRate = m_audioRate.load(std::memory_order_acquire);
        if (reconfigure || rate != demodInputRate || audioRate != demodAudioRate) {
            demodInputRate = rate;
            demodAudioRate = audioRate;
            demodReady = demod.mode != dsp::DemodMode::Off && audioRate > 0;
            if (demodReady) {
                demodulator.configure(rate, audioRate, demod);
                audioBuffer.assign(demodulator.maxAudioSamples(kBlockBytes), 0.0F);
                if (demod.mode == dsp::DemodMode::Wfm) {
                    rdsDemodulator.configure(demodulator.channelRateHz(), kBlockBytes / 2 + 1);
                    rdsFrequencyHz = 0;
                }
            }
        }
        // ADS-B, when the source is set up for it.
        const bool adsbActive = rate == adsb::kSampleRateSps &&
                                std::llabs(center - kAdsbFrequencyHz) <= kAdsbToleranceHz;
        m_adsbActive.store(adsbActive, std::memory_order_relaxed);
        if (adsbActive) {
            adsbFound.clear();
            adsbDemodulator.process(block->bytes, adsbFound);
            for (const adsb::RawMessage& message : adsbFound) {
                if (AdsbMessage* slot = m_adsb.beginWrite()) {
                    slot->message = message;
                    slot->time = block->firstSampleUtc;
                    m_adsb.commitWrite();
                }
            }
            m_adsbMessages.fetch_add(adsbFound.size(), std::memory_order_relaxed);
            m_adsbRejected.store(adsbDemodulator.rejected(), std::memory_order_relaxed);
        }

        // The IQ tap, while its frequency is well inside the capture.
        const int64_t tapHz = m_tapHz.load(std::memory_order_relaxed);
        bool tapActive = false;
        if (tapHz != 0 && tapFits(tapHz, center, rate)) {
            tapActive = true;
            if (tap.inputRateSps() != rate) {
                tap.configure(rate, kBlockBytes);
            }
            tap.setOffset(static_cast<double>(tapHz - center));
            if (TapBlock* slice = m_tap.beginWrite()) {
                slice->bytes.resize(std::min(tap.maxOutputBytes(block->bytes.size()), kBlockBytes));
                slice->bytes.resize(tap.process(block->bytes, slice->bytes));
                slice->sampleRateSps = tap.outputRateSps();
                slice->frequencyHz = tapHz;
                slice->timeUtc = block->firstSampleUtc;
                m_tap.commitWrite();
            } else {
                m_tapDropped.fetch_add(1, std::memory_order_relaxed);
            }
        }
        m_tapActive.store(tapActive, std::memory_order_relaxed);

        if (demodReady) {
            const size_t n = demodulator.process(block->bytes, audioBuffer);
            m_audio->ring().write(std::span<const float>(audioBuffer.data(), n));
            m_channelPowerDb.store(demodulator.channelPowerDb(), std::memory_order_relaxed);
            m_squelchOpen.store(demodulator.squelchOpen(), std::memory_order_relaxed);
        }
        if (demodReady && demod.mode == dsp::DemodMode::Wfm) {
            const int64_t stationHz = center + std::llround(demod.offsetHz);
            if (stationHz != rdsFrequencyHz) {
                rdsDemodulator.reset();  // another station
                rdsFrequencyHz = stationHz;
            }
            const size_t groups = rdsDemodulator.process(demodulator.multiplex(), rdsGroups);
            for (size_t g = 0; g < groups; ++g) {
                if (RdsMessage* slot = m_rds.beginWrite()) {
                    slot->group = rdsGroups[g];
                    slot->frequencyHz = stationHz;
                    slot->time = block->firstSampleUtc;
                    m_rds.commitWrite();
                }
            }
            m_rdsSynced.store(rdsDemodulator.synced(), std::memory_order_relaxed);
        } else {
            m_rdsSynced.store(false, std::memory_order_relaxed);
        }
        m_blocks.commitRead();
    }
    m_tapActive.store(false, std::memory_order_relaxed);  // no source, no slices
}

}  // namespace zarescope::device
