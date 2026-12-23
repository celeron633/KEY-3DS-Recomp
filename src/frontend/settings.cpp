#include "settings.h"

#include "frontend.h"
#include "platform/platform.h"

#include <SDL3/SDL.h>
#include <nlohmann/json.hpp>

#include <algorithm>
#include <fstream>
#include <map>
#include <type_traits>

namespace frontend {

const ControlInfo CONTROLS[CONTROL_COUNT] = {
    {"a", "A", BTN_A},
    {"b", "B", BTN_B},
    {"x", "X", BTN_X},
    {"y", "Y", BTN_Y},
    {"l", "L", BTN_L},
    {"r", "R", BTN_R},
    {"zl", "ZL", BTN_ZL},
    {"zr", "ZR", BTN_ZR},
    {"start", "Start", BTN_START},
    {"select", "Select", BTN_SELECT},
    {"up", "D-Pad Up", BTN_UP},
    {"down", "D-Pad Down", BTN_DOWN},
    {"left", "D-Pad Left", BTN_LEFT},
    {"right", "D-Pad Right", BTN_RIGHT},
    {"circle_up", "Circle Pad Up", 0},
    {"circle_down", "Circle Pad Down", 0},
    {"circle_left", "Circle Pad Left", 0},
    {"circle_right", "Circle Pad Right", 0},
};

void Settings::reset_controls() {
    static constexpr int KEYS[CONTROL_COUNT] = {
        SDL_SCANCODE_K,      SDL_SCANCODE_J,         SDL_SCANCODE_I,    SDL_SCANCODE_U,    SDL_SCANCODE_Q,
        SDL_SCANCODE_E,      SDL_SCANCODE_1,         SDL_SCANCODE_3,    SDL_SCANCODE_RETURN,
        SDL_SCANCODE_BACKSPACE, SDL_SCANCODE_UP,     SDL_SCANCODE_DOWN, SDL_SCANCODE_LEFT, SDL_SCANCODE_RIGHT,
        SDL_SCANCODE_W,      SDL_SCANCODE_S,         SDL_SCANCODE_A,    SDL_SCANCODE_D,
    };
    // by position, Nintendo layout: east is A, south is B; the left stick is always the circle pad
    static constexpr int PAD[CONTROL_COUNT] = {
        SDL_GAMEPAD_BUTTON_EAST,      SDL_GAMEPAD_BUTTON_SOUTH,     SDL_GAMEPAD_BUTTON_NORTH,
        SDL_GAMEPAD_BUTTON_WEST,      SDL_GAMEPAD_BUTTON_LEFT_SHOULDER, SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER,
        PAD_LEFT_TRIGGER,             PAD_RIGHT_TRIGGER,            SDL_GAMEPAD_BUTTON_START,
        SDL_GAMEPAD_BUTTON_BACK,      SDL_GAMEPAD_BUTTON_DPAD_UP,   SDL_GAMEPAD_BUTTON_DPAD_DOWN,
        SDL_GAMEPAD_BUTTON_DPAD_LEFT, SDL_GAMEPAD_BUTTON_DPAD_RIGHT, PAD_NONE,
        PAD_NONE,                     PAD_NONE,                     PAD_NONE,
    };
    for (int i = 0; i < CONTROL_COUNT; i++) keys[i] = KEYS[i], pad[i] = PAD[i];
}

std::string key_name(int scancode) {
    if (scancode == SDL_SCANCODE_UNKNOWN) return "-";
    const char *n = SDL_GetScancodeName(SDL_Scancode(scancode));
    return n && *n ? n : "?";
}

std::string pad_name(int code) {
    if (code == PAD_NONE) return "-";
    if (code == PAD_LEFT_TRIGGER) return "Left Trigger";
    if (code == PAD_RIGHT_TRIGGER) return "Right Trigger";
    static const std::map<int, const char *> names = {
        {SDL_GAMEPAD_BUTTON_SOUTH, "South (B/Cross)"}, {SDL_GAMEPAD_BUTTON_EAST, "East (A/Circle)"},
        {SDL_GAMEPAD_BUTTON_WEST, "West (Y/Square)"},  {SDL_GAMEPAD_BUTTON_NORTH, "North (X/Triangle)"},
        {SDL_GAMEPAD_BUTTON_BACK, "Back/Select"},      {SDL_GAMEPAD_BUTTON_START, "Start"},
        {SDL_GAMEPAD_BUTTON_LEFT_STICK, "Left Stick"}, {SDL_GAMEPAD_BUTTON_RIGHT_STICK, "Right Stick"},
        {SDL_GAMEPAD_BUTTON_LEFT_SHOULDER, "Left Bumper"}, {SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER, "Right Bumper"},
        {SDL_GAMEPAD_BUTTON_DPAD_UP, "D-Pad Up"},      {SDL_GAMEPAD_BUTTON_DPAD_DOWN, "D-Pad Down"},
        {SDL_GAMEPAD_BUTTON_DPAD_LEFT, "D-Pad Left"},  {SDL_GAMEPAD_BUTTON_DPAD_RIGHT, "D-Pad Right"},
    };
    auto it = names.find(code);
    if (it != names.end()) return it->second;
    const char *n = SDL_GetGamepadStringForButton(SDL_GamepadButton(code));
    return n ? n : "?";
}

namespace {

using Json = nlohmann::ordered_json;

std::filesystem::path file() { return platform::data_dir() / "settings.json"; }

std::string pad_id(int code) {
    if (code == PAD_NONE) return "";
    if (code == PAD_LEFT_TRIGGER) return "lefttrigger";
    if (code == PAD_RIGHT_TRIGGER) return "righttrigger";
    const char *n = SDL_GetGamepadStringForButton(SDL_GamepadButton(code));
    return n ? n : "";
}

int pad_from_id(const std::string &s) {
    if (s.empty()) return PAD_NONE;
    if (s == "lefttrigger") return PAD_LEFT_TRIGGER;
    if (s == "righttrigger") return PAD_RIGHT_TRIGGER;
    SDL_GamepadButton b = SDL_GetGamepadButtonFromString(s.c_str());
    return b == SDL_GAMEPAD_BUTTON_INVALID ? PAD_NONE : int(b);
}

// Keep the reader and writer in sync, including the display order for manual edits.
template<class S, class Visit>
void fields(S &s, Visit field) {
    field("game", "rom", s.rom);
    field("game", "language", s.language, 1, 5);
    field("interface", "osd_chinese", s.osd_chinese);
    field("interface", "show_fps", s.show_fps);

    field("graphics", "resolution", s.resolution, 1, 4);
    field("graphics", "sharpness", s.sharpness, 0, 100);
    field("graphics", "filter", s.filter, 0, 2);
    field("graphics", "fullscreen", s.fullscreen);
    field("graphics", "vsync", s.vsync);
    field("graphics", "widescreen", s.widescreen);
    field("graphics", "hud_size", s.hud_size, 40, 100);
    field("graphics", "camera_zoom", s.camera_zoom, 60, 100);
    field("graphics", "gpu_renderer", s.gpu_renderer);
    field("graphics", "prefer_integrated_gpu", s.prefer_integrated_gpu);
    field("graphics", "frame_interpolation", s.frame_interpolation);
    field("graphics", "ai_upscale", s.ai_upscale);
    field("graphics", "ai_upscale_factor", s.ai_upscale_factor, 2, 4);

    field("screens", "single_screen", s.single_screen);
    field("screens", "swap_screens", s.swap_screens);
    field("screens", "picture_in_picture", s.picture_in_picture);
    field("screens", "smart_layout", s.smart_layout);
    field("screens", "minimap_corner", s.minimap_corner, 0, 3);

    field("audio", "volume", s.volume, 0, 100);
    field("audio", "audio_device", s.audio_device);
    field("audio", "mute_in_background", s.mute_in_background);
    field("audio", "mono", s.mono);
    field("audio", "audio_latency", s.audio_latency, 0, 2);

    field("network", "relay", s.relay);
    field("network", "player_name", s.player_name);
    field("network", "room", s.room);
    field("network", "room_password", s.room_password);
}

const Json &member(const Json &object, const char *key) {
    static const Json missing;
    auto it = object.find(key);
    return it == object.end() ? missing : *it;
}

} // namespace

bool Settings::load() {
    std::error_code ec;
    if (!std::filesystem::exists(file(), ec)) return !ec && save();
    std::ifstream in(file());
    if (!in) return false;
    const Json root = Json::parse(in, nullptr, false);
    if (!root.is_object() || in.bad()) return false;

    fields(*this, [&]<class T>(const char *group, const char *key, T &value, int low = 0, int high = 0) {
        const auto &item = member(member(root, group), key);
        if constexpr (std::is_same_v<T, int>) {
            if (item.is_number_integer())
                value = int(std::clamp(item.get<double>(), double(low), double(high)));
        } else if constexpr (std::is_same_v<T, bool>) {
            if (item.is_boolean()) value = item.get<bool>();
        } else {
            if (item.is_string()) value = item.get<std::string>();
        }
    });
    ai_upscale_factor = ai_upscale_factor >= 4 ? 4 : 2;
    const auto &saved = member(member(root, "screens"), "layouts");
    if (saved.is_object()) {
        layouts.clear();
        for (const auto &[key, layout] : saved.items())
            if (layout.is_string()) layouts[key] = layout.get<std::string>();
    }
    for (int i = 0; i < CONTROL_COUNT; i++) {
        const auto &key = member(member(root, "keyboard"), CONTROLS[i].id);
        const auto &button = member(member(root, "gamepad"), CONTROLS[i].id);
        if (key.is_string()) keys[i] = SDL_GetScancodeFromName(key.get_ref<const std::string &>().c_str());
        if (button.is_string()) pad[i] = pad_from_id(button.get_ref<const std::string &>());
    }
    return true;
}

bool Settings::save() const {
    Json root = Json::object();
    fields(*this, [&](const char *group, const char *key, const auto &value, int = 0, int = 0) {
        root[group][key] = value;
    });
    root["screens"]["layouts"] = layouts;
    for (int i = 0; i < CONTROL_COUNT; i++) {
        const char *id = CONTROLS[i].id;
        root["keyboard"][id] = keys[i] ? SDL_GetScancodeName(SDL_Scancode(keys[i])) : "";
        root["gamepad"][id] = pad_id(pad[i]);
    }
    std::string text;
    try {
        text = root.dump(4);
    } catch (const Json::exception &) {
        return false;
    }
    auto temp = file();
    temp += "." + std::to_string(SDL_GetCurrentThreadID()) + ".tmp";
    std::ofstream f(temp);
    if (!f) return false;
    f << text << '\n';
    f.close();
    std::error_code ec;
    if (f) std::filesystem::rename(temp, file(), ec);
    if (f && !ec) return true;
    std::filesystem::remove(temp, ec);
    return false;
}

Settings &settings() {
    static Settings s;
    return s;
}

} // namespace frontend
