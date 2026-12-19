#pragma once
#include <type_traits>

#include "Engine/Core/Actor.h"
#include <cstddef>
#include <memory>
#include <utility>
#include <vector>

namespace toy {

class Application;

//=============================================================================
// ActorManager
//  Actor の生成から回収までを管理する。更新中に生成した Actor は Finalize() で合流する。
//  Destroy() は破棄を予約し、実際の回収は更新処理を抜けてから行う。
//=============================================================================
class ActorManager
{
public:
    explicit ActorManager(Application* app) : mApp(app) {}
    ActorManager(const ActorManager&) = delete;
    ActorManager& operator=(const ActorManager&) = delete;

    // 所有権は Manager に残る。長期参照には Actor::GetHandle() を使う。
    template<class T, class... Args>
    T* Create(Args&&... args)
    {
        static_assert(!std::is_same_v<T, StandaloneActor>, "StandaloneActor is ticked by its owner");
        auto actor = std::make_unique<T>(mApp, std::forward<Args>(args)...);
        auto* result = actor.get();
        Add(std::move(actor));
        return result;
    }

    void Destroy(Actor* actor);
    std::size_t GetCount() const { return mActors.size(); }

    // フレーム進行は Application が担当する。Actor のコールバックからは呼ばない。
    void ProcessInput(const InputState& state, bool uiCaptured);
    void Update(float deltaTime, bool uiPaused);
    void Finalize();

private:
    friend class Application;
    void ApplyScreenLayouts();
    void Clear();
    void Add(std::unique_ptr<Actor> actor);

    Application* mApp;
    std::vector<std::unique_ptr<Actor>> mActors;
    std::vector<std::unique_ptr<Actor>> mPendingActors;
    bool mUpdating { false };
};

} // namespace toy
