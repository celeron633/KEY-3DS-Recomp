#include "common/log.h"

#include "recomp.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cstdarg>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <mutex>
#include <thread>
#include <vector>

namespace log_cfg {
bool svc = false;
bool ipc = false;
bool gpu = false;
bool dsp = false;

bool recent = false;

namespace {
constexpr size_t RECENT_LINES = 1 << 18, LINE = 128; // 32 MiB
char (*lines)[LINE];
size_t next_line = 0;
std::mutex recent_lock;
const auto start = std::chrono::steady_clock::now();
using AudioLine = std::array<char, 160>;
std::array<AudioLine, 8192> audio_lines;
size_t next_audio = 0;
std::mutex audio_mutex;

double elapsed() {
    return std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
}
} // namespace

void remember(const char *fmt, ...) {
    double s = elapsed();
    std::lock_guard lk(recent_lock);
    char *line = lines[next_line++ % RECENT_LINES];
    int n = std::snprintf(line, LINE, "%9.3f ", s);
    va_list args;
    va_start(args, fmt);
    std::vsnprintf(line + n, LINE - size_t(n), fmt, args);
    va_end(args);
}

void audio_event(const char *fmt, ...) {
    if (!recent && !dsp) return;
    AudioLine line{};
    int n = std::snprintf(line.data(), line.size(), "%9.3f ", elapsed());
    va_list args;
    va_start(args, fmt);
    std::vsnprintf(line.data() + n, line.size() - n, fmt, args);
    va_end(args);
    if (recent) {
        std::lock_guard lk(audio_mutex);
        audio_lines[next_audio++ % audio_lines.size()] = line;
    }
    LOG_DSP("%s", line.data());
}

bool save_audio(const std::filesystem::path &path) {
    if (!recent) return false;
    // Never hold the audio history lock during file I/O.
    std::vector<AudioLine> snapshot;
    snapshot.reserve(audio_lines.size());
    size_t first;
    {
        std::lock_guard lk(audio_mutex);
        first = next_audio - std::min(next_audio, audio_lines.size());
        for (size_t i = first; i < next_audio; ++i) snapshot.push_back(audio_lines[i % audio_lines.size()]);
    }
    std::ofstream file(path);
    file << "# seconds since start; earlier events omitted=" << first << '\n';
    for (const auto &line : snapshot) file << line.data() << '\n';
    file.close();
    return file.good();
}

std::FILE *open_text(const std::filesystem::path &path) {
#ifdef _WIN32
    return _wfopen(path.c_str(), L"w");
#else
    return std::fopen(path.c_str(), "w");
#endif
}

void save_recent(const std::filesystem::path &path) {
    if (!recent) return;
    std::FILE *f = open_text(path);
    if (!f) return;
    // A guest SVC can log while holding the kernel lock. Don't stall the DSP timer
    // behind the whole file write when F12 captures a full history.
    size_t end;
    {
        std::lock_guard lk(recent_lock);
        end = next_line;
    }
    char batch[512][LINE];
    for (size_t i = end - std::min(end, RECENT_LINES); i < end;) {
        size_t count;
        {
            std::lock_guard lk(recent_lock);
            // Skip entries that wrapped while the previous batch was written.
            i = std::max(i, next_line - std::min(next_line, RECENT_LINES));
            if (i >= end) break;
            size_t offset = i % RECENT_LINES;
            count = std::min({std::size(batch), end - i, RECENT_LINES - offset});
            std::memcpy(batch, lines + offset, count * LINE);
        }
        for (size_t j = 0; j < count; ++j) std::fprintf(f, "%s\n", batch[j]);
        i += count;
    }
    std::fclose(f);
}

void init() {
    if (!std::getenv("KEY3DS_NO_RECENT")) {
        lines = new char[RECENT_LINES][LINE];
        recent = true;
    }
    const char *t = std::getenv("RECOMP_TRACE");
    if (!t) return;
    svc = std::strstr(t, "svc") != nullptr;
    ipc = std::strstr(t, "ipc") != nullptr;
    gpu = std::strstr(t, "gpu") != nullptr;
    dsp = std::strstr(t, "dsp") != nullptr;
}
} // namespace log_cfg

namespace {
// last function entries on this thread (RECOMP_TRACE_CALLS builds)
constexpr int TRACE_LEN = 64;
struct TraceEntry {
    uint32_t addr, lr, sp;
};
thread_local TraceEntry trace[TRACE_LEN];
thread_local unsigned trace_pos = 0;

} // namespace

void print_trace() {
    if (!trace_pos) return;
    std::fprintf(stderr, "recent calls on this thread (oldest first):\n");
    unsigned n = trace_pos < TRACE_LEN ? trace_pos : TRACE_LEN;
    for (unsigned i = trace_pos - n; i < trace_pos; i++) {
        const TraceEntry &e = trace[i % TRACE_LEN];
        std::fprintf(stderr, "  %08x  (lr=%08x sp=%08x)\n", e.addr, e.lr, e.sp);
    }
}
extern "C" void recomp_trace_enter(const Ctx *ctx, uint32_t addr) {
    trace[trace_pos++ % TRACE_LEN] = {addr, ctx->r[14], ctx->r[13]};
}

void (*fatal_hook)(const char *message) = nullptr;

void fatal(const char *fmt, ...) {
    std::fflush(stdout);
    print_trace();
    char message[1024];
    va_list args;
    va_start(args, fmt);
    std::vsnprintf(message, sizeof message, fmt, args);
    va_end(args);
    std::fprintf(stderr, "fatal: %s\n", message);
    std::fflush(stderr);
    static std::atomic<bool> dying{false};
    if (dying.exchange(true)) {
        // let the first fatal caller keep its dialog open until dismissed and exit the process
        for (;;) std::this_thread::sleep_for(std::chrono::hours(1));
    }
    if (fatal_hook) fatal_hook(message);
    // _Exit: other host threads may be blocked inside the kernel, so skip static destructors
    std::_Exit(1);
}
