#pragma once

#include "Utils/Log.h"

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
            toy::LogWarn("Unregistered layout type: %s", item.type.c_str());
        }
    }
}

} // namespace toy::kit::detail
