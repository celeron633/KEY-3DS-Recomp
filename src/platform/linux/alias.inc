// Included by memory.cpp. Keep the heap and its stack aliases backed by the
// same file, even while a heap page is inaccessible.
namespace {
constexpr uint32_t arena = 0x0e000000, limit = 0x0f000000;
int heap_file = -1;

void *reserve_be4e() {
    if (host_page_size() != PAGE) fatal("BE4E requires 4 KiB host pages");
    auto base = static_cast<uint8_t *>(mmap(nullptr, SPACE, PROT_NONE,
                                           MAP_PRIVATE | MAP_ANONYMOUS | MAP_NORESERVE, -1, 0));
    if (base == MAP_FAILED) return nullptr;
    heap_file = memfd_create("be4e-heap", MFD_CLOEXEC);
    if (heap_file < 0 || ftruncate(heap_file, arena - HEAP_BASE) ||
        mmap(base + HEAP_BASE, arena - HEAP_BASE, PROT_NONE, MAP_SHARED | MAP_FIXED, heap_file, 0) == MAP_FAILED)
        fatal("Cannot map BE4E heap");
    return base;
}

bool alias_range(uint32_t dest, uint32_t size) {
    return size && !((dest | size) % PAGE) && dest >= arena && uint64_t(dest) + size <= limit;
}
} // namespace

bool map_alias(uint32_t dest, uint32_t src, uint32_t size) {
    if (!alias_range(dest, size) || src % PAGE || src < HEAP_BASE || uint64_t(src) + size > arena) return false;
    for (uint32_t off = 0; off < size; off += PAGE)
        if (!is_committed(src + off) || is_committed(dest + off)) return false;
    if (mmap(ptr(dest), size, PROT_READ | PROT_WRITE, MAP_SHARED | MAP_FIXED, heap_file, src - HEAP_BASE) == MAP_FAILED)
        return false;
    for (uint32_t off = 0; off < size; off += PAGE) committed->set((dest + off) / PAGE);
    return true;
}

bool unmap_alias(uint32_t dest, uint32_t size) {
    if (!alias_range(dest, size)) return false;
    for (uint32_t off = 0; off < size; off += PAGE)
        if (!is_committed(dest + off)) return false;
    // Leave no gap in the 4 GiB reservation.
    if (mmap(ptr(dest), size, PROT_NONE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED, -1, 0) == MAP_FAILED)
        return false;
    for (uint32_t off = 0; off < size; off += PAGE) committed->reset((dest + off) / PAGE);
    return true;
}
