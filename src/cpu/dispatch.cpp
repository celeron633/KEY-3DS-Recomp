#include "cpu/dispatch.h"

#include "common/log.h"
#include "cpu/game_code.h"
#include "cpu/interpreter/core.h"
#include "memory/memory.h"
#include "platform/platform.h"

#include <algorithm>
#include <cstdlib>
#include <fstream>
#include <mutex>
#include <set>
#include <string_view>
#include <utility>

namespace {
uint32_t text_end;
bool interpret_entry;

void record(const char *kind, uint32_t target, uint32_t lr, uint32_t site = 0) {
    static std::mutex lock;
    static std::set<std::pair<std::string, uint32_t>> seen;
    std::lock_guard guard(lock);
    if (!seen.emplace(kind, target).second) return;

    char line[160];
    std::snprintf(line, sizeof line, "%s\t0x%08x\t%s\t0x%08x\t0x%08x\t0x%08x",
                  kind, target & ~1u, target & 1 ? "Thumb" : "ARM", target, lr, site);
    LOG("[arm] %s", line);
    // Append immediately: fatal errors and normal shutdown both use _Exit.
    std::ofstream log(platform::data_dir() / "arm-misses.tsv", std::ios::app | std::ios::ate);
    if (log.tellp() == 0) log << "kind\taddress\tmode\ttarget\tlr\tsite\n";
    if (!(log << line << std::endl)) LOG("[arm] cannot write arm-misses.tsv");
}
} // namespace

void dispatch::init(uint32_t end) {
    text_end = end;
    const char *force = std::getenv("KEY3DS_INTERPRET_ENTRY");
    interpret_entry = force && std::string_view(force) == "1";
}

RecompFn dispatch::lookup(uint32_t addr) {
    addr &= ~1u;
    const RecompEntry *begin = game_code::functions(), *end = begin + game_code::function_count();
    auto it = std::lower_bound(begin, end, addr,
                               [](const RecompEntry &e, uint32_t a) { return e.addr < a; });
    return it != end && it->addr == addr ? it->fn : nullptr;
}

void dispatch::miss(uint32_t target, uint32_t lr, uint32_t site, bool call) {
    record(call ? "call" : "branch", target, lr, site);
}

uint8_t *dispatch::access(uint32_t addr, uint32_t size, uint32_t pc, uint32_t lr) {
    uint32_t last = addr + size - 1;
    if (last < addr || !mem::is_committed(addr) || !mem::is_committed(last)) {
        record("memory", pc, lr);
        fatal("ARM fallback: unmapped access %08x+%u at %08x (lr=%08x)", addr, size, pc, lr);
    }
    return mem::ptr(addr);
}

[[noreturn]] void dispatch::fault(uint32_t pc, uint32_t lr, uint32_t opcode, const char *reason) {
    record("fault", pc, lr);
    fatal("ARM fallback: %s at %08x (opcode=%08x lr=%08x)", reason, pc, opcode, lr);
}

extern "C" void recomp_call_indirect(Ctx *ctx, uint32_t target) {
    bool forced = interpret_entry && target == mem::CODE_BASE;
    if (!forced) {
        if (RecompFn fn = dispatch::lookup(target)) return fn(ctx);
    }
    record(forced ? "test" : "entry", target, ctx->r[14]);
    arm11::Cpu(*ctx).run(target, mem::CODE_BASE, text_end);
}

// These are traps inside an already running C function. There is no continuation
// here for a changed PC, so never return to a stale C label after a guest trap.
extern "C" void recomp_unhandled(Ctx *ctx, uint32_t addr, const char *what) {
    record("trap", addr, ctx->r[14]);
    fatal("unhandled instruction at %08x: %s (lr=%08x)", addr, what, ctx->r[14]);
}

extern "C" void recomp_coproc(Ctx *ctx, uint32_t addr, uint32_t raw) {
    record("coproc", addr, ctx->r[14]);
    fatal("unhandled coprocessor access at %08x: %08x (lr=%08x)", addr, raw, ctx->r[14]);
}
