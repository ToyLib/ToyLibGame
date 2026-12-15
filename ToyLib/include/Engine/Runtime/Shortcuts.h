#pragma once

#include <SDL3/SDL.h>

namespace toy {

// Q の初回押下だけを判定する。macOS では Command と Control のどちらか一方を受け付ける。
inline bool IsQuitShortcut(const SDL_Event& event)
{
    if (event.type != SDL_EVENT_KEY_DOWN || event.key.repeat || event.key.key != SDLK_Q)
    {
        return false;
    }

    const auto mods = event.key.mod;
    // AltGr や Shift を含む別のショートカットは終了操作にしない。
    if (mods & (SDL_KMOD_ALT | SDL_KMOD_SHIFT | SDL_KMOD_MODE))
    {
        return false;
    }

    const bool ctrl = (mods & SDL_KMOD_CTRL) != 0;
    const bool gui = (mods & SDL_KMOD_GUI) != 0;
#if defined(__APPLE__)
    return ctrl != gui;
#else
    return ctrl && !gui;
#endif
}

} // namespace toy
