#pragma once

#include "KitBehavior/Agent.h"

#include <memory>
#include <utility>

namespace onitaiji {

template<class TAgent, class TBodyDesc>
std::unique_ptr<TAgent> MakeAgent(toy::Application* app, const Vector3& position,
                                  const TBodyDesc& bodyDesc,
                                  std::unique_ptr<toy::kit::IBehavior> behavior)
{
    auto agent = std::make_unique<TAgent>(app, std::move(behavior), bodyDesc);
    agent->GetBody().SetPosition(position);
    return agent;
}

} // namespace onitaiji
