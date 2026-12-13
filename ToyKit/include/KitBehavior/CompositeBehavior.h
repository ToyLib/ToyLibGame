#pragma once

#include "KitBehavior/ActionDuration.h"
#include "KitBehavior/IAction.h"
#include "KitBehavior/IBehavior.h"
#include "KitCore/KitStateMachine.h"

#include <cstdlib>
#include <functional>
#include <memory>
#include <unordered_map>
#include <utility>
#include <vector>

namespace toy::kit {

// Agent に渡す前に行動と遷移を登録する。成立した最初の遷移を次フレームに適用する。
template<class State>
class CompositeBehavior : public IBehavior
{
public:
    using Condition = std::function<bool(const ActionContext&)>;

    explicit CompositeBehavior(State initial) : mInitial(initial) {}
    CompositeBehavior(const CompositeBehavior&) = delete;
    CompositeBehavior& operator=(const CompositeBehavior&) = delete;

    void SetTarget(Prefab* target) { mTarget = target; }

    State GetState() const { return mFSM.GetState(); }

    // 被弾など、通常の遷移条件より優先する外部イベント用。
    void RequestState(State next)
    {
        assert(mBody && mActions.count(next));
        mFSM.To(next);
    }

    void AddAction(State state, std::unique_ptr<IAction> action, float minSec = 0.0f, float maxSec = 0.0f)
    {
        assert(!mBody && action);
        mActions[state] = {std::move(action), minSec, maxSec};
    }

    void AddTransition(State from, State to, Condition condition)
    {
        assert(!mBody && condition);
        mTransitions.push_back({from, to, std::move(condition), to, {}});
    }

    // 条件が成立した時点で一度だけ抽選する。外れた場合も必ず代替行動へ遷移する。
    void AddChoice(State from, State first, State second, Condition ready,
                   std::function<float(const ActionContext&)> firstChance)
    {
        assert(!mBody && ready && firstChance);
        mTransitions.push_back({from, first, std::move(ready), second, std::move(firstChance)});
    }

    void OnStart(Prefab& body) override
    {
        mBody = &body;
        mHomePosition = body.GetPosition();
        assert(mActions.count(mInitial));
        for (const auto& rule : mTransitions)
        {
            assert(mActions.count(rule.from) && mActions.count(rule.to) && mActions.count(rule.alternative));
        }

        for (const auto& entry : mActions)
        {
            const State state = entry.first;
            IAction* action = entry.second.action.get();
            mFSM.Register(state,
                [this, action](float dt) { action->OnUpdate(Context(), dt); },
                [this, state, action]
                {
                    const auto& settings = mActions.at(state);
                    mDuration = settings.maxSec > 0.0f ? RandomDuration(settings.minSec, settings.maxSec) : 0.0f;
                    action->OnEnter(Context());
                },
                [this, action] { action->OnExit(Context()); });
        }
        mFSM.Start(mInitial);
    }

    void OnUpdate(Prefab&, float deltaTime) override
    {
        mFSM.Update(deltaTime);
        const auto ctx = Context();
        for (const auto& rule : mTransitions)
        {
            if (rule.from == mFSM.GetState() && rule.condition(ctx))
            {
                State next = rule.to;
                if (rule.firstChance)
                {
                    const float chance = rule.firstChance(ctx);
                    if (chance <= 0.0f || (chance < 1.0f && std::rand() / (RAND_MAX + 1.0) >= chance))
                    {
                        next = rule.alternative;
                    }
                }
                mFSM.To(next);
                break;
            }
        }
    }

private:
    struct ActionEntry
    {
        std::unique_ptr<IAction> action;
        float minSec;
        float maxSec;
    };

    struct Transition
    {
        State from;
        State to;
        Condition condition;
        State alternative;
        std::function<float(const ActionContext&)> firstChance;
    };

    ActionContext Context() const { return {*mBody, mTarget, mFSM.GetTimer(), mDuration, mHomePosition}; }

    State mInitial;
    Prefab* mBody = nullptr;
    Prefab* mTarget = nullptr;
    Vector3 mHomePosition = Vector3::Zero;
    float mDuration = 0.0f;
    std::unordered_map<State, ActionEntry> mActions;
    std::vector<Transition> mTransitions;
    KitStateMachine<State> mFSM;
};

} // namespace toy::kit
