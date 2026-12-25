#include "osd.h"

#include "game/be4e.h"
#include <imgui.h>
#include <backends/imgui_impl_sdl3.h>
#include <backends/imgui_impl_sdlrenderer3.h>

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <span>

namespace frontend {
namespace {
struct Label {
    const char *en, *zh;
    const char *get(bool chinese) const { return chinese ? zh : en; }
};

enum Page { Basic, Graphics, Screens, Controls, PageCount };
constexpr Label tabs[] = {{"Basic", "基本"}, {"Graphics", "图形"}, {"Screens", "双屏"}, {"Controls", "按键"}};
constexpr Label headings[] = {{"Basic settings", "基本设置"}, {"Display", "显示设置"},
                              {"Screen layout", "双屏布局"}, {"Bindings", "按键绑定"}};

struct Option {
    Label name, hint;
    bool Settings::*toggle = nullptr;
    int Settings::*number = nullptr;
    int low = 0, high = 1, step = 1;
};

constexpr Option basic[] = {
    {{"Menu language", "菜单语言"}, {"Changes the settings menu only.", "只改变设置菜单的语言。"}, &Settings::osd_chinese},
    {{"Volume", "音量"}, {"Adjust game volume.", "调整游戏音量。"}, nullptr, &Settings::volume, 0, 100, 5},
    {{"Mute in background", "后台静音"}, {"Mute when this window loses focus.", "切换到其他窗口时自动静音。"}, &Settings::mute_in_background},
    {{"Mono audio", "单声道"}, {"Mix left and right channels.", "将左右声道混合播放。"}, &Settings::mono},
    {{"Show FPS", "显示帧率"}, {"With interpolation, show game and output FPS.", "开启插帧后分别显示游戏帧率（Game）和上屏输出帧率（Out）。"}, &Settings::show_fps},
};
constexpr Option graphics[] = {
    {{"Fullscreen", "全屏"}, {"Fill the display. Shortcut: F11.", "切换全屏和窗口模式。快捷键 F11。"}, &Settings::fullscreen},
    {{"Internal resolution", "内部分辨率"}, {"Scale rendering. Higher values increase GPU load.", "提高画面渲染分辨率。倍率越高，显卡负载越大。"}, nullptr, &Settings::resolution, 1, 4},
    {{"Top screen sharpness", "上屏锐化"}, {"Enhance fine details on the GPU. Set to 0% to turn off.", "使用 GPU 增强上屏布纹和线条的细节。设为 0% 可关闭。"}, nullptr, &Settings::sharpness, 0, 100, 5},
    {{"Vertical sync", "垂直同步"}, {"Sync presentation to the display refresh.", "按显示器刷新节奏输出画面，减少撕裂。"}, &Settings::vsync},
    {{"Scaling filter", "缩放滤镜"}, {"Choose how both screens scale to fit the window.", "调整上下屏放大时的像素采样方式。"}, nullptr, &Settings::filter, 0, 2},
    {{"Widescreen", "宽屏"}, {"Expand the top screen to 16:9. Shortcut: F7.", "将上屏扩展为 16:9。快捷键 F7。"}, &Settings::widescreen},
    {{"HUD size", "游戏界面大小"}, {"Scale supported HUD elements with GPU rendering.", "使用 GPU 渲染时，调整上屏部分对话框和状态栏的大小。"}, nullptr, &Settings::hud_size, 40, 100, 5},
    {{"Camera zoom", "镜头缩放"}, {"Lower values show more of the scene in widescreen.", "宽屏模式下，调低数值可以扩大视野。"}, nullptr, &Settings::camera_zoom, 60, 100, 5},
    {{"Frame interpolation", "帧插值"}, {"Generate intermediate frames on the GPU. May cause artifacts.", "使用 GPU 生成中间帧。部分场景可能出现重影。"}, &Settings::frame_interpolation},
};
constexpr Option screens[] = {
    {{"Single screen", "单屏模式"}, {"Show one large screen instead of two stacked screens. F9.", "在上下双屏和单屏之间切换。快捷键 F9。"}, &Settings::single_screen},
    {{"Swap screens", "交换主屏"}, {"Choose the large screen in single-screen mode. Tab.", "单屏模式下切换主画面。快捷键 Tab。"}, &Settings::swap_screens},
    {{"Adaptive layout", "自适应布局"}, {"Adapt to the scene with the top screen enlarged. F6 toggles, F5 cycles layouts.", "以上屏为主屏时，根据场景调整布局。F6 开关，F5 切换当前场景的布局。"}, &Settings::smart_layout},
    {{"Picture in picture", "画中画"}, {"Show the second screen in the default single-screen layout. F8.", "默认单屏布局下，在角落显示另一屏。快捷键 F8。"}, &Settings::picture_in_picture},
    {{"Map corner", "小地图位置"}, {"Position the inset in adaptive map layouts.", "选择自适应布局中小地图所在的角落。"}, nullptr, &Settings::minimap_corner, 0, 3},
};
constexpr std::span<const Option> pages[] = {basic, graphics, screens, {}};

std::string value_text(const Option &o, const Settings &s, bool zh) {
    if (o.toggle) return s.*o.toggle ? (zh ? "开" : "On") : (zh ? "关" : "Off");
    constexpr Label filters[] = {{"Sharp", "锐利"}, {"Smooth", "平滑"}, {"Nearest", "最近邻"}};
    constexpr Label corners[] = {{"Top right", "右上"}, {"Top left", "左上"}, {"Bottom right", "右下"}, {"Bottom left", "左下"}};
    int n = s.*o.number;
    if (o.number == &Settings::filter) return filters[n].get(zh);
    if (o.number == &Settings::minimap_corner) return corners[n].get(zh);
    return std::to_string(n) + (o.number == &Settings::resolution ? "x" : "%");
}
} // namespace

Osd::Osd(SDL_Window *window, SDL_Renderer *target) : renderer(target) {
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    auto &io = ImGui::GetIO();
    io.IniFilename = nullptr;
    io.LogFilename = nullptr;
    if (const char *win = std::getenv("WINDIR")) {
        for (const auto *file : {"msyh.ttc", "simsun.ttc", "segoeui.ttf"}) {
            auto font = std::filesystem::path(win) / "Fonts" / file;
            if (std::filesystem::is_regular_file(font) && io.Fonts->AddFontFromFileTTF(font.string().c_str(), 18)) {
                cjk = font.extension() == ".ttc";
                break;
            }
        }
    }
    ImGui_ImplSDL3_InitForSDLRenderer(window, renderer);
    ImGui_ImplSDLRenderer3_Init(renderer);
}

Osd::~Osd() {
    ImGui_ImplSDLRenderer3_Shutdown();
    ImGui_ImplSDL3_Shutdown();
    ImGui::DestroyContext();
}

void Osd::page(int next) {
    tab = (next + PageCount) % PageCount;
    row = column = 0;
    scroll = true;
    status = Status::None;
}

void Osd::change(int direction) {
    status = Status::None;
    if (tab == Controls) {
        if (direction) column ^= 1;
        else binding = true;
        return;
    }
    const auto &o = pages[tab][row];
    if (o.toggle == &Settings::osd_chinese) {
        const bool chinese = direction ? direction > 0 : !(cjk && draft.osd_chinese);
        if (chinese && !cjk) status = Status::NoFont;
        else draft.osd_chinese = chinese;
    } else if (o.toggle) {
        draft.*o.toggle = !(draft.*o.toggle);
    } else {
        int &v = draft.*o.number;
        v += (direction < 0 ? -1 : 1) * o.step;
        if (o.step > 1) v = std::clamp(v, o.low, o.high);
        else if (v < o.low) v = o.high;
        else if (v > o.high) v = o.low;
    }
}

void Osd::bind(int code) {
    if (column && (code == SDL_SCANCODE_TAB || (code >= SDL_SCANCODE_F5 && code <= SDL_SCANCODE_F12))) {
        status = Status::Reserved;
        return;
    }
    int *bindings = column ? draft.keys : draft.pad;
    for (int i = 0; i < CONTROL_COUNT; ++i) {
        if (bindings[i] == code) {
            bindings[i] = bindings[row];
            break;
        }
    }
    bindings[row] = code;
    binding = false;
    status = Status::None;
}

void Osd::commit(bool close) {
    auto &active = settings();
    if (active != draft) {
        if (!draft.save()) {
            status = Status::Error;
            return;
        }
        // Only update menu-owned fields. Guest threads read network and language settings.
        for (auto options : pages) {
            for (const auto &o : options) {
                if (o.toggle) active.*o.toggle = draft.*o.toggle;
                else active.*o.number = draft.*o.number;
            }
        }
        std::copy_n(draft.keys, CONTROL_COUNT, active.keys);
        std::copy_n(draft.pad, CONTROL_COUNT, active.pad);
        changed = true;
    }
    open = !close;
    status = Status::Saved;
}

void Osd::discard() {
    draft = settings();
    status = Status::None;
}

bool Osd::take_changes() {
    bool result = changed;
    changed = false;
    return result;
}

void Osd::navigate(SDL_Scancode key) {
    int count = tab == Controls ? int(CONTROL_COUNT) : int(pages[tab].size());
    switch (key) {
    case SDL_SCANCODE_ESCAPE: commit(true); break;
    case SDL_SCANCODE_Q: page(tab - 1); break;
    case SDL_SCANCODE_E: page(tab + 1); break;
    case SDL_SCANCODE_UP: row = (row + count - 1) % count; scroll = true; break;
    case SDL_SCANCODE_DOWN: row = (row + 1) % count; scroll = true; break;
    case SDL_SCANCODE_LEFT: change(-1); break;
    case SDL_SCANCODE_RIGHT: change(1); break;
    case SDL_SCANCODE_RETURN: change(0); break;
    case SDL_SCANCODE_S: commit(false); break;
    case SDL_SCANCODE_D: discard(); break;
    case SDL_SCANCODE_R:
        if (tab == Controls) draft.reset_controls();
        break;
    case SDL_SCANCODE_DELETE:
        if (tab == Controls) {
            if (column) draft.keys[row] = SDL_SCANCODE_UNKNOWN;
            else draft.pad[row] = PAD_NONE;
        }
        break;
    default: break;
    }
}

bool Osd::event(const SDL_Event &e) {
    const bool keyboard = e.type == SDL_EVENT_KEY_DOWN;
    const bool pad = e.type == SDL_EVENT_GAMEPAD_BUTTON_DOWN;
    const bool toggle = (keyboard && !e.key.repeat && e.key.scancode == SDL_SCANCODE_ESCAPE) ||
                        (pad && e.gbutton.button == SDL_GAMEPAD_BUTTON_GUIDE);
    if (!open) {
        if (!toggle) return false;
        discard();
        scroll = open = true;
        return true;
    }
    ImGui_ImplSDL3_ProcessEvent(&e);
    if (toggle) {
        if (binding) binding = false, status = Status::None;
        else commit(true);
    } else if (binding) {
        if (column && keyboard && !e.key.repeat) bind(e.key.scancode);
        if (!column && pad) bind(e.gbutton.button);
        if (!column && e.type == SDL_EVENT_GAMEPAD_AXIS_MOTION && e.gaxis.value > 16000) {
            if (e.gaxis.axis == SDL_GAMEPAD_AXIS_LEFT_TRIGGER) bind(PAD_LEFT_TRIGGER);
            if (e.gaxis.axis == SDL_GAMEPAD_AXIS_RIGHT_TRIGGER) bind(PAD_RIGHT_TRIGGER);
        }
    } else if (keyboard) {
        auto key = e.key.scancode;
        if (!e.key.repeat || (key >= SDL_SCANCODE_RIGHT && key <= SDL_SCANCODE_UP)) navigate(key);
    } else if (pad) {
        switch (e.gbutton.button) {
        case SDL_GAMEPAD_BUTTON_DPAD_UP: navigate(SDL_SCANCODE_UP); break;
        case SDL_GAMEPAD_BUTTON_DPAD_DOWN: navigate(SDL_SCANCODE_DOWN); break;
        case SDL_GAMEPAD_BUTTON_DPAD_LEFT: change(-1); break;
        case SDL_GAMEPAD_BUTTON_DPAD_RIGHT: change(1); break;
        case SDL_GAMEPAD_BUTTON_LEFT_SHOULDER: page(tab - 1); break;
        case SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER: page(tab + 1); break;
        case SDL_GAMEPAD_BUTTON_SOUTH: change(0); break;
        case SDL_GAMEPAD_BUTTON_EAST: commit(true); break;
        default: break;
        }
    }
    return keyboard || pad;
}

namespace {
constexpr ImU32 ink = IM_COL32(231, 235, 245, 255), muted = IM_COL32(165, 178, 202, 255);
constexpr ImU32 accent = IM_COL32(137, 177, 255, 255), edge = IM_COL32(67, 80, 105, 255);
constexpr ImU32 cell = IM_COL32(32, 39, 54, 250), selected = IM_COL32(46, 61, 91, 255);

void text(ImVec2 pos, ImVec2 size, const char *label, float font, ImU32 color, bool center = false) {
    auto *face = ImGui::GetFont();
    float width = face->CalcTextSizeA(font, 10000, 0, label).x;
    float fit = std::clamp(size.x / std::max(width, 1.f), 0.1f, 1.f);
    if (center) pos.x += (size.x - width * fit) / 2;
    pos.y += (size.y - font * fit) / 2;
    ImGui::GetWindowDrawList()->AddText(face, font * fit, pos, color, label);
}

bool button(const char *id, const char *label, ImVec2 pos, ImVec2 size, bool active = false) {
    ImGui::SetCursorScreenPos(pos);
    bool pressed = ImGui::InvisibleButton(id, size);
    auto *draw = ImGui::GetWindowDrawList();
    ImVec2 end{pos.x + size.x, pos.y + size.y};
    draw->AddRectFilled(pos, end, active || ImGui::IsItemHovered() ? selected : cell, 5);
    draw->AddRect(pos, end, active ? accent : edge, 5);
    text({pos.x + 5, pos.y}, {size.x - 10, size.y}, label, ImGui::GetFontSize(), active ? accent : ink, true);
    return pressed;
}
} // namespace

void Osd::draw() {
    if (!open) return;
    ImGui_ImplSDLRenderer3_NewFrame();
    ImGui_ImplSDL3_NewFrame();
    ImGui::NewFrame();
    const auto size = ImGui::GetIO().DisplaySize;
    if (size.x < 200 || size.y < 160) {
        ImGui::EndFrame();
        return;
    }
    const bool zh = cjk && draft.osd_chinese;
    auto tr = [zh](const char *en, const char *cn) { return zh ? cn : en; };
    const bool narrow = size.x < size.y;
    const float u = std::min(size.x / (narrow ? 680.f : 940.f), size.y / 520.f);
    const float unit = std::min(2.5f, u), font = std::round(18 * unit);
    const float pad = 22 * unit, bar = 68 * unit, top = bar + 16 * unit;
    const float foot = size.y - 91 * unit, split = size.x * .61f, bottom = foot - 12 * unit;
    const float line = 32 * unit, gap = 6 * unit;
    ImGui::SetNextWindowPos({0, 0});
    ImGui::SetNextWindowSize(size);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, {0, 0});
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0);
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, {gap, gap});
    ImGui::PushStyleVar(ImGuiStyleVar_ScrollbarSize, 13 * unit);
    ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 5 * unit);
    ImGui::PushStyleColor(ImGuiCol_WindowBg, IM_COL32(9, 12, 19, 235));
    ImGui::PushStyleColor(ImGuiCol_Text, ink);
    ImGui::PushStyleColor(ImGuiCol_SliderGrab, accent);
    ImGui::PushStyleColor(ImGuiCol_FrameBg, selected);
    ImGui::Begin("Settings", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove |
                 ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoScrollWithMouse);
    ImGui::PushFont(nullptr, font);
    ImGui::BeginDisabled(binding);
    auto *draw = ImGui::GetWindowDrawList();
    draw->AddRectFilled({0, 0}, {size.x, bar}, IM_COL32(25, 30, 42, 255));
    const float tabWidth = (narrow ? 94 : 122) * unit;
    text({pad, 0}, {size.x - 2 * pad - int(PageCount) * tabWidth, bar}, be4e::title, 25 * unit, ink);
    for (int i = 0; i < PageCount; ++i) {
        if (button(tabs[i].en, tabs[i].get(zh), {size.x - pad - (PageCount - i) * tabWidth + gap, 13 * unit},
                   {tabWidth - gap, 42 * unit}, tab == i) && tab != i) page(i);
    }

    const bool controls = tab == Controls;
    const float width = split - 2 * pad;
    text({pad, top}, {width * .39f, line}, headings[tab].get(zh), 16 * unit, accent);
    if (controls) {
        text({pad + width * .37f, top}, {width * .31f, line}, tr("Gamepad", "手柄"), 16 * unit, muted, true);
        text({pad + width * .68f, top}, {width * .31f, line}, tr("Keyboard", "键盘"), 16 * unit, muted, true);
    }
    ImGui::SetCursorScreenPos({pad, top + line});
    ImGui::PushID(tab);
    ImGui::BeginChild("rows", {width, bottom - top - line});
    const int count = controls ? int(CONTROL_COUNT) : int(pages[tab].size());
    const float w = ImGui::GetContentRegionAvail().x;
    const float available = ImGui::GetContentRegionAvail().y / count - gap;
    const float h = controls ? 43 * unit : std::clamp(std::floor(available), 32 * unit, 43 * unit);
    const float name = w * (controls ? .37f : .5f);
    const float value_width = w - name - gap;
    for (int i = 0; i < count; ++i) {
        ImGui::PushID(i);
        auto pos = ImGui::GetCursorScreenPos();
        auto *list = ImGui::GetWindowDrawList();
        const auto *o = controls ? nullptr : &pages[tab][i];
        const auto *label = controls ? CONTROLS[i].label : o->name.get(zh);
        list->AddRectFilled(pos, {pos.x + w, pos.y + h}, i == row ? selected : cell, 5);
        ImGui::InvisibleButton("label", {name, h});
        if (ImGui::IsItemClicked()) row = i;
        text({pos.x + gap * 1.5f, pos.y}, {name - 2 * gap, h}, label, font, i == row ? accent : ink);
        if (controls) {
            float half = (w - name) / 2;
            for (int col = 0; col < 2; ++col) {
                std::string value = col ? key_name(draft.keys[i]) : pad_name(draft.pad[i]);
                if (button(col ? "key" : "pad", value.c_str(), {pos.x + name + half * col, pos.y},
                           {half - 1, h}, row == i && column == col)) {
                    row = i;
                    column = col;
                    change(0);
                }
            }
        } else if (o->toggle == &Settings::osd_chinese) {
            const float half = (value_width - gap) / 2;
            if (button("en", "English", {pos.x + name, pos.y}, {half, h}, !zh)) {
                row = i;
                change(-1);
            }
            if (button("zh", cjk ? "简体中文" : "Chinese", {pos.x + name + half + gap, pos.y}, {half, h}, zh)) {
                row = i;
                change(1);
            }
        } else if (o->step > 1) {
            ImGui::SetCursorScreenPos({pos.x + name, pos.y + (h - ImGui::GetFrameHeight()) / 2});
            ImGui::SetNextItemWidth(value_width);
            if (ImGui::SliderInt("##value", &(draft.*o->number), o->low, o->high, "%d%%", ImGuiSliderFlags_NoInput))
                status = Status::None;
            if (ImGui::IsItemActive()) row = i;
        } else {
            std::string value = "<   " + value_text(*o, draft, zh) + "   >";
            if (button("value", value.c_str(), {pos.x + name, pos.y}, {w - name, h}, row == i)) {
                row = i;
                change(ImGui::GetIO().MousePos.x < pos.x + (name + w) / 2 ? -1 : 1);
            }
        }
        ImGui::SetCursorScreenPos({pos.x, pos.y + h});
        ImGui::Dummy({1, 0});
        if (row == i && scroll) ImGui::SetScrollHereY(.5f);
        ImGui::PopID();
    }
    scroll = false;
    ImGui::EndChild();
    ImGui::PopID();

    ImGui::SetCursorScreenPos({split, top});
    ImGui::PushStyleColor(ImGuiCol_ChildBg, IM_COL32(22, 27, 38, 248));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, {16 * unit, 16 * unit});
    ImGui::BeginChild("help", {size.x - split - pad, bottom - top},
                      ImGuiChildFlags_Borders | ImGuiChildFlags_AlwaysUseWindowPadding);
    ImGui::PushFont(nullptr, std::round(16 * unit));
    auto title = [&](const char *label) {
        ImGui::TextColored(ImGui::ColorConvertU32ToFloat4(accent), "%s", label);
        ImGui::Spacing();
    };
    if (controls) {
        title(CONTROLS[row].label);
        ImGui::TextWrapped("%s", tr("Select a cell and press Enter, then press a key or gamepad button. Existing assignments swap.",
                                    "选择按键格后按 Enter，再按新的键盘或手柄按键。已占用的按键会互换。"));
        ImGui::Spacing();
        if (ImGui::Button(tr("Clear  [Del]", "清除绑定  [Del]"))) navigate(SDL_SCANCODE_DELETE);
        if (ImGui::Button(tr("Reset controls  [R]", "恢复默认按键  [R]"))) navigate(SDL_SCANCODE_R);
    } else {
        const auto &o = pages[tab][row];
        title(o.name.get(zh));
        ImGui::TextWrapped("%s", o.hint.get(zh));
    }
    ImGui::Spacing();
    ImGui::Separator();
    ImGui::Spacing();
    title(tr("Navigation", "菜单操作"));
    ImGui::TextWrapped("%s", tr("Q / E    Switch tab\nUp / Down    Select\nLeft / Right    Adjust\nEnter    Confirm",
                                "Q / E    切换页面\n上 / 下    选择项目\n左 / 右    调整数值\nEnter    确认"));
    ImGui::Spacing();
    ImGui::TextWrapped("%s", tr("Gamepad: LB / RB, D-pad, South to confirm, East to close.",
                                "手柄用肩键翻页，方向键选择和调整，下方键确认，右侧键关闭。"));
    ImGui::PopFont();
    ImGui::EndChild();
    ImGui::PopStyleVar();
    ImGui::PopStyleColor();

    draw->AddLine({pad, foot}, {size.x - pad, foot}, edge);
    const bool dirty = draft != settings();
    const char *message = dirty ? tr("Close to save and apply changes.", "关闭菜单将保存并应用更改。")
                                : tr("The game keeps running while this menu is open.", "菜单打开时游戏仍在运行。");
    if (status == Status::Saved && !dirty) message = tr("Settings saved.", "设置已保存。");
    if (status == Status::Error) message = tr("Save failed. Check settings.json permissions.", "保存失败，请检查 settings.json 的写入权限。");
    if (status == Status::NoFont) message = "Install Microsoft YaHei or SimSun for Chinese.";
    text({pad, foot}, {size.x - 2 * pad, line}, message, 16 * unit, status == Status::Error ? IM_COL32(255,165,138,255) : dirty ? accent : muted);
    const float y = foot + 37 * unit;
    if (button("save", tr("Save  [S]", "保存  [S]"), {pad, y}, {120 * unit, 39 * unit})) commit(false);
    if (button("discard", tr("Discard  [D]", "放弃更改  [D]"), {pad + 132 * unit, y}, {146 * unit, 39 * unit})) discard();
    if (button("close", tr("Close  [Esc]", "关闭  [Esc]"), {size.x - pad - 142 * unit, y}, {142 * unit, 39 * unit})) commit(true);
    ImGui::EndDisabled();
    if (binding) {
        draw->AddRectFilled({0, 0}, size, IM_COL32(0, 0, 0, 180));
        const char *prompt = column ? tr("Press a key", "请按键盘按键") : tr("Press a gamepad button", "请按手柄按键或扳机");
        text({pad, size.y / 2 - h}, {size.x - 2 * pad, h}, prompt, font * 1.3f, ink, true);
        text({pad, size.y / 2}, {size.x - 2 * pad, h}, status == Status::Reserved ?
             tr("Reserved shortcut. Try again or Esc to cancel.", "该快捷键已保留，请换一个键或按 Esc 取消。") :
             tr("Esc to cancel", "按 Esc 取消"), font, accent, true);
    }
    ImGui::PopFont();
    ImGui::End();
    ImGui::PopStyleColor(4);
    ImGui::PopStyleVar(5);
    ImGui::Render();

    // Draw at the window resolution, including margins outside the 3DS canvas.
    int w0, h0;
    SDL_RendererLogicalPresentation mode;
    SDL_GetRenderLogicalPresentation(renderer, &w0, &h0, &mode);
    SDL_SetRenderLogicalPresentation(renderer, 0, 0, SDL_LOGICAL_PRESENTATION_DISABLED);
    ImGui_ImplSDLRenderer3_RenderDrawData(ImGui::GetDrawData(), renderer);
    SDL_SetRenderLogicalPresentation(renderer, w0, h0, mode);
}

} // namespace frontend
