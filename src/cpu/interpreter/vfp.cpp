#include "core.h"
#include <cmath>

namespace arm11 {
void Cpu::coprocessor() {
    unsigned cp = op >> 8 & 15, rn = op >> 16 & 15, rd = op >> 12 & 15;
    bool load = op & (1 << 20), dbl = cp == 11;
    if (cp == 15) {
        switch (op & 0x0fff0fff) {
        case 0x0e1d0f70: r[rd] = ctx.tls; return;
        case 0x0e100f10: r[rd] = 0x410fb024; return;
        case 0x0e070f9a: case 0x0e070fba: case 0x0e070f95: return; // barriers
        default: invalid("unsupported CP15 access");
        }
    }
    if (!dbl && cp != 10) invalid("unsupported coprocessor");
    if (!(op & (1 << 25))) {
        bool pre = op & (1 << 24), up = op & (1 << 23), d = op & (1 << 22), wb = op & (1 << 21);
        if (!pre && !up && !wb) { // VMOV between two core registers and two S registers or a D register
            unsigned first = 2 * (op & 15) + (op >> 5 & 1);
            if (!d || (op & 0xd0) != 0x10 || first >= 31 || (dbl && (first & 1))) invalid();
            if (load) {
                r[rd] = ctx.s[first];
                r[rn] = ctx.s[first + 1];
            } else {
                ctx.s[first] = r[rd];
                ctx.s[first + 1] = r[rn];
            }
            return;
        }
        if (dbl && d) invalid();
        unsigned first = rd * 2 + d, count = op & 255;
        Word addr = r[rn], bytes = count * 4;
        if (pre && !wb) {
            addr += up ? bytes : -bytes;
            count = dbl ? 2 : 1;
        } else {
            if (pre == up) invalid();
            if (!up) addr -= bytes;
            if (dbl) count &= ~1u; // FLDMX/FSTMX include one extra word in writeback
        }
        if (!count || first + count > 32) invalid();
        for (unsigned i = 0; i < count; ++i, addr += 4) {
            if (load) ctx.s[first + i] = read<Word>(addr);
            else write(addr, ctx.s[first + i]);
        }
        if (wb) r[rn] += up ? bytes : -bytes;
    } else if (op & 16) {
        unsigned kind = op >> 21 & 7;
        if (!dbl && kind == 7) { // VMRS/VMSR
            if (load && rd == 15) flags(ctx.fpscr);
            else if (load) r[rd] = rn == 1 ? ctx.fpscr : rn == 0 ? 0x410120b4 : 0x40000000;
            else if (rn == 1) ctx.fpscr = r[rd];
        } else {
            if (kind > unsigned(dbl) || (dbl && (op & 128))) invalid();
            unsigned index = rn * 2 + (dbl ? kind : op >> 7 & 1);
            if (load) r[rd] = ctx.s[index];
            else ctx.s[index] = r[rd];
        }
    } else if (dbl) floating<double>();
    else floating<float>();
}

template<typename T> void Cpu::floating() {
    constexpr bool dbl = sizeof(T) == 8;
    unsigned vd = op >> 12 & 15, vn = op >> 16 & 15, vm = op & 15;
    unsigned d = op >> 22 & 1, n = op >> 7 & 1, m = op >> 5 & 1;
    unsigned code = ((op >> 20) & 8) | ((op >> 19) & 6) | (op >> 6 & 1);
    auto get = [&](unsigned reg, unsigned bit) -> T {
        if constexpr (dbl) {
            if (bit) invalid();
            return get_f64(&ctx, reg);
        } else return get_f32(&ctx, reg * 2 + bit);
    };
    auto put = [&](T value) {
        if constexpr (dbl) {
            if (d) invalid();
            set_f64(&ctx, vd, value);
        } else set_f32(&ctx, vd * 2 + d, value);
    };
    if (code == 15 && vn == 8) {
        Word src = ctx.s[vm * 2 + m];
        return put(n ? T(int32_t(src)) : T(src));
    }
    T b = get(vm, m);
    if (code == 15) {
        switch (vn) {
        case 0: return put(n ? std::abs(b) : b);
        case 1: return put(n ? std::sqrt(b) : -b);
        case 4: case 5: return vfp_cmp(&ctx, get(vd, d), vn == 5 ? T(0) : b);
        case 7:
            if (!n) invalid();
            if constexpr (dbl) set_f32(&ctx, vd * 2 + d, float(b));
            else {
                if (d) invalid();
                set_f64(&ctx, vd, b);
            }
            return;
        case 12: ctx.s[vd * 2 + d] = vfp_to_u32(b, n); return;
        case 13: ctx.s[vd * 2 + d] = vfp_to_s32(b, n); return;
        default: invalid();
        }
    }
    T a = get(vn, n);
    switch (code) {
    case 0: return put(get(vd, d) + a * b);
    case 1: return put(get(vd, d) - a * b);
    case 2: return put(a * b - get(vd, d));
    case 3: return put(-get(vd, d) - a * b);
    case 4: return put(a * b);
    case 5: return put(-(a * b));
    case 6: return put(a + b);
    case 7: return put(a - b);
    case 8: return put(a / b);
    default: invalid();
    }
}
} // namespace arm11
