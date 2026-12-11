#include "Skirmisher.h"
#include "ChaseAttackBehavior.h"

namespace onitaiji {

//-----------------------------------------------------------------------------
std::unique_ptr<Skirmisher> MakeSkirmisher(toy::Application* app, const Vector3& position, toy::kit::Prefab* target,
                                            const toy::kit::HumanoidDesc& bodyDesc,
                                            const toy::kit::FleeBehaviorDesc& behaviorDesc)
{
    auto behavior = std::make_unique<toy::kit::FleeBehavior>(behaviorDesc);
    behavior->SetTarget(target);
    return toy::kit::MakeAgent(app, bodyDesc, std::move(behavior), position);
}

//-----------------------------------------------------------------------------
std::unique_ptr<Skirmisher> MakeSkirmisher(toy::Application* app, const Vector3& position, toy::kit::Prefab* target,
                                            const toy::kit::HumanoidDesc& bodyDesc,
                                            const toy::kit::ChaseBehaviorDesc& behaviorDesc)
{
    auto behavior = std::make_unique<toy::kit::ChaseBehavior>(behaviorDesc);
    behavior->SetTarget(target);
    return toy::kit::MakeAgent(app, bodyDesc, std::move(behavior), position);
}

//-----------------------------------------------------------------------------
std::unique_ptr<Skirmisher> MakeSkirmisher(toy::Application* app, const Vector3& position, toy::kit::Prefab* target,
                                            const toy::kit::HumanoidDesc& bodyDesc,
                                            const ChaseAttackBehaviorDesc& behaviorDesc)
{
    auto behavior = std::make_unique<ChaseAttackBehavior>(behaviorDesc);
    behavior->SetTarget(target);
    return toy::kit::MakeAgent(app, bodyDesc, std::move(behavior), position);
}

} // namespace onitaiji
