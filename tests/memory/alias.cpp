#include "memory/memory.h"

#include <cstdio>
#include <cstdlib>

namespace {
void check(bool ok, const char *message) {
    if (!ok) {
        std::fprintf(stderr, "alias: %s\n", message);
        std::exit(1);
    }
}
} // namespace

int main() {
    constexpr uint32_t src = mem::HEAP_BASE + mem::PAGE, dest = 0x0e000000, size = 0x10000;
    mem::init();
    check(!mem::map_alias(dest, src, size), "uncommitted heap accepted");
    mem::commit(src, size);
    check(!mem::map_alias(dest, src + 1, size), "unaligned source accepted");
    check(!mem::map_alias(dest, src, 0), "empty alias accepted");
    mem::write32(src, 42);
    check(mem::map_alias(dest, src, size), "first mapping failed");
    check(!mem::map_alias(dest, src, size), "duplicate mapping accepted");
    check(mem::read32(dest) == 42, "heap write invisible to alias");
    mem::write32(dest + size - 4, 123);
    check(mem::read32(src + size - 4) == 123, "alias write invisible to heap");
    check(mem::unmap_alias(dest, size) && !mem::is_committed(dest), "unmap failed");
    check(mem::read32(src) == 42, "unmap damaged heap");
    mem::decommit(src, size);
    mem::commit(src, size);
    check(mem::map_alias(dest, src, size), "slot reuse failed");
    check(mem::read32(dest) == 0 && mem::read32(dest + size - 4) == 0, "stale heap contents");
    mem::write32(src, 7);
    check(mem::read32(dest) == 7, "recommit lost shared backing");
    check(mem::unmap_alias(dest, size), "second unmap failed");
    std::puts("Heap alias tests passed");
}
