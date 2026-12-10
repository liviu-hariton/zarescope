// SPDX-License-Identifier: GPL-3.0-or-later
//
// Process: runs an external program (SatDump) and waits for it, with a
// timeout, passing every line it prints to a callback; or runs one alongside
// (StreamingProcess: rtl_433), fed through its input as it goes.
//
// The program gets its own process group, so a timeout or a cancel stops
// it together with anything it started: first SIGTERM, then, after a grace
// period, SIGKILL. stdout and stderr are merged, in the order printed.
//
// Blocking: call it from a worker thread, never from the UI thread.
// POSIX implementation in platform/posix/ (macOS now, Linux later).

#pragma once

#include <atomic>
#include <chrono>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace zarescope::platform {

struct ProcessResult {
    bool started = false;  // false: the program couldn't be run at all (see error)
    int exitCode = -1;     // valid when it exited on its own
    bool timedOut = false;
    bool cancelled = false;
    std::string error;
};

// Runs `program` with `arguments` (not including argv[0]) in
// `workingDirectory`. `onLine` gets each output line without its newline.
// `cancel` is polled a few times a second; set it to stop the program.
ProcessResult runProcess(const std::filesystem::path& program,
                         const std::vector<std::string>& arguments,
                         const std::filesystem::path& workingDirectory,
                         std::chrono::seconds timeout,
                         const std::function<void(std::string_view line)>& onLine,
                         const std::atomic<bool>& cancel);

// A program running alongside: its input is a pipe the caller writes to,
// its output (stdout and stderr merged) a pipe the caller reads lines from.
// Like runProcess, it gets a process group of its own. Writing to a program
// that has gone away fails instead of raising SIGPIPE.
//
// write() and readLines() block (up to their timeout): call each from one
// worker thread; they may be different threads.
class StreamingProcess {
public:
    // Starts `program`; nullptr and `error` when it can't be run.
    static std::unique_ptr<StreamingProcess> start(const std::filesystem::path& program,
                                                   const std::vector<std::string>& arguments,
                                                   std::string& error);
    // Closes the input, gives the program a moment to finish, then stops its
    // group (SIGTERM, then SIGKILL).
    ~StreamingProcess();
    StreamingProcess(const StreamingProcess&) = delete;
    StreamingProcess& operator=(const StreamingProcess&) = delete;
    StreamingProcess(StreamingProcess&&) = delete;
    StreamingProcess& operator=(StreamingProcess&&) = delete;

    // Writes all of `bytes`. False when the program no longer reads (it
    // exited) or the input was closed.
    bool write(std::span<const uint8_t> bytes);
    // Ends the input: the program sees end of file.
    void closeInput();
    // Waits up to `timeout` for output and passes each complete line to
    // `onLine`. False once the output has ended (the program exited).
    bool readLines(std::chrono::milliseconds timeout,
                   const std::function<void(std::string_view line)>& onLine);
    // The exit code, once the program has exited on its own.
    std::optional<int> exitCode();

private:
    StreamingProcess(int pid, int input, int output)
        : m_pid(pid), m_input(input), m_output(output) {}
    int m_pid;
    std::atomic<int> m_input;
    int m_output;
    std::string m_pending;
    std::optional<int> m_exitCode;
};

// Where an external tool may be installed on this OS, most likely first.
// macOS, for SatDump: the app bundle in /Applications and ~/Applications,
// then every directory on PATH. The caller checks which ones exist.
std::vector<std::filesystem::path> satDumpCandidates();
// rtl_433 (`brew install rtl_433`): Homebrew's bin directories, then PATH.
std::vector<std::filesystem::path> rtl433Candidates();

}  // namespace zarescope::platform
