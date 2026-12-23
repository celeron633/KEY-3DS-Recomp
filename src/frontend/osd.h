#pragma once

#include "settings.h"
#include <SDL3/SDL.h>

namespace frontend {

// All menu state and SDL rendering belong to the window thread.
class Osd {
public:
    Osd(SDL_Window *window, SDL_Renderer *renderer);
    ~Osd();
    Osd(const Osd &) = delete;
    Osd &operator=(const Osd &) = delete;

    bool event(const SDL_Event &event);
    bool visible() const { return open; }
    bool take_changes();
    void draw();

private:
    SDL_Renderer *renderer;
    Settings draft;
    bool open = false, changed = false, cjk = false, scroll = false;
    int tab = 0, row = 0, column = 0;
    bool binding = false;
    enum class Status { None, Saved, Error, Reserved, NoFont } status = Status::None;

    void page(int next);
    void change(int direction);
    void bind(int code);
    void commit(bool close);
    void discard();
    void navigate(SDL_Scancode key);
};

} // namespace frontend
