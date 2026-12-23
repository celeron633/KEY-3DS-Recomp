#include "core.h"

namespace arm11 {
namespace {
int64_t half(Word v, bool top) { return int16_t(top ? v >> 16 : v); }
uint64_t pair(Word hi, Word lo) { return (uint64_t(hi) << 32) | lo; }
}

void Cpu::arm() {
    unsigned group = op >> 25 & 7;
    unsigned rn = op >> 16 & 15, rd = op >> 12 & 15, rm = op & 15, rs = op >> 8 & 15;
    bool pre = op & (1 << 24), up = op & (1 << 23), wb = op & (1 << 21), load = op & (1 << 20);
    if (group == 5) {
        Word target = r[15] + sign_extend(op << 2, 26);
        if (op >> 28 == 15) return branch(target | (Word(pre) << 1) | 1, Flow::Call);
        return branch(target, pre ? Flow::Call : Flow::Jump);
    }
    if (op >> 28 == 15) {
        if (op == 0xf57ff01f) return exclusive.reset(); // CLREX
        if ((op & 0x0d70f000) == 0x0550f000) return; // PLD
        invalid();
    }
    if (group == 7 && pre) return svc(op & 0xffffff);
    if (group >= 6) return coprocessor();
    if (group == 4) {
        if (op & (1 << 22)) invalid("privileged block transfer");
        return block(rn, op & 0xffff, load, up, pre, wb);
    }
    Word carry = ctx.c;
    if (group == 3 && (op & 16)) return media();
    if (group >= 2) {
        Word offset = group == 2 ? op & 4095 : shift(r[rm], op >> 5 & 3, op >> 7 & 31, false, carry);
        Word address = r[rn] + (up ? offset : -offset);
        transfer(rd, pre ? address : r[rn], load, (op & (1 << 22)) ? 1 : 4);
        if ((!pre || wb) && !(load && rd == rn)) r[rn] = address;
        return;
    }

    if (!group && (op & 0x90) == 0x90) {
        if (op & 0x60) return extra_memory();
        if (!pre) return multiply();
        Word addr = r[rn];
        if (!up) { // SWP/SWPB
            if ((op & 0x00300f00) || rd == 15) invalid();
            Word old = r[rm];
            bool byte = op & (1 << 22);
            transfer(rd, addr, true, byte ? 1 : 4);
            if (byte) write<uint8_t>(addr, uint8_t(old));
            else write(addr, old);
        } else {
            constexpr unsigned sizes[] = {4, 8, 1, 2};
            auto size = sizes[op >> 21 & 3];
            if (load) {
                transfer(rd, addr, true, size);
                exclusive = addr;
            } else {
                bool ok = exclusive == addr;
                if (ok) transfer(rm, addr, false, size);
                r[rd] = !ok;
                exclusive.reset();
            }
        }
        return;
    }

    Word b = 0, a = r[rn];
    if (group) {
        b = std::rotr(op & 255, int(2 * rs));
        if (rs) carry = b >> 31;
    }
    if ((op & 0x01900000) == 0x01000000) {
        if ((op & 0x0fffffd0) == 0x012fff10)
            return branch(r[rm], op & 32 ? Flow::Call : Flow::Exchange);
        if ((op & 0x0fff0ff0) == 0x016f0f10) {
            r[rd] = clz32(r[rm]);
        } else if ((op & 0x0fff0fff) == 0x010f0000) {
            r[rd] = (ctx.n << 31) | (ctx.z << 30) | (ctx.c << 29) | (ctx.v << 28) |
                    (ctx.q << 27) | (ctx.ge << 16) | 0x10;
        } else if ((op & 0x0ff0fff0) == 0x0120f000 || (op & 0x0ff0f000) == 0x0320f000) {
            Word psr = group ? b : r[rm];
            if (rn & 8) {
                flags(psr);
                ctx.q = psr >> 27 & 1;
            }
            if (rn & 4) ctx.ge = psr >> 16 & 15;
        } else if (!group && (op & 0xf0) == 0x50) {
            int64_t y = int32_t(a);
            if (op & (1 << 22)) y = int32_t(sat_s32(y * 2, &ctx.q));
            r[rd] = sat_s32(int32_t(r[rm]) + (wb ? -y : y), &ctx.q);
        } else if (!group && (op & 0x90) == 0x80) {
            unsigned kind = op >> 21 & 3;
            int64_t y = half(r[rs], op & 64);
            int64_t p = kind == 1 ? (int32_t(r[rm]) * y) >> 16 : half(r[rm], op & 32) * y;
            if (kind == 2) {
                uint64_t sum = pair(a, r[rd]) + p;
                r[rd] = Word(sum);
                r[rn] = Word(sum >> 32);
            } else {
                if (kind == 0 || (kind == 1 && !(op & 32))) p += int32_t(r[rd]);
                if (int32_t(p) != p) ctx.q = 1;
                r[rn] = Word(p);
            }
        } else invalid();
        return;
    }
    if (!group) {
        bool reg = op & 16;
        Word m = r[rm];
        if (reg && rm == 15) m += 4;
        if (reg && rn == 15) a += 4;
        b = shift(m, op >> 5 & 3, reg ? r[rs] : op >> 7 & 31, reg, carry);
    }
    alu(op >> 21 & 15, rd, a, b, load, carry);
}

void Cpu::extra_memory() {
    unsigned rn = op >> 16 & 15, rd = op >> 12 & 15, type = op >> 5 & 3;
    bool pre = op & (1 << 24), load = op & (1 << 20);
    Word offset = op & (1 << 22) ? ((op >> 4) & 0xf0) | (op & 15) : r[op & 15];
    Word address = r[rn] + (op & (1 << 23) ? offset : -offset);
    bool dual = !load && type != 1;
    if (dual) load = type == 2;
    transfer(rd, pre ? address : r[rn], load, dual ? 8 : type == 2 ? 1 : 2, !dual && type != 1);
    if ((!pre || (op & (1 << 21))) && !(load && rd == rn)) r[rn] = address;
}

void Cpu::multiply() {
    unsigned kind = op >> 21 & 7, hi = op >> 16 & 15, lo = op >> 12 & 15;
    Word a = r[op & 15], b = r[op >> 8 & 15];
    bool set = op & (1 << 20);
    if (kind <= 1) {
        r[hi] = a * b + (kind ? r[lo] : 0);
        if (set) nz(r[hi]);
        return;
    }
    if (kind == 3 || (kind == 2 && set)) invalid();
    uint64_t result = kind >= 6 ? uint64_t(int64_t(int32_t(a)) * int32_t(b)) : uint64_t(a) * b;
    if (kind == 2) result += uint64_t(r[hi]) + r[lo]; // UMAAL
    if (kind & 1) result += pair(r[hi], r[lo]);
    r[hi] = Word(result >> 32);
    r[lo] = Word(result);
    if (set) {
        ctx.n = r[hi] >> 31;
        ctx.z = !result;
    }
}

void Cpu::media() {
    unsigned rn = op >> 16 & 15, rd = op >> 12 & 15;
    unsigned family = op >> 23 & 3, x = op >> 20 & 7, y = op >> 5 & 7;
    Word a = r[rn], m = r[op & 15], b = r[op >> 8 & 15];
    if (family == 0) {
        if (!(x & 3) || y == 5 || y == 6) invalid();
        r[rd] = recomp_parallel(&ctx, x > 4 ? x - 2 : x - 1, y == 7 ? 5 : y, a, m);
    } else if (family == 1) {
        unsigned shift_by = op >> 7 & 31;
        bool right = op & 64;
        Word shifted = right ? asr_r(m, shift_by ? shift_by : 32) : m << shift_by;
        auto saturate = [&](int32_t v) {
            unsigned width = op >> 16 & 31;
            return x & 4 ? usat(v, width, &ctx.q) : ssat(v, width + 1, &ctx.q);
        };
        if (!x && !(y & 1)) {
            Word mask = right ? 0xffff : 0xffff0000;
            r[rd] = (a & ~mask) | (shifted & mask);
        } else if (!x && y == 5) r[rd] = sel(ctx.ge, a, m);
        else if ((x & 2) && !(y & 1)) r[rd] = saturate(int32_t(shifted));
        else if ((x == 2 || x == 6) && y == 1) {
            Word low = saturate(int16_t(m));
            Word high = saturate(int16_t(m >> 16));
            r[rd] = (low & 65535) | (high << 16);
        } else if (y == 3 && (x & 3) != 1) {
            Word v = std::rotr(m, int((op >> 10 & 3) * 8));
            if (rn == 15) a = 0;
            auto extend = [&](Word n, unsigned width) {
                return x & 4 ? n & ((1u << width) - 1) : sign_extend(n, width);
            };
            if (x & 3) r[rd] = a + extend(v, x & 1 ? 16 : 8);
            else r[rd] = ((a + extend(v, 8)) & 65535) | ((a + (extend(v >> 16, 8) << 16)) & 0xffff0000);
        } else if (x == 3 && y == 1) r[rd] = rev32(m);
        else if (x == 3 && y == 5) r[rd] = std::rotr(rev32(m), 16);
        else if (x == 7 && y == 5) r[rd] = sign_extend(rev32(m) >> 16, 16);
        else invalid();
    } else if (family == 2 && (x == 0 || x == 4) && y < 4) {
        if (y & 1) b = std::rotr(b, 16);
        int64_t sum = half(m, false) * half(b, false) + (y & 2 ? -1 : 1) * half(m, true) * half(b, true);
        if (x == 4) {
            uint64_t v = pair(a, r[rd]) + sum;
            r[rn] = Word(v >> 32);
            r[rd] = Word(v);
        } else {
            if (rd != 15) sum += int32_t(r[rd]);
            if (sum != int32_t(sum)) ctx.q = 1;
            r[rn] = Word(sum);
        }
    } else if (family == 2 && x == 5 && (y < 2 || y >= 6)) {
        uint64_t product = uint64_t(int64_t(int32_t(m)) * int32_t(b));
        uint64_t acc = rd == 15 ? 0 : pair(r[rd], 0);
        r[rn] = Word((acc + (y >= 6 ? -product : product) + (y & 1 ? 0x80000000u : 0)) >> 32);
    } else if (family == 3 && !x && !y) {
        r[rn] = recomp_usad8(m, b) + (rd == 15 ? 0 : r[rd]);
    } else invalid();
}
} // namespace arm11
