#pragma once

#include <SDL3/SDL_log.h>

namespace toy::kit::detail {

// 旧レイアウトでは仲間も npcs に含まれるため、NPC に未登録の型だけ仲間の登録表で探す。
// どちらにもない型はログに残し、残りの配置を続ける。
template<class Registry>
void PlaceRegistered(const auto& items, const Registry& factories, const Registry* fallback = nullptr)
{
    // 同じ型が両方に登録されていても、配置 1 件につき呼び出す生成関数は一つだけ。
    for (const auto& item : items)
    {
        const auto* registry = fallback && !factories.contains(item.type) ? fallback : &factories;
        if (auto it = registry->find(item.type); it != registry->end())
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
