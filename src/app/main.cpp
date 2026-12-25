#include "loader/dump.h"
#include "game/be4e.h"
#include "frontend/frontend.h"
#include "cpu/game_code.h"
#include "kernel/kernel.h"
#include "loader/loader.h"
#include "common/log.h"
#include "memory/memory.h"
#include "net/air.h"

#include <csignal>
#include <cstdlib>
#include <cstring>
#include <filesystem>

#ifdef _WIN32
#include <windows.h>
#else
#include <dlfcn.h>
#include <execinfo.h>
#include <sys/time.h>
#include <unistd.h>
#if defined(__linux__)
#include <ucontext.h> // the profiler (Linux only)
#endif

#include <algorithm>
#include <atomic>
#include <map>
#endif

namespace {
GameImage game;

// Validate the base title before loading any native game code.
void game_main(const std::filesystem::path &dump_path) {
    open_dump(dump_path);
    be4e::validate();
    mem::init();
    std::string why;
    if (!game_code::load_module(be4e::id, &why)) fatal("%s", why.c_str());
    game = load_game();
    kernel::init(game);
    if (net::air_wanted()) net::air_start(); // in the room from the start, so the others see us
    kernel::run(game);
}

#ifndef _WIN32
// report faults inside guest memory with the guest address
void on_fault(int sig, siginfo_t *info, void *) {
    uint32_t guest;
    char buf[160];
    int n;
    if (mem::guest_address(info->si_addr, &guest))
        n = std::snprintf(buf, sizeof buf, "fatal: guest memory fault at %08x (unmapped)\n", guest);
    else
        n = std::snprintf(buf, sizeof buf, "fatal: host fault (signal %d) at %p\n", sig, info->si_addr);
    (void)!write(2, buf, size_t(n));
    // not async-signal-safe, but the process is ending and this is what makes faults debuggable
    print_trace();
#if defined(__linux__)
    // where in the runtime it happened: "module(+offset)" lines for addr2line
    void *frames[32];
    int count = backtrace(frames, 32);
    Dl_info self{};
    dladdr(reinterpret_cast<void *>(&on_fault), &self);
    for (int i = 0; i < count; i++) {
        Dl_info d{};
        if (dladdr(frames[i], &d) && d.dli_fbase == self.dli_fbase)
            std::fprintf(stderr, "  host frame %d: KEY-3DS+%#lx\n", i,
                         (unsigned long)(uintptr_t(frames[i]) - uintptr_t(self.dli_fbase)));
    }
#endif
    if (fatal_hook) fatal_hook("The game stopped because of an internal error (see the log).");
    _exit(1);
}

void on_quit(int) { kernel::dump_threads(); }

// KEY3DS_PROFILE=<file>: samples the host program counter of whichever thread is using CPU
// (SIGPROF), and on SIGTERM/SIGINT writes "<count> <offset in executable>" lines for
// `addr2line -f -C -e KEY-3DS`
#if defined(__linux__) && defined(__x86_64__)
constexpr size_t PROFILE_MAX = 1 << 22;
uintptr_t *profile_samples;
std::atomic<size_t> profile_count{0};
const char *profile_path;

void on_prof(int, siginfo_t *, void *uc) {
    size_t i = profile_count.fetch_add(1, std::memory_order_relaxed);
    if (i < PROFILE_MAX) profile_samples[i] = uintptr_t(static_cast<ucontext_t *>(uc)->uc_mcontext.gregs[REG_RIP]);
}

void write_profile(int) {
    signal(SIGPROF, SIG_IGN);
    Dl_info info{};
    dladdr(reinterpret_cast<void *>(&write_profile), &info);
    uintptr_t base = uintptr_t(info.dli_fbase);
    std::map<uintptr_t, size_t> hist;
    size_t n = std::min(profile_count.load(), PROFILE_MAX);
    for (size_t i = 0; i < n; i++) hist[profile_samples[i]]++;
    // "<count> <offset>" for the game binary; "<count> lib:<library>:<symbol>" for shared libraries
    if (FILE *f = std::fopen(profile_path, "w")) {
        for (auto [pc, c] : hist) {
            Dl_info d{};
            if (dladdr(reinterpret_cast<void *>(pc), &d) && d.dli_fbase != info.dli_fbase) {
                const char *lib = d.dli_fname ? std::strrchr(d.dli_fname, '/') : nullptr;
                std::fprintf(f, "%zu lib:%s:%s:%#lx\n", c, lib ? lib + 1 : "?", d.dli_sname ? d.dli_sname : "?",
                             (unsigned long)(pc - uintptr_t(d.dli_fbase)));
            } else {
                std::fprintf(f, "%zu %#lx\n", c, (unsigned long)(pc - base));
            }
        }
        std::fclose(f);
    }
    _exit(0);
}

void start_profiler() {
    profile_path = std::getenv("KEY3DS_PROFILE");
    if (!profile_path) return;
    profile_samples = new uintptr_t[PROFILE_MAX];
    struct sigaction sa {};
    sa.sa_sigaction = on_prof;
    sa.sa_flags = SA_SIGINFO | SA_RESTART;
    sigaction(SIGPROF, &sa, nullptr);
    signal(SIGTERM, write_profile);
    signal(SIGINT, write_profile);
    itimerval t{{0, 1000}, {0, 1000}}; // 1 kHz of CPU time
    setitimer(ITIMER_PROF, &t, nullptr);
}
#else
void start_profiler() {}
#endif

void install_fault_handler() {
    signal(SIGQUIT, on_quit); // Ctrl+\ prints the guest threads
    start_profiler();
    struct sigaction sa {};
    sa.sa_sigaction = on_fault;
    sa.sa_flags = SA_SIGINFO;
    sigaction(SIGSEGV, &sa, nullptr);
    sigaction(SIGBUS, &sa, nullptr);
}
#else
void install_fault_handler() {}
#endif
} // namespace

#ifdef _WIN32
int wmain(int argc, wchar_t **argv) {
#else
int main(int argc, char **argv) {
#endif
    log_cfg::init();
    install_fault_handler();
    std::filesystem::path dump;
    for (int i = 1; i < argc; ++i) {
        const std::filesystem::path arg(argv[i]);
        if (arg == "--play") continue;
        if (arg == "--help" || arg == "-h") {
            std::printf("KEY-3DS - %s (USA)\nUsage: KEY-3DS [--play] [BE4E.cci|BE4E.3ds]\n"
                        "Without a path, use game.rom in settings.json or the default cartridge. Esc opens settings.\n"
                        "GPL-3.0-only. See LICENSE and THIRD-PARTY.txt.\n", be4e::title);
            return 0;
        }
        if (!dump.empty() || arg.empty() || argv[i][0] == '-') {
            std::fprintf(stderr, "Expected one unmodified BE4E USA dump. See --help.\n");
            return 2;
        }
        dump = arg;
    }
#ifdef _WIN32
    // Explorer allocates a private console. Keep an existing terminal and redirected test output.
    DWORD processes[2];
    if (dump.empty() && !std::getenv("KEY3DS_HIDDEN") && GetConsoleProcessList(processes, 2) == 1)
        FreeConsole();
#endif
    frontend::run(game_main, dump);
}
