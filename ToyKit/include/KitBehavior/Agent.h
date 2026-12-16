#pragma once

#include "KitBehavior/IAgent.h"
#include <memory>
#include <optional>
#include <utility>

namespace toy::kit {

// OnStart で初期位置を参照する行動には、生成時にこの配置を渡す。
struct AgentPlacement
{
    Vector3 position { Vector3::Zero };
    Quaternion rotation { Quaternion::Identity };
    std::optional<float> scale {};
};

//=============================================================================
// Agent<TPrefab>
//  TPrefab（Character 等）1体分の Prefab と、その振る舞い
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
        if (placement.scale) mBody.SetScale(*placement.scale);
        StartBehavior();
    }

    // 出現・退場の演出中は行動を止める。入力と衝突通知にも同じ IsActive の条件を使う。
    void Update(float deltaTime) override
    {
        if (mBehavior && mBody.IsActive())
        {
            mBehavior->OnUpdate(mBody, deltaTime);
        }
    }

    void ProcessInput(const toy::InputState& state) override
    {
        if (mBehavior && mBody.IsActive())
        {
            mBehavior->OnInput(mBody, state);
        }
    }

    TPrefab&       GetBody() override       { return mBody; }
    const TPrefab& GetBody() const override { return mBody; }

    // 行動を所有するのは Agent。行動を指定せずに生成した場合は nullptr を返す。
    IBehavior*       GetBehavior() override       { return mBehavior.get(); }
    const IBehavior* GetBehavior() const override { return mBehavior.get(); }

private:
    void StartBehavior()
    {
        mBody.OnCollision().Connect(
            [this](const CollisionEvent& e)
            {
                if (mBehavior && mBody.IsActive())
                {
                    mBehavior->OnCollision(mBody, e);
                }
            });

        if (mBehavior && mBody.IsActive())
        {
            mBehavior->OnStart(mBody);
        }
    }

    TPrefab                    mBody;
    std::unique_ptr<IBehavior> mBehavior;
};

} // namespace toy::kit
