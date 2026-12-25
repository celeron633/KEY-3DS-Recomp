#pragma once
// Per-user display, input and audio settings.
#include <cstdint>
#include <map>
#include <string>

namespace frontend {

// what can be bound: the 3DS buttons and the four circle-pad directions
enum Control : int {
    C_A, C_B, C_X, C_Y, C_L, C_R, C_ZL, C_ZR, C_START, C_SELECT, C_UP, C_DOWN, C_LEFT, C_RIGHT,
    C_CIRCLE_UP, C_CIRCLE_DOWN, C_CIRCLE_LEFT, C_CIRCLE_RIGHT, CONTROL_COUNT
};
struct ControlInfo {
    const char *id, *label;
    uint32_t button; // HID bit; 0 for circle-pad directions
};
extern const ControlInfo CONTROLS[CONTROL_COUNT];

// controller binding codes: SDL_GamepadButton values, or these
constexpr int PAD_NONE = -1, PAD_LEFT_TRIGGER = 100, PAD_RIGHT_TRIGGER = 101;

enum Filter : int { FILTER_SHARP = 0, FILTER_SMOOTH = 1, FILTER_NEAREST = 2 };

struct Settings {
    std::string rom; // optional path relative to the executable
    bool show_fps = false;
    bool osd_chinese = false;
    // display
    bool single_screen = false, swap_screens = false, picture_in_picture = true;
    bool smart_layout = true; // one screen: arrange by what the game shows (menus, map, battles)
    int minimap_corner = 0;   // adaptive layout's minimap: 0 top right, 1 top left, 2 bottom right, 3 bottom left
    bool widescreen = false, fullscreen = false, vsync = true;
    int filter = FILTER_SHARP;
    int resolution = 2; // internal resolution of the top screen's 3D, times native (1-4)
    int sharpness = 40; // percent, GPU top-screen output (0 disables sharpening)
    int hud_size = 80;  // percent: the top screen's dialogue boxes and other 2D HUD
    int camera_zoom = 90; // percent, in widescreen: the 3D scene's size (less shows more of it)
    bool gpu_renderer = true; // draw on the GPU (SDL_GPU); off: the software renderer
    bool frame_interpolation = false; // GPU renderer: 30 fps games shown at 60 (in-between frames)
    bool ai_upscale = false;          // GPU renderer: textures upscaled by Real-ESRGAN (video/upscale.h)
    int ai_upscale_factor = 2;        // 2 or 4
    bool prefer_integrated_gpu = false; // on laptops with two GPUs: the power-saving one
    // one-screen layouts chosen with F5: "<game>.<kind of scene>" -> layout (see sdl.cpp)
    std::map<std::string, std::string> layouts;

    // audio
    int volume = 100;            // percent
    std::string audio_device;    // a playback device by name; empty: the system's default
    bool mute_in_background = false; // silent while the window isn't focused
    bool mono = false;           // left and right mixed together
    int audio_latency = 1;       // buffering: 0 low, 1 normal, 2 high (fewer crackles on a busy PC)

    // local wireless over the internet (the Rooms tab; see net/air.h)
    std::string relay;        // "host[:port]" of a relay; empty: this PC only (two windows)
    std::string player_name;  // shown to the others in the room
    std::string room, room_password;

    // USA system languages: English (1), French (2) or Spanish (5).
    int language = 1;

    int keys[CONTROL_COUNT]; // SDL_Scancode
    int pad[CONTROL_COUNT];  // controller binding codes

    Settings() { reset_controls(); }
    void reset_controls();
    bool load();
    bool save() const;
    bool operator==(const Settings &) const = default;
};
Settings &settings();

// display names for bindings
std::string key_name(int scancode);
std::string pad_name(int code);

} // namespace frontend
