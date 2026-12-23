#include "core.h"
#include <vector>

namespace arm11 {
void Cpu::run(Word target, Word begin, Word end) {
    const Word outer = r[14];
    std::vector<Word> returns;
    next = target;
    for (;;) {
        thumb = next & 1;
        pc = next & ~1u;
        Word size = thumb ? 2 : 4;
        op = 0;
        if (pc < begin || pc >= end || end - pc < size || pc % size) invalid("invalid instruction address");
        if (++budget > 10'000'000) invalid("instruction limit");

        flow = Flow::Sequential;
        next += size;
        r[15] = pc + 2 * size; // guest-visible PC includes the pipeline offset
        if (thumb) {
            op = read<uint16_t>(pc);
            thumb16();
        } else {
            op = read<Word>(pc);
            if (condition(op >> 28)) arm();
        }
        if (flow == Flow::Sequential) continue;

        Word expected = returns.empty() ? outer : returns.back();
        // MOV lr,pc followed by BX Rm is a call with a hand-set link.
        bool call = flow == Flow::Call ||
                    (flow == Flow::Exchange && r[14] == site() + size && r[14] != expected && next != r[14]);
        r[15] = next & ~1u;
        if (call) {
            returns.push_back(r[14]);
        } else if (next == expected) {
            // A return PC can itself have a function table entry.
            if (returns.empty()) return;
            returns.pop_back();
            continue;
        }
        if (auto fn = dispatch::lookup(next)) {
            exclusive.reset();
            fn(&ctx);
            // Native code returns via the host stack and may have clobbered LR.
            if (returns.empty()) return;
            next = returns.back();
            returns.pop_back();
            budget = 0;
        } else if (call || flow == Flow::Exchange) {
            dispatch::miss(next, r[14], site(), call);
        }
    }
}

void Cpu::svc(Word imm) {
    r[15] = next & ~1u;
    recomp_svc(&ctx, imm, pc);
    exclusive.reset();
    budget = 0;
}

bool Cpu::condition(unsigned cond) const {
    switch (cond) {
    case 0: return ctx.z;
    case 1: return !ctx.z;
    case 2: return ctx.c;
    case 3: return !ctx.c;
    case 4: return ctx.n;
    case 5: return !ctx.n;
    case 6: return ctx.v;
    case 7: return !ctx.v;
    case 8: return ctx.c && !ctx.z;
    case 9: return !ctx.c || ctx.z;
    case 10: return ctx.n == ctx.v;
    case 11: return ctx.n != ctx.v;
    case 12: return !ctx.z && ctx.n == ctx.v;
    case 13: return ctx.z || ctx.n != ctx.v;
    default: return true; // AL or the unconditional instruction space
    }
}

void Cpu::flags(Word v) {
    ctx.n = v >> 31;
    ctx.z = v >> 30 & 1;
    ctx.c = v >> 29 & 1;
    ctx.v = v >> 28 & 1;
}

Word Cpu::shift(Word v, unsigned type, unsigned n, bool reg, Word &carry) const {
    if (!reg && !n && type == 3) {
        carry = v & 1;
        return (ctx.c << 31) | (v >> 1); // RRX
    }
    if (!reg && !n && type) n = 32;
    switch (type) {
    case 0: return lsl_rc(v, n, &carry);
    case 1: return lsr_rc(v, n, &carry);
    case 2: return asr_rc(v, n, &carry);
    default: return ror_rc(v, n, &carry);
    }
}

void Cpu::alu(unsigned code, unsigned dest, Word a, Word b, bool set, Word carry) {
    Word value, overflow = ctx.v;
    switch (code) {
    case 0: case 8: value = a & b; break;
    case 1: case 9: value = a ^ b; break;
    case 2: case 10: value = add_cv(a, ~b, 1, &carry, &overflow); break;
    case 3: value = add_cv(b, ~a, 1, &carry, &overflow); break;
    case 4: case 11: value = add_cv(a, b, 0, &carry, &overflow); break;
    case 5: value = add_cv(a, b, ctx.c, &carry, &overflow); break;
    case 6: value = add_cv(a, ~b, ctx.c, &carry, &overflow); break;
    case 7: value = add_cv(b, ~a, ctx.c, &carry, &overflow); break;
    case 12: value = a | b; break;
    case 13: value = b; break;
    case 14: value = a & ~b; break;
    default: value = ~b; break;
    }
    bool test = code >= 8 && code <= 11;
    if (!test && dest == 15) {
        if (set) invalid("exception return in user mode");
        return branch((value & ~1u) | Word(thumb));
    }
    if (!test) r[dest] = value;
    if (set) {
        nz(value);
        ctx.c = carry;
        ctx.v = overflow;
    }
}

void Cpu::transfer(unsigned dest, Word addr, bool load, unsigned size, bool sign) {
    if (size == 8 && (dest >= 14 || dest % 2)) invalid();
    if (!load) {
        if (size == 1) write<uint8_t>(addr, uint8_t(r[dest]));
        else if (size == 2) write<uint16_t>(addr, uint16_t(r[dest]));
        else if (size == 4) write(addr, r[dest]);
        else write(addr, uint64_t(r[dest]) | (uint64_t(r[dest + 1]) << 32));
    } else if (size == 8) {
        auto v = read<uint64_t>(addr);
        r[dest] = Word(v);
        r[dest + 1] = Word(v >> 32);
    } else {
        Word v = size == 1 ? read<uint8_t>(addr) : size == 2 ? read<uint16_t>(addr) : read<Word>(addr);
        if (dest == 15) return branch(v);
        r[dest] = sign ? sign_extend(v, size * 8) : v;
    }
}

void Cpu::block(unsigned base, Word mask, bool load, bool up, bool pre, bool wb) {
    if (!mask || base == 15) invalid();
    Word bytes = 4 * std::popcount(mask);
    Word addr = r[base] - (up ? 0 : bytes) + (pre == up ? 4 : 0);
    Word final_base = up ? r[base] + bytes : r[base] - bytes;
    for (Word list = mask; list; list &= list - 1, addr += 4)
        transfer(std::countr_zero(list), addr, load, 4);
    if (wb && !(load && (mask & (1u << base)))) r[base] = final_base;
}
} // namespace arm11
