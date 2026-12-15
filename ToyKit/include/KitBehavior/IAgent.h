#pragma once

#include "KitBehavior/IBehavior.h"
#include "KitPrefab/Prefab.h"

namespace toy::kit {

// 身体の具体型を区別せずに Agent を扱うための共通操作。
class IAgent
{
public:
    virtual ~IAgent() = default;

    virtual void Update(float deltaTime) = 0;
    virtual void ProcessInput(const toy::InputState& state) = 0;

    virtual Prefab& GetBody() = 0;
    virtual const Prefab& GetBody() const = 0;
    virtual IBehavior* GetBehavior() = 0;
    virtual const IBehavior* GetBehavior() const = 0;
};

} // namespace toy::kit
