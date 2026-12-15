#pragma once

#include <SDL3/SDL_log.h>

namespace toy::kit::detail {

// 旧 Layout では仲間も npcs に含まれるため、NPC が未登録なら仲間から探す。
template<class Registry>
void PlaceRegistered(const auto& items, const Registry& factories, const Registry* fallback = nullptr)
{
    for (const auto& item : items)
    {
        const auto* registry = fallback && !factories.contains(item.type) ? fallback : &factories;
        if (auto it = registry->find(item.type); it != registry->end()) it->second(item);
        else SDL_Log("Unregistered layout type: %s", item.type.c_str());
    }
}

} // namespace toy::kit::detail
