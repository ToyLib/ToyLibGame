#pragma once

#include "KitBehavior/IAgent.h"
#include <memory>
#include <utility>

namespace toy::kit {

struct AgentPlacement
{
    Vector3 position;
    Quaternion rotation = Quaternion::Identity;
};

//=============================================================================
// Agent<TPrefab>
//  TPrefab（Creature/Humanoid 等）1体分の Prefab と、その振る舞い
//  （IBehavior）を組み合わせて保持する汎用 Game Logic ラッパー。
//
//  TPrefab 固有の設定（ターゲット指定など）は、Agent に渡す前に
//  IBehavior 側で済ませておく（例: ChaseBehavior::SetTarget）。
//=============================================================================
template<class TPrefab>
class Agent : public IAgent
{
public:
    template<class... Args>
    Agent(toy::Application* app, std::unique_ptr<IBehavior> behavior, Args&&... args)
        : mBody(app, std::forward<Args>(args)...)
        , mBehavior(std::move(behavior))
    {
        StartBehavior();
    }

    template<class... Args>
    Agent(toy::Application* app, const AgentPlacement& placement,
          std::unique_ptr<IBehavior> behavior, Args&&... args)
        : mBody(app, std::forward<Args>(args)...)
        , mBehavior(std::move(behavior))
    {
        mBody.SetPosition(placement.position);
        mBody.SetRotation(placement.rotation);
        StartBehavior();
    }

    void Update(float deltaTime) override
    {
        if (mBehavior && mBody.IsActive()) mBehavior->OnUpdate(mBody, deltaTime);
    }

    void ProcessInput(const toy::InputState& state) override
    {
        if (mBehavior && mBody.IsActive()) mBehavior->OnInput(mBody, state);
    }

    TPrefab&       GetBody() override       { return mBody; }
    const TPrefab& GetBody() const override { return mBody; }

    // 具体的な Behavior 型に触りたい場合（Signal を外から購読する等）用。
    // 普段は不要——Behavior 固有の設定は Agent に渡す前に済ませておく。
    IBehavior*       GetBehavior() override       { return mBehavior.get(); }
    const IBehavior* GetBehavior() const override { return mBehavior.get(); }

private:
    void StartBehavior()
    {
        mBody.OnCollision().Connect(
            [this](const CollisionEvent& e)
            {
                if (mBehavior && mBody.IsActive()) mBehavior->OnCollision(mBody, e);
            });

        if (mBehavior && mBody.IsActive()) mBehavior->OnStart(mBody);
    }

    TPrefab                    mBody;
    std::unique_ptr<IBehavior> mBehavior;
};

} // namespace toy::kit
