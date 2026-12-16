#pragma once

#include <SDL3/SDL_log.h>

namespace toy::kit::detail {

template<class Registry>
void PlaceRegistered(const auto& items, const Registry& factories)
{
    for (const auto& item : items)
    {
        if (auto it = factories.find(item.type); it != factories.end())
        {
            it->second(item);
        }
        else
        {
            SDL_Log("Unregistered layout type: %s", item.type.c_str());
        }
    }
}

} // namespace toy::kit::detail
