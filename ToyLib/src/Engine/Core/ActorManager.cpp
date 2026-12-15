#include "Engine/Core/ActorManager.h"
#include "UI/UIScreen.h"

namespace toy {

void ActorManager::Add(std::unique_ptr<Actor> actor)
{
    auto& list = mUpdating ? mPendingActors : mActors;
    list.push_back(std::move(actor));
}

void ActorManager::Destroy(Actor* actor)
{
    if (actor)
    {
        actor->DestroyActor();
    }
}

void ActorManager::ProcessInput(const InputState& state, bool uiCaptured)
{
    // 入力中に生成した個体は同じ入力を受けず、このフレームの Update には参加する。
    const auto count = mActors.size();
    for (std::size_t i = 0; i < count; ++i)
    {
        auto* actor = mActors[i].get();
        if (dynamic_cast<UIScreen*>(actor))
        {
            continue; // UIStack が入力を配布する
        }
        if (uiCaptured && !actor->GetAlwaysReceiveInput())
        {
            continue;
        }
        actor->ProcessInput(state);
    }
}

void ActorManager::Update(float deltaTime, bool uiPaused)
{
    mUpdating = true;
    for (auto& actor : mActors)
    {
        if (uiPaused && !actor->GetUpdateWhilePaused() && !dynamic_cast<UIScreen*>(actor.get()))
        {
            continue;
        }
        actor->Update(deltaTime);
    }
    mUpdating = false;
}

// 更新中に生成された Actor は初回の Update 前に描画されるため、ここでワールド変換を確定する。
void ActorManager::Finalize()
{
    for (auto& actor : mPendingActors)
    {
        actor->ComputeWorldTransform();
        mActors.push_back(std::move(actor));
    }
    mPendingActors.clear();
    std::erase_if(mActors, [](const auto& actor) { return actor->GetState() == Actor::State::Dead; });
}

void ActorManager::ApplyScreenLayouts()
{
    for (auto* list : { &mActors, &mPendingActors })
    {
        const auto count = list->size();
        for (std::size_t i = 0; i < count; ++i)
        {
            if (auto* screen = dynamic_cast<UIScreen*>((*list)[i].get()))
            {
                screen->ApplyLayout();
            }
        }
    }
}

void ActorManager::Clear()
{
    mPendingActors.clear();
    mActors.clear();
}

} // namespace toy
