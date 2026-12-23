#include "hle/shared_font.h"
#include "hle/service.h"
#include "memory/memory.h"
#include "common/log.h"
#include "platform/font.h"
#include <vector>
#include <cstring>

// This title runs in US English. Use the local Windows face, never a system ROM.
namespace hle {
namespace {
constexpr uint32_t base = mem::LINEAR_BASE + 0x06004000; // system area, beyond the app's 64 MiB
constexpr uint32_t finf = 0x94, tglp = 0xb4, sheets = 0x100;
constexpr int first = 32, count = 224, per_sheet = 100, sheet_size = 256 * 256 / 2;
constexpr int pages = (count + per_sheet - 1) / per_sheet;
constexpr uint32_t cwdh = sheets + pages * sheet_size, cmap = cwdh + 16 + 3 * count;
constexpr uint32_t total = cmap + 24;

void build_font(uint8_t *p) {
    auto word = [p](int off, uint32_t val) { std::memcpy(p+off, &val, 4); };
    auto half = [p](int off, uint16_t val) { std::memcpy(p+off, &val, 2); };
    auto section = [&](int off, const char *tag, uint32_t size) {
        std::memcpy(p+off, tag, 4);
        word(off+4, size);
    };
    word(0, 2); word(4, 1); word(8, total-0x80);
    std::memcpy(p+0x80, "CFNU", 4);
    half(0x84, 0xfeff); half(0x86, 20);
    word(0x88, 0x03000000); word(0x8c, total-0x80); word(0x90, 4);
    section(finf, "FINF", 32);
    p[finf+8]=1; p[finf+9]=25; half(finf+10, '?'-first);
    p[finf+13]=24; p[finf+14]=16; p[finf+15]=1;
    word(finf+16, base+tglp+8); word(finf+20, base+cwdh+8); word(finf+24, base+cmap+8);
    p[finf+28]=24; p[finf+29]=24; p[finf+30]=19;
    section(tglp, "TGLP", cwdh-tglp);
    p[tglp+8]=24; p[tglp+9]=24; p[tglp+10]=19; p[tglp+11]=24;
    word(tglp+12, sheet_size); half(tglp+16, pages); half(tglp+18, 11); // PICA A4
    half(tglp+20, 10); half(tglp+22, 10); half(tglp+24, 256); half(tglp+26, 256);
    word(tglp+28, base+sheets);
    section(cwdh, "CWDH", cmap-cwdh); half(cwdh+10, count-1);
    section(cmap, "CMAP", 24); half(cmap+8, first); half(cmap+10, first+count-1);

    std::vector<platform::Glyph> glyphs(count);
    platform::rasterize_font(first, glyphs);
    int ink = 0;
    for (int i = 0; i < count; ++i) {
        p[cwdh+16+3*i+1]=24;
        p[cwdh+16+3*i+2]=glyphs[i].advance;
        for (int y=0;y<24;y++) for (int x=0;x<24;x++) {
            int u=1+(i%10)*25+x, v=1+(i%per_sheet/10)*25+y;
            int index=((v/8)*32 + u/8)*64;
            for (int b=0;b<3;b++) index |= (((u>>b)&1) | (((v>>b)&1)<<1)) << (2*b);
            int a = glyphs[i].alpha[y*24+x];
            ink+=a;
            p[sheets+(i/per_sheet)*sheet_size+index/2] |= uint8_t(a<<((index&1)*4));
        }
    }
    if (!ink) fatal("Shared font sheets are empty");
}
} // namespace

void shared_font(Request &req) {
    // The kernel lock serializes requests. Return a fresh handle to the same block.
    static auto block=[] {
        auto sm=std::make_shared<kernel::SharedMemory>();
        sm->name="SharedFont";
        sm->address=base;
        sm->size=uint32_t(mem::page_up(total));
        for (uint32_t a=base;a<base+sm->size;a+=mem::PAGE)
            if (mem::is_committed(a)) fatal("Shared font overlaps guest page %08x",a);
        mem::commit(base,sm->size);
        build_font(mem::ptr(base));
        kernel::k().regions[base]={sm->size,1,6};
        sm->mapped=true;
        LOG("APT GetSharedFont: CFNU at %08x (%u bytes, %d glyph slots)",base,total,count);
        return sm;
    }();
    auto r=req.reply(2,2);
    r.push(base);
    r.push_handles({kernel::add_handle(block)});
}
} // namespace hle
