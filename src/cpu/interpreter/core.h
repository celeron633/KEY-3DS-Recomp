#pragma once
#include "cpu/dispatch.h"

#include <bit>
#include <cstdint>
#include <cstring>
#include <optional>

namespace arm11 {
using Word = uint32_t;

constexpr Word sign_extend(Word value, unsigned bits) {
    Word sign = 1u << (bits - 1);
    return ((value & (sign * 2 - 1)) ^ sign) - sign;
}

// One instance per fallback invocation. Native functions and SVCs use the
// very same register file, including VFP state, flags and thread-local storage.
class Cpu {
public:
    explicit Cpu(Ctx &state) : ctx(state), r(state.r) {}
    void run(Word target, Word begin, Word end);

private:
    Ctx &ctx;
    Word (&r)[16];
    Word pc{}, op{}, next{}, budget{};
    bool thumb{};
    enum class Flow { Sequential, Jump, Exchange, Call } flow{};
    std::optional<Word> exclusive;

    Word site() const { return pc | Word(thumb); }
    [[noreturn]] void invalid(const char *why = "undefined instruction or trap") const {
        dispatch::fault(site(), r[14], op, why);
    }
    template<typename T> T read(Word addr) const {
        T value;
        std::memcpy(&value, dispatch::access(addr, sizeof(T), site(), r[14]), sizeof(T));
        return value;
    }
    template<typename T> void write(Word addr, T value) {
        std::memcpy(dispatch::access(addr, sizeof(T), site(), r[14]), &value, sizeof(T));
    }
    void branch(Word target, Flow kind = Flow::Jump) {
        if (kind == Flow::Call) r[14] = next;
        next = target & (target & 1 ? ~0u : ~3u);
        flow = kind;
    }
    void svc(Word imm);
    bool condition(unsigned cond) const;
    void nz(Word v) { ctx.n = v >> 31; ctx.z = !v; }
    void flags(Word v);
    Word shift(Word v, unsigned type, unsigned n, bool reg, Word &carry) const;
    void alu(unsigned code, unsigned dest, Word a, Word b, bool set, Word carry);
    void block(unsigned base, Word mask, bool load, bool up, bool pre, bool wb);
    void transfer(unsigned dest, Word addr, bool load, unsigned size, bool sign = false);
    void arm();
    void thumb16();
    void multiply();
    void media();
    void extra_memory();
    void coprocessor();
    template<typename T> void floating();
};
} // namespace arm11
