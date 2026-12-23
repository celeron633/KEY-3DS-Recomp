#include "core.h"

namespace arm11 {
void Cpu::thumb16() {
    unsigned d = op & 7, s = op >> 3 & 7, n = op >> 8 & 7, kind = op >> 6 & 3;
    Word imm = op & 255, offset = op >> 6 & 31;
    Word carry = ctx.c;
    bool load = op & 0x800;
    switch (op >> 12) {
    case 0: case 1:
        if (op < 0x1800) {
            r[d] = shift(r[s], op >> 11, offset, false, carry);
            ctx.c = carry;
            nz(r[d]);
        } else {
            Word x = op >> 6 & 7;
            alu(op & 512 ? 2 : 4, d, r[s], op & 1024 ? x : r[x], true, carry);
        }
        return;
    case 2: case 3: {
        constexpr unsigned codes[] = {13, 10, 4, 2};
        return alu(codes[op >> 11 & 3], n, r[n], imm, true, carry);
    }
    case 4: {
        if (load) return transfer(n, (r[15] & ~3u) + 4 * imm, true, 4);
        if (op & 1024) {
            d |= op >> 4 & 8;
            Word m = r[op >> 3 & 15];
            switch (op >> 8 & 3) {
            case 0: return alu(4, d, r[d], m, false, carry);
            case 1: return alu(10, d, r[d], m, true, carry);
            case 2: return alu(13, d, 0, m, false, carry);
            default:
                if (op & 7) invalid();
                return branch(m, op & 128 ? Flow::Call : Flow::Exchange);
            }
        }
        unsigned code = op >> 6 & 15;
        if ((code >= 2 && code <= 4) || code == 7) {
            r[d] = shift(r[d], code == 7 ? 3 : code - 2, r[s], true, carry);
            ctx.c = carry;
            nz(r[d]);
        } else if (code == 13) {
            r[d] *= r[s];
            nz(r[d]);
        } else if (code == 9) {
            alu(3, d, r[s], 0, true, carry);
        } else alu(code, d, r[d], r[s], true, carry);
        return;
    }
    case 5: {
        constexpr unsigned sizes[] = {4, 2, 1, 1, 4, 2, 1, 2};
        unsigned code = op >> 9 & 7;
        return transfer(d, r[s] + r[op >> 6 & 7], code >= 3, sizes[code], code == 3 || code == 7);
    }
    case 6: return transfer(d, r[s] + offset * 4, load, 4);
    case 7: return transfer(d, r[s] + offset, load, 1);
    case 8: return transfer(d, r[s] + offset * 2, load, 2);
    case 9: return transfer(n, r[13] + imm * 4, load, 4);
    case 10:
        r[n] = (load ? r[13] : r[15] & ~3u) + imm * 4;
        return;
    case 11:
        switch (op >> 8 & 15) {
        case 0: r[13] += (imm & 127) * (imm & 128 ? -4 : 4); break;
        case 2: {
            unsigned width = kind & 1 ? 8 : 16;
            r[d] = kind & 2 ? r[s] & ((1u << width) - 1) : sign_extend(r[s], width);
            break;
        }
        case 4: case 5: case 12: case 13:
            if (op & 256) imm |= 1u << (load ? 15 : 14);
            return block(13, imm, load, load, !load, true);
        case 10:
            if (kind == 0) r[d] = rev32(r[s]);
            else if (kind == 1) r[d] = std::rotr(rev32(r[s]), 16);
            else if (kind == 3) r[d] = sign_extend(rev32(r[s]) >> 16, 16);
            else invalid();
            break;
        case 15:
            if (imm) invalid(); // only NOP
            break;
        default: invalid();
        }
        return;
    case 12: return block(n, imm, load, true, false, true);
    case 13: {
        unsigned cond = op >> 8 & 15;
        if (cond == 15) return svc(imm);
        if (cond == 14) invalid();
        if (condition(cond)) branch((r[15] + sign_extend(imm << 1, 9)) | 1);
        return;
    }
    case 14:
        if (!load) return branch((r[15] + sign_extend(op << 1, 12)) | 1);
        return branch((r[14] + ((op & 2047) << 1)) & ~3u, Flow::Call); // BLX suffix
    case 15:
        if (!load) r[14] = r[15] + sign_extend(op << 12, 23); // BL/BLX prefix
        else branch((r[14] + ((op & 2047) << 1)) | 1, Flow::Call);
        return;
    }
}
} // namespace arm11
