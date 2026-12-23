// Exercise the same dispatch, interpreter and logging code without a game DLL.
#include "common/log.h"
#include "cpu/dispatch.h"
#include "cpu/game_code.h"
#include "memory/memory.h"
#include "platform/platform.h"

#include <cstdlib>
#include <fstream>
#include <string_view>

constexpr uint32_t base = mem::CODE_BASE;
constexpr uint32_t stack = base + mem::PAGE;
static uint8_t ram[stack]{};
uint8_t *recomp_mem = ram;
bool mem::is_committed(uint32_t a) { return a >= base && a < stack; }
uint8_t *mem::ptr(uint32_t a) { return ram + a; }
std::filesystem::path platform::data_dir() { return std::filesystem::current_path(); }

#define CHECK(x) do { if (!(x)) fatal("test failure on line %d: %s", __LINE__, #x); } while (0)

static int calls;
static void native(Ctx *ctx) {
    ++calls;
    ctx->r[0] += 10;
    ctx->r[14] = 0xdeadbeef; // a compiled non-leaf function need not restore LR
    ctx->s[31] = 42;
    ctx->fpscr = 0x40000000;
}
static void unexpected(Ctx *) { fatal("dispatched a return PC as a new call"); }
static const RecompEntry entries[] = {
    {base + 0x10, unexpected}, {base + 0x100, native}, {base + 0x200, unexpected},
};
const RecompEntry *game_code::functions() { return entries; }
size_t game_code::function_count() { return std::size(entries); }

extern "C" void recomp_svc(Ctx *ctx, uint32_t imm, uint32_t pc) {
    CHECK(imm == 0x32 && pc == base + 0x46);
    CHECK(ctx->r[0] == 7 && ctx->q && ctx->ge == 9 && ctx->s[0] == 123);
    ctx->r[0] = 9;
    ctx->c = 1;
}

int main(int argc, char **argv) {
    dispatch::init(base + 0x300);
    Ctx ctx{};
    ctx.r[14] = base + 0x200;
    ctx.r[13] = stack;
    if (argc > 1) {
        std::string_view test = argv[1];
        if (test == "range") recomp_call_indirect(&ctx, base + 0x300);
        if (test == "align") recomp_call_indirect(&ctx, base + 2);
        if (test == "memory") {
            wr32(base, 0xe5910000); // ldr r0,[r1] spanning an unmapped page
            ctx.r[1] = stack - 2;
            recomp_call_indirect(&ctx, base);
        }
        if (test == "udf") {
            wr32(base, 0xe7f000f0);
            recomp_call_indirect(&ctx, base);
        }
        if (test == "loop") {
            wr32(base, 0xeafffffe); // b .
            recomp_call_indirect(&ctx, base);
        }
        return 2; // every negative test must have stopped with fatal()
    }

    recomp_call_indirect(&ctx, base + 0x100);
    CHECK(calls == 1 && ctx.r[0] == 10);
    CHECK(!std::filesystem::exists("arm-misses.tsv"));

    // ARM -> missing Thumb -> SVC -> ARM -> compiled BL -> ARM -> caller.
    wr32(base,        0xe92d4010); // push {r4, lr}
    wr32(base + 4,    0xe12fff33); // blx r3
    wr32(base + 8,    0x22800001); // addcs r0,r0,#1
    wr32(base + 0x0c, 0xeb00003b); // bl base+0x100
    wr32(base + 0x10, 0xee1d1f70); // mrc p15,0,r1,c13,c0,3
    wr32(base + 0x14, 0xe8bd8010); // pop {r4, pc}
    wr16(base + 0x40, 0x2005);     // movs r0,#5
    wr16(base + 0x42, 0x3002);     // adds r0,#2
    wr16(base + 0x44, 0x4600);     // mov r0,r0
    wr16(base + 0x46, 0xdf32);     // svc #0x32
    wr16(base + 0x48, 0x4770);     // bx lr
    for (int i = 0; i < 2; ++i) {
        ctx.r[14] = base + 0x200;
        ctx.r[3] = base + 0x41;
        ctx.q = 1;
        ctx.ge = 9;
        ctx.s[0] = 123;
        ctx.tls = 0x1ff82000;
        recomp_call_indirect(&ctx, base);
        CHECK(ctx.r[0] == 20 && ctx.r[1] == ctx.tls && ctx.r[13] == stack);
        CHECK(ctx.s[31] == 42 && ctx.fpscr == 0x40000000 && ctx.c && ctx.q && ctx.ge == 9);
    }
    CHECK(calls == 3);
    std::ifstream log("arm-misses.tsv");
    std::string line;
    CHECK(std::getline(log, line) && line.starts_with("kind\taddress"));
    CHECK(std::getline(log, line) && line.starts_with("entry\t0x00100000\tARM"));
    CHECK(std::getline(log, line) && line == "call\t0x00100040\tThumb\t0x00100041\t0x00100008\t0x00100004");
    CHECK(!std::getline(log, line)); // repeated misses were deduplicated

    // A missed Thumb entry tail-calls a compiled ARM function.
    wr16(base + 0x80, 0x4710); // bx r2
    ctx.r[2] = base + 0x100;
    ctx.r[14] = base + 0x200;
    recomp_call_indirect(&ctx, base + 0x81);
    CHECK(calls == 4 && ctx.r[0] == 30);

    // Hand-set LR, then branch to native code and resume in the interpreter.
    wr32(base + 0xa0, 0xe92d4010); // push {r4,lr}
    wr32(base + 0xa4, 0xe1a0e00f); // mov lr,pc
    wr32(base + 0xa8, 0xe12fff12); // bx r2
    wr32(base + 0xac, 0xe2800002); // add r0,r0,#2
    wr32(base + 0xb0, 0xe8bd8010); // pop {r4,pc}
    ctx.r[14] = base + 0x200;
    recomp_call_indirect(&ctx, base + 0xa0);
    CHECK(calls == 5 && ctx.r[0] == 42 && ctx.r[13] == stack);

    // Verify instruction semantics separately from the native-call bridge.
    auto execute = [&](uint32_t opcode) {
        wr32(base + 0xc0, opcode);
        wr32(base + 0xc4, 0xe12fff1e); // bx lr
        ctx.r[14] = base + 0x200;
        recomp_call_indirect(&ctx, base + 0xc0);
    };
    ctx.r[1] = 0x7fffffff;
    execute(0xe2910001); // adds r0,r1,#1
    CHECK(ctx.r[0] == 0x80000000 && ctx.n && !ctx.z && !ctx.c && ctx.v);
    execute(0x73a00001); // movvc r0,#1 (condition false)
    CHECK(ctx.r[0] == 0x80000000);
    ctx.r[1] = 0xffffffff;
    execute(0xe2910001);
    CHECK(!ctx.r[0] && !ctx.n && ctx.z && ctx.c && !ctx.v);
    ctx.r[1] = 2;
    execute(0xe1b00061); // movs r0,r1,rrx
    CHECK(ctx.r[0] == 0x80000001 && !ctx.c);
    ctx.r[1] = 0x11223344;
    execute(0xe6bf0f31); // rev r0,r1
    CHECK(ctx.r[0] == 0x44332211);
    ctx.r[1] = base + 0x400;
    wr16(ctx.r[1], 0xfffe);
    execute(0xe1d100f0); // ldrsh r0,[r1]
    CHECK(ctx.r[0] == 0xfffffffe);
    wr32(base + 0xd0, 0xe1910f9f); // ldrex r0,[r1]
    wr32(base + 0xd4, 0xe2800001); // add r0,r0,#1
    wr32(base + 0xd8, 0xe1812f90); // strex r2,r0,[r1]
    wr32(base + 0xdc, 0xe12fff1e);
    recomp_call_indirect(&ctx, base + 0xd0);
    CHECK(!ctx.r[2] && rd32(ctx.r[1]) == 0xffff);

    set_f32(&ctx, 0, 2.5f);
    set_f32(&ctx, 1, -4.0f);
    execute(0xee300a20); // vadd.f32 s0,s0,s1
    CHECK(get_f32(&ctx, 0) == -1.5f);
    set_f64(&ctx, 1, 3.5);
    set_f64(&ctx, 2, 4.0);
    execute(0xee210b02); // vmul.f64 d0,d1,d2
    CHECK(get_f64(&ctx, 0) == 14.0);
    execute(0xed810b00); // vstr d0,[r1]
    CHECK(rd32(ctx.r[1] + 4) == ctx.s[1] && rd32(ctx.r[1]) == ctx.s[0]);

    wr16(base + 0xe0, 0xb500); // push {lr}
    wr16(base + 0xe2, 0xf000); // bl base+0xf0
    wr16(base + 0xe4, 0xf805);
    wr16(base + 0xe6, 0x3001); // adds r0,#1
    wr16(base + 0xe8, 0xbd00); // pop {pc}
    wr16(base + 0xf0, 0x2029); // movs r0,#41
    wr16(base + 0xf2, 0x4770); // bx lr
    recomp_call_indirect(&ctx, base + 0xe1);
    CHECK(ctx.r[0] == 42 && ctx.r[13] == stack);
    return 0;
}
