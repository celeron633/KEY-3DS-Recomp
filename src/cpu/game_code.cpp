#include "cpu/game_code.h"

#include "common/log.h"
#include <filesystem>
#include "recomp_module.h"

#include <SDL3/SDL.h>

extern "C" void recomp_svc(Ctx *ctx, uint32_t imm, uint32_t addr);
extern "C" void recomp_trace_enter(const Ctx *ctx, uint32_t addr);

namespace game_code {
namespace {
const RecompEntry *loaded_functions = nullptr;
size_t loaded_count = 0;
} // namespace

const RecompEntry *functions() { return loaded_functions; }
size_t function_count() { return loaded_count; }

static std::filesystem::path module_path(const std::string &binary) {
#if defined(_WIN32)
    const char *ext = ".dll";
#elif defined(__APPLE__)
    const char *ext = ".dylib";
#else
    const char *ext = ".so";
#endif
    return std::filesystem::u8path(SDL_GetBasePath()) / "modules" / (binary + ext);
}

bool load_module(const std::string &binary, std::string *why) {
    auto utf8 = module_path(binary).u8string();
    std::string path(utf8.begin(), utf8.end());
    SDL_SharedObject *so = SDL_LoadObject(path.c_str());
    if (!so) {
        *why = "Couldn't load " + path + ": " + SDL_GetError();
        return false;
    }
    auto entry = reinterpret_cast<RecompModuleEntry>(SDL_LoadFunction(so, KEY3DS_MODULE_ENTRY));
    if (!entry) {
        SDL_UnloadObject(so);
        *why = path + " is not a KEY-3DS module. Rebuild it with scripts/windows/build-module.cmd.";
        return false;
    }
    const RecompHost host = {KEY3DS_MODULE_VERSION, recomp_mem, recomp_svc, recomp_call_indirect,
                             recomp_unhandled, recomp_coproc, recomp_trace_enter};
    const RecompGame *game = entry(&host);
    if (!game || game->version != KEY3DS_MODULE_VERSION || !game->functions || !game->function_count) {
        SDL_UnloadObject(so);
        *why = path + " uses an incompatible module ABI. Rebuild the host and module.";
        return false;
    }
    loaded_functions = game->functions, loaded_count = game->function_count;
    LOG("game code: %s (%zu functions)", path.c_str(), loaded_count);
    return true; // stays loaded for the process's life
}

} // namespace game_code
