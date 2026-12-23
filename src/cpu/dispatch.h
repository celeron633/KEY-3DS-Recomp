#pragma once
#include "recomp.h"

namespace dispatch {
// Set once before starting guest threads.
void init(uint32_t text_end);
RecompFn lookup(uint32_t addr);
void miss(uint32_t target, uint32_t lr, uint32_t site, bool call);
uint8_t *access(uint32_t addr, uint32_t size, uint32_t pc, uint32_t lr);
[[noreturn]] void fault(uint32_t pc, uint32_t lr, uint32_t opcode, const char *reason);
}
