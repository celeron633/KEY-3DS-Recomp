#include "audio/dsp_hle.h"
#include "frontend/frontend.h"
#include "memory/memory.h"
#include "video/pica.h"

#include <algorithm>
#include <array>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace {
constexpr uint32_t counter = 0x7ffe, source = 0x3d24, status = 0x0d00, mixer = 0x2860;
using Region = std::array<uint8_t, 0x8000>;
Region a{}, b{};
std::array<int16_t, 4096> pcm{};
int frames = 0;
int16_t last_sample = 0;

void check(bool ok, const char *what) {
    if (!ok) {
        std::fprintf(stderr, "DSP frame test failed: %s\n", what);
        std::exit(1);
    }
}

template <typename T>
void put(Region &r, size_t offset, T value) {
    std::memcpy(r.data() + offset, &value, sizeof value);
}
} // namespace

uint8_t *mem::ptr(uint32_t addr) {
    check(addr == 0x1ff50000 || addr == 0x1ff70000, "unexpected DSP RAM address");
    return (addr == 0x1ff50000 ? a : b).data();
}

uint8_t *pica::phys(uint32_t addr, uint32_t size) {
    check(addr + size <= sizeof pcm, "sample address");
    return reinterpret_cast<uint8_t *>(pcm.data()) + addr;
}

void frontend::play_audio(const int16_t *samples, int count) {
    check(count == audio::SAMPLES_PER_FRAME, "output frame size");
    ++frames;
    last_sample = samples[2 * (count - 1)];
}

int main() {
    audio::reset();
    put(a, counter, uint16_t(0xfffe));
    put(b, counter, uint16_t(0xfffd));
    // Mono PCM16, unity gain, an embedded block followed by a queued block.
    // DSP 32-bit sample addresses and lengths store the high half first.
    pcm.fill(22);
    std::fill_n(pcm.begin(), 240, 11);
    put(a, mixer, 1u << 16);
    put(a, mixer + 4, 1.0f);
    put(a, source, (1u << 30) | (1u << 25) | (1u << 19) | (1u << 16));
    put(a, source + 4, 1.0f);
    a[source + 160] = 1;
    a[source + 180] = 5;
    put(a, source + 178, uint16_t(240));
    a[source + 190] = 1;
    a[source + 74] = 1;
    put(a, source + 78, uint16_t(480));
    put(a, source + 82, uint16_t(3200));
    a[source + 92] = 2;
    check(audio::tick() && b[status + 8] == 1, "initial submission");

    // The guest is busy reading music. The timer catches up across the block boundary.
    Region reply = b;
    check(!audio::tick() && last_sample == 11, "first block keeps playing");
    for (int i = 0; i < 8; ++i)
        check(!audio::tick() && last_sample == 22, "no duplicate interrupt or gap");
    check(frames == 10 && b == reply, "pending reply remains intact");

    put(b, counter, uint16_t(0xffff));
    check(audio::tick() && a[status + 8] == 2 && a[status + 1] == 1, "report queued block change");
    reply = a;
    check(!audio::tick() && a == reply, "preserve unread change flag");
    put(a, counter, uint16_t(0));
    check(audio::tick() && b[status + 8] == 2 && b[status + 1] == 0, "counter wrap and one-shot update");
    audio::reset();
    check(audio::tick() && !b[status], "reset accepts same counter");
    std::puts("DSP frame checks passed");
}
