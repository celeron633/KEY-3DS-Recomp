/* ABI between the KEY-3DS host and the locally compiled game module.
 * The module receives guest memory and runtime callbacks from the host.
 */
#ifndef RECOMP_MODULE_H
#define RECOMP_MODULE_H

#include "recomp.h"

#ifdef __cplusplus
extern "C" {
#endif

/* bumped whenever RecompHost, RecompGame or recomp.h's contract changes */
#define KEY3DS_MODULE_VERSION 1

typedef struct RecompHost {
    uint32_t version;
    uint8_t *mem; /* recomp_mem: the guest's address space, reserved before the module is loaded */
    void (*svc)(Ctx *ctx, uint32_t imm, uint32_t addr);
    void (*call_indirect)(Ctx *ctx, uint32_t target);
    void (*unhandled)(Ctx *ctx, uint32_t addr, const char *what);
    void (*coproc)(Ctx *ctx, uint32_t addr, uint32_t raw);
    void (*trace_enter)(const Ctx *ctx, uint32_t addr);
} RecompHost;

typedef struct RecompGame {
    uint32_t version;
    const RecompEntry *functions;
    size_t function_count;
} RecompGame;

/* The module returns NULL when the host's ABI version differs. */
#define KEY3DS_MODULE_SYMBOL key3ds_module
#define KEY3DS_STRINGIFY_IMPL(x) #x
#define KEY3DS_STRINGIFY(x) KEY3DS_STRINGIFY_IMPL(x)
#define KEY3DS_MODULE_ENTRY KEY3DS_STRINGIFY(KEY3DS_MODULE_SYMBOL)
typedef const RecompGame *(*RecompModuleEntry)(const RecompHost *host);

#ifdef __cplusplus
}
#endif

#endif
