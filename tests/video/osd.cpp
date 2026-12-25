#include "frontend/osd.h"
#include "platform/platform.h"

#include <cstdio>
#include <cstdlib>
#include <fstream>

using namespace frontend;

// Keep the test independent of the user's config and cartridge.
std::filesystem::path platform::data_dir() {
    return std::filesystem::current_path();
}

static void check(bool ok, const char *what) {
    if (!ok) {
        std::fprintf(stderr, "OSD test failed: %s (SDL: %s)\n", what, SDL_GetError());
        std::exit(1);
    }
}

int main(int argc, char **argv) {
    check(argc == 2, "pass an output directory");
    auto output = std::filesystem::path(argv[1]) / "osd-test";
    std::filesystem::create_directories(output);
    std::filesystem::current_path(output);
    check(SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMEPAD), "SDL initialization");
    SDL_Window *window = SDL_CreateWindow("OSD test", 680, 816, SDL_WINDOW_HIDDEN);
    check(window, "window");
    auto *renderer = SDL_CreateRenderer(window, nullptr);
    check(renderer, "renderer");
    {
        Osd menu(window, renderer);
        auto key = [&](SDL_Scancode sc) {
            SDL_Event ev{};
            ev.type = SDL_EVENT_KEY_DOWN;
            ev.key.scancode = sc;
            check(menu.event(ev), "menu should consume key");
            ev.type = SDL_EVENT_KEY_UP;
            menu.event(ev);
        };
        auto frame = [&](const char *name) {
            SDL_SetRenderLogicalPresentation(renderer, 400, 480, SDL_LOGICAL_PRESENTATION_LETTERBOX);
            for (int i = 0; i < 3; ++i) {
                SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
                SDL_RenderClear(renderer);
                menu.draw();
                int w, h;
                SDL_RendererLogicalPresentation mode;
                SDL_GetRenderLogicalPresentation(renderer, &w, &h, &mode);
                check(w == 400 && h == 480 && mode == SDL_LOGICAL_PRESENTATION_LETTERBOX, "restored game canvas");
                if (i == 2) {
                    // Read the whole window including the letterbox margins.
                    SDL_SetRenderLogicalPresentation(renderer, 0, 0, SDL_LOGICAL_PRESENTATION_DISABLED);
                    SDL_Surface *image = SDL_RenderReadPixels(renderer, nullptr);
                    check(image && SDL_SavePNG(image, name), "menu screenshot");
                    Uint8 r, g, b, a;
                    check(SDL_ReadSurfacePixel(image, 8, 8, &r, &g, &b, &a) && b > r && r > 0, "visible menu header");
                    SDL_DestroySurface(image);
                }
                SDL_RenderPresent(renderer);
            }
        };
        Settings &s = settings();
        s.rom = "D:\\游戏目录\\game.3ds";
        s.layouts["be4e.map"] = "top";
        s.player_name = "a=\"b\"\n测试";
        check(s.save(), "initial settings");
        key(SDL_SCANCODE_ESCAPE);
        check(menu.visible(), "open");
        frame("basic.png");
        key(SDL_SCANCODE_LEFT);
        key(SDL_SCANCODE_S);
        check(!s.osd_chinese && !menu.take_changes(), "select current language");
        if (const char *win = std::getenv("WINDIR")) {
            auto fonts = std::filesystem::path(win) / "Fonts";
            if (std::filesystem::exists(fonts / "msyh.ttc") || std::filesystem::exists(fonts / "simsun.ttc")) {
                key(SDL_SCANCODE_RIGHT);
                key(SDL_SCANCODE_RIGHT);
                frame("basic-zh.png");
                key(SDL_SCANCODE_S);
                check(s.osd_chinese && menu.take_changes(), "select Chinese twice");
                key(SDL_SCANCODE_LEFT);
                key(SDL_SCANCODE_S);
                check(!s.osd_chinese && menu.take_changes(), "return to English");
            }
        }
        key(SDL_SCANCODE_DOWN);
        key(SDL_SCANCODE_LEFT);
        key(SDL_SCANCODE_D);
        key(SDL_SCANCODE_E);
        key(SDL_SCANCODE_DOWN);
        key(SDL_SCANCODE_RIGHT);
        key(SDL_SCANCODE_DOWN);
        key(SDL_SCANCODE_RIGHT);
        check(s.resolution == 2 && s.sharpness == 40 && s.volume == 100, "draft isolation");
        SDL_SetWindowSize(window, 960, 540);
        frame("graphics.png");
        key(SDL_SCANCODE_S);
        check(menu.take_changes() && !menu.take_changes() && s.resolution == 3 && s.sharpness == 45 && s.volume == 100,
              "apply and discard");
        key(SDL_SCANCODE_E);
        key(SDL_SCANCODE_RETURN);
        frame("screens.png");
        key(SDL_SCANCODE_E);
        key(SDL_SCANCODE_RIGHT);
        key(SDL_SCANCODE_RETURN);
        key(SDL_SCANCODE_F11);
        key(SDL_SCANCODE_J);
        frame("bindings.png");
        key(SDL_SCANCODE_ESCAPE);
        check(!menu.visible() && menu.take_changes(), "save on close");
        Settings loaded;
        check(loaded.load() && loaded == s && loaded.single_screen && loaded.keys[C_A] == SDL_SCANCODE_J &&
              loaded.keys[C_B] == SDL_SCANCODE_K, "JSON round-trip and key exchange");
        SDL_Event ev{};
        ev.type = SDL_EVENT_GAMEPAD_BUTTON_DOWN;
        ev.gbutton.button = SDL_GAMEPAD_BUTTON_GUIDE;
        check(menu.event(ev) && menu.visible(), "guide button");
        key(SDL_SCANCODE_R);
        key(SDL_SCANCODE_ESCAPE);
        check(s.keys[C_A] == SDL_SCANCODE_K, "restore defaults");
        std::ofstream("settings.json") << R"({"audio":{"volume":-1},"graphics":{"resolution":99,"filter":13,"sharpness":101}})";
        check(loaded.load() && loaded.volume == 0 && loaded.resolution == 4 && loaded.filter == 2 && loaded.sharpness == 100,
              "out-of-range settings");
        std::ofstream("settings.json") << R"({"graphics":{"sharpness":0,"resolution":"bad"},"audio":false})";
        check(loaded.load() && loaded.sharpness == 0 && loaded.resolution == 4 && loaded.volume == 0,
              "ignore wrong types and disable sharpening");
        std::filesystem::remove("settings.json");
        Settings defaults;
        defaults.rom = "game.3ds";
        check(defaults.load() && std::filesystem::exists("settings.json"), "create default JSON on first run");
        Settings reloaded;
        check(reloaded.load() && reloaded == defaults, "load first-run settings");
        check(!reloaded.osd_chinese, "default menu language is English");
        Settings chinese;
        chinese.osd_chinese = true;
        check(chinese.save() && reloaded.load() && reloaded.osd_chinese, "persist Chinese menu language");
        std::ofstream("settings.json") << "{";
        check(!reloaded.load() && reloaded == chinese && std::filesystem::file_size("settings.json") == 1,
              "preserve malformed JSON");
        check(defaults.save(), "restore test settings");
    }
    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
    SDL_Quit();
    std::puts("OSD checks passed");
}
