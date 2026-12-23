// Included in memory.cpp. The linear heap, graphics and system pages retain
// upstream's normal reservation. The private heap gets a pagefile section,
// allowing a second mapping at the 4 KiB aligned addresses used by BE4E.
constexpr uint32_t arena = 0x0e000000, limit = 0x0f000000;
HANDLE heap_file;
void *reserve_be4e() {
    HANDLE self = GetCurrentProcess();
    auto p = static_cast<uint8_t *>(VirtualAlloc2(self,nullptr,SPACE,
        MEM_RESERVE | MEM_RESERVE_PLACEHOLDER,PAGE_NOACCESS,nullptr,0));
    if (!p) return nullptr;
    auto partition = [&](uint32_t a, size_t bytes) {
        if (!VirtualFree(p+a,bytes,MEM_RELEASE|MEM_PRESERVE_PLACEHOLDER))
            fatal("Cannot partition BE4E VM: %lu",GetLastError());
    };
    partition(0,HEAP_BASE);
    partition(HEAP_BASE,arena-HEAP_BASE);
    partition(arena,limit-arena);
    for (auto [addr,size] : {std::pair<size_t,size_t>{0,HEAP_BASE},{limit,SPACE-limit}})
        if (!VirtualAlloc2(self,p+addr,size,MEM_RESERVE|MEM_REPLACE_PLACEHOLDER,PAGE_NOACCESS,nullptr,0))
            fatal("Cannot reserve guest address range: %lu",GetLastError());
    heap_file = CreateFileMappingW(INVALID_HANDLE_VALUE,nullptr,PAGE_READWRITE,0,arena-HEAP_BASE,nullptr);
    if (!heap_file || !MapViewOfFile3(heap_file,self,p+HEAP_BASE,0,arena-HEAP_BASE,
                                      MEM_REPLACE_PLACEHOLDER,PAGE_READWRITE,nullptr,0))
        fatal("Cannot map BE4E heap: %lu",GetLastError());
    DWORD old;
    if (!VirtualProtect(p+HEAP_BASE,arena-HEAP_BASE,PAGE_NOACCESS,&old))
        fatal("Cannot protect BE4E heap");
    return p;
}

bool map_alias(uint32_t dest, uint32_t src, uint32_t size) {
    if (!size || ((src | dest | size) % PAGE) || src<HEAP_BASE || uint64_t(src)+size>arena ||
        dest<arena || uint64_t(dest)+size>limit) return false;
    for (uint32_t off=0;off<size;off+=PAGE)
        if (!is_committed(src+off) || is_committed(dest+off)) return false;
    // Split only on first use of a stack slot, preserve that slot on unmap.
    MEMORY_BASIC_INFORMATION mbi{};
    auto p = ptr(dest);
    if (!VirtualQuery(p,&mbi,sizeof mbi)) return false;
    if ((mbi.AllocationBase!=p || mbi.RegionSize!=size) &&
        !VirtualFree(p,size,MEM_RELEASE|MEM_PRESERVE_PLACEHOLDER)) return false;
    if (!MapViewOfFile3(heap_file,GetCurrentProcess(),p,src-HEAP_BASE,size,
                        MEM_REPLACE_PLACEHOLDER,PAGE_READWRITE,nullptr,0)) return false;
    for (uint32_t off=0;off<size;off+=PAGE) committed->set((dest+off)/PAGE);
    return true;
}

bool unmap_alias(uint32_t dest, uint32_t size) {
    if (!UnmapViewOfFile2(GetCurrentProcess(),ptr(dest),MEM_PRESERVE_PLACEHOLDER)) return false;
    for (uint32_t off=0;off<size;off+=PAGE) committed->reset((dest+off)/PAGE);
    return true;
}
