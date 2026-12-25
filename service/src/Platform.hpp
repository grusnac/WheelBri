// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "wheelbri/ChangeCounter.hpp"
#include "wheelbri/GameProfiles.hpp"

#include <cstdint>
#include <filesystem>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

// The little the service needs from the operating system besides the wheel and the window: a monotonic
// clock, sleeps and waits for the service loop, a higher thread priority, and starting a compressor for old log
// files. PlatformWin32.cpp on Windows, PlatformPosix.cpp elsewhere (Linux, macOS).
namespace wheelbri::service::platform {

using wheelbri::RunningProgram;

inline constexpr std::uint64_t kNsPerMs = 1'000'000ULL;
inline constexpr std::uint64_t kNsPerSecond = 1'000'000'000ULL;

// Call once at start-up, before the loop (Windows: 1 ms timer resolution).
void init();

// Monotonic nanoseconds since an arbitrary start.
[[nodiscard]] std::uint64_t nowNs();
[[nodiscard]] inline std::uint64_t nowMs() { return nowNs() / kNsPerMs; }

// Sleeps about `ns` (may wake a little late).
void sleepNs(std::uint64_t ns);
inline void sleepMs(const std::uint32_t ms) { sleepNs(ms * kNsPerMs); }

// Tells when game controllers may have been plugged in or out, so the devices are listed again only then
// (core RelistTimer) instead of every 2 s. Windows: device-interface arrivals and removals of HID devices
// (CM_Register_Notification, looked up at run time); Linux: a FolderWatch on /dev/input (event devices appearing,
// going, or becoming readable). It never says which device: the caller lists. One per process, made on first use and
// kept until the process ends (the system calls it from its own threads); thread safe.
class DeviceChanges {
public:
    [[nodiscard]] static DeviceChanges& shared();

    // False when the system refused the notifications: callers then list on a timer, as before
    // (RelistTimer::Settings::withoutNotifications()).
    [[nodiscard]] bool available() const { return available_; }
    // The count of changes and the waiting (core ChangeCounter).
    [[nodiscard]] ChangeCounter& counter() { return counter_; }

    DeviceChanges(const DeviceChanges&) = delete;
    DeviceChanges& operator=(const DeviceChanges&) = delete;

private:
    DeviceChanges();
    ~DeviceChanges() = delete;   // lives as long as the process: system callbacks may still come while it ends
    ChangeCounter counter_;
    bool available_ = false;
};

// Calls `onChange`, from a thread of its own, whenever an entry of `folder` is created, deleted, moved in or out, or
// changes its attributes (inotify on Linux; create() gives null elsewhere, or when the folder cannot be watched). A
// burst of changes read at once is one call. The destructor stops the thread and waits for it.
class FolderWatch {
public:
    [[nodiscard]] static std::unique_ptr<FolderWatch> create(const std::filesystem::path& folder,
                                                             std::function<void()> onChange);
    ~FolderWatch();
    FolderWatch(const FolderWatch&) = delete;
    FolderWatch& operator=(const FolderWatch&) = delete;

    struct Impl;   // PlatformPosix.cpp

private:
    explicit FolderWatch(std::unique_ptr<Impl> impl);
    std::unique_ptr<Impl> impl_;
};

// Waits until one of several sources has something new, or a time passes: the service's loop (core EventLoopControl),
// which sleeps instead of waking 1000 times a second. One per thread; not thread safe.
class WaitSet {
public:
    WaitSet();
    ~WaitSet();
    WaitSet(const WaitSet&) = delete;
    WaitSet& operator=(const WaitSet&) = delete;

    // A device's notification: an event object (Windows: the HANDLE DirectInput signals, auto-reset) or a file
    // descriptor that becomes readable (Linux: evdev). Its index, or -1 if it cannot be waited for.
    int addEvent(std::intptr_t source);
    // A UDP socket (SOCKET on Windows, a file descriptor elsewhere) that has a datagram to read. Its index, or -1.
    // Windows gives it an event (WSAEventSelect) for as long as this set lives.
    int addSocket(std::intptr_t socket);

    static constexpr int kTimedOut = -1;
    static constexpr int kFailed = -2;   // the system could not wait (failureText() says why); nothing was waited for

    // Until one of them has something (its index; the first if several, on Windows a socket with a datagram before
    // a device's event; a socket counts only while a datagram waits in it) or `deadlineNs` (nowNs()'s clock) is reached
    // (kTimedOut). A deadline already passed returns at once. Interrupted by a signal: kTimedOut early.
    int waitUntil(std::uint64_t deadlineNs);
    // How many sources were added.
    [[nodiscard]] int size() const;
    // Why the last waitUntil returned kFailed.
    [[nodiscard]] const std::string& failureText() const;

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

// The calling thread above normal priority. False with `error` set if the system refused.
bool raiseThreadPriority(std::string& error);

// Names the calling thread, so measure.ps1, Task Manager's details and debuggers show what it is ("wheelbri loop").
// Windows 10 1607 and later (SetThreadDescription, looked up at run time); Linux keeps the first 15 characters. Does
// nothing where the system has no names.
void nameThisThread(const char* name);

// "Windows", "Linux", "macOS".
[[nodiscard]] const char* name();

// The running program's own file, empty if unknown.
[[nodiscard]] std::filesystem::path executablePath();
// Windows' System32 folder, from Windows itself (not from an environment variable a user could change); "/usr/bin"
// elsewhere.
[[nodiscard]] std::filesystem::path systemFolder();
// Windows' build number as Windows itself says (7601 = Windows 7 SP1, 19045 = Windows 10 22H2, 22000+ = Windows 11),
// not the compatibility value GetVersionEx gives a program without a manifest; 0 elsewhere or when it cannot tell.
[[nodiscard]] std::uint32_t windowsBuild();

// Windows: the process that owns IPv4 UDP port `port` (bound to 127.0.0.1 or any address): its id, 0 when no process
// owns it (any more), nullopt when the system could not say. Elsewhere always nullopt. For SenderGate.
[[nodiscard]] std::optional<std::uint32_t> udpPortOwner(std::uint16_t port);
// Linux: whether IPv4 UDP port `port` (bound to 127.0.0.1 or any address) is a socket of this process's user, from
// /proc/net/udp: false when it is another user's, or nobody's (any more); nullopt when the system could not say.
// Elsewhere always nullopt. For SenderGate.
[[nodiscard]] std::optional<bool> udpPortIsOurUser(std::uint16_t port);
// The programs running now, one entry per process with its id: the program's file name on Windows ("NFS16.exe"); on
// Linux the first word of each process's command line (a Wine game's is its Windows path, "Z:\games\NFS16.exe"; after
// a wine/wine64/wine-preloader/wine64-preloader word, the next one), never the 15-character process name (a zombie or
// kernel thread has no command line and is no running game). nullopt when the system could not say (Windows: no
// snapshot; Linux: /proc unreadable; other systems: always). For GameDetector: a few milliseconds, never on the loop.
[[nodiscard]] std::optional<std::vector<RunningProgram>> runningPrograms();
// Windows: the user's Documents folder (where NFS 2015 keeps its settings; OneDrive may have moved it), empty when
// unknown. Elsewhere empty.
[[nodiscard]] std::filesystem::path documentsFolder();

// A file the user picks in the system's Open dialog, titled `title`, opening in `folder` with `fileName` filled in
// (it must exist; a link is returned as the link, never followed). nullopt when cancelled, and on systems without such
// a dialog (Linux for now: canPickFile() says so). Modal: call it from the window's thread, never from the loop.
[[nodiscard]] std::optional<std::filesystem::path> pickFile(const std::string& title,
                                                            const std::filesystem::path& folder,
                                                            const std::string& fileName);
[[nodiscard]] bool canPickFile();

// Windows: the full path of process `pid`'s program; empty when it cannot be read (and on other systems).
[[nodiscard]] std::filesystem::path processImage(std::uint32_t pid);
// Why the last processImage() on this thread could not open or read the process (also when the fallback by id then
// named it), e.g. "OpenProcess failed (error 5)"; empty when it could.
[[nodiscard]] std::string lastProcessImageError();

// Only one wheelbri-service session at a time on this computer: two would both read the wheel, both send state to
// the same port (the game would get both, interleaved) and both create the virtual devices. Held while it lives.
// Windows: a named mutex (released by Windows when the process dies). Elsewhere: an flock on a file in the
// runtime folder (released by the kernel when the process dies).
class SingleInstance {
public:
    // Null with `error` set ("another wheelbri-service is already running on this computer (wheelbri.exe, pid N,
    // its path): stop it first", naming each copy Windows lists; or why the lock could not be made).
    [[nodiscard]] static std::unique_ptr<SingleInstance> acquire(const std::string& name, std::string& error);
    ~SingleInstance();

    SingleInstance(const SingleInstance&) = delete;
    SingleInstance& operator=(const SingleInstance&) = delete;

private:
    struct Impl;
    explicit SingleInstance(std::unique_ptr<Impl> impl);
    std::unique_ptr<Impl> impl_;
};

// Windows: closing the console window, Ctrl+Break, logging off or shutting down call `requestStop` and then wait
// (up to about 4.5 s, what Windows allows) while `busy` says the session is still undoing itself, so the real wheel
// is shown again and the virtual devices are removed. Ctrl+C only calls `requestStop`. Elsewhere: nothing (the
// service handles SIGINT/SIGTERM itself).
void installConsoleStopHandler(void (*requestStop)(), bool (*busy)());

// Whether this process runs as Administrator (Windows, elevated). Always true elsewhere.
[[nodiscard]] bool isElevated();

// Whether this program was started from a command prompt (a terminal, cmd, PowerShell, MSYS2) rather than with a click
// (Explorer, a shortcut, a desktop entry). Call it before anything else opens a console.
[[nodiscard]] bool startedFromTerminal();

// A program run in the background with no console window and no input or output (stdin/out/err go to the
// null device). Arguments are UTF-8; argv[0] is the program's path. On Windows it runs in a job object: ending it
// (kill(), or this process ending) also ends everything it started (an installer's pnputil, for example).
class ChildProcess {
public:
    [[nodiscard]] static std::unique_ptr<ChildProcess> start(const std::vector<std::string>& argv, std::string& error);
    ~ChildProcess();   // kills it if it is still running

    ChildProcess(const ChildProcess&) = delete;
    ChildProcess& operator=(const ChildProcess&) = delete;

    // Its exit code once it has ended, nothing while it runs.
    [[nodiscard]] std::optional<int> poll();
    // Ends it now and waits for it.
    void kill();
    // Lets it run on by itself: neither this object nor this process ending stops it any more.
    void release();
    // Like release(), but poll() still reports its exit: for a child that must never be cut off halfway (an installer
    // changing a device's driver), even when this process ends first.
    void keepRunningAfterExit();

private:
    struct Impl;
    explicit ChildProcess(std::unique_ptr<Impl> impl);
    std::unique_ptr<Impl> impl_;
};

}  // namespace wheelbri::service::platform
