#pragma once

#include "KitBehavior/IBehavior.h"
#include "KitBehavior/FleeBehaviorDesc.h"
#include "KitCore/KitStateMachine.h"

namespace toy::kit {

//=============================================================================
// FleeBehavior
//  索敵→逃走の汎用 AI（IBehavior）。ChaseBehavior の逆で、ターゲットを
//  body の視界センサー（Prefab::HasSensorHit）で捉えたら反対方向を向いて
//  走って逃げる。loseDistance より離れたら Idle に戻る（Noriko で最初に
//  使われ、Ninja が2人目の利用者になったためここへ昇格した。ChaseBehavior
//  と同じ流れ）。
//
//  モデルの正面がローカル-Z向きで作られている前提で、各キャラの Desc の
//  yawOffsetDeg=180 で見た目を GetForward() に揃える（Face*/Move* 関数は
//  向き補正を意識せず素直に書ける）。
//
//  逃走時間を指定すると、途中で振り返って距離を確認する（Observe）。
//  同じ「見つかったら逃げる」相手（Noriko/Ninja 等）は、体の Prefab Desc と
//  この FleeBehaviorDesc の値だけを変えて使い回せる。
//=============================================================================
class FleeBehavior : public IBehavior
{
public:
    explicit FleeBehavior(const FleeBehaviorDesc& desc) : mDesc(desc) {}

    // ターゲットを設定する（Prefab 越しに位置だけを参照する）
    void SetTarget(Prefab* target) { mTarget = target; }

    void OnStart(Prefab& body) override;
    void OnUpdate(Prefab& body, float deltaTime) override;

    enum class State { Idle, Flee, Observe };
    State GetState() const { return mFSM.GetState(); }

private:

    bool HasTarget() const { return mTarget != nullptr; }
    bool IsTargetTooClose() const;

    FleeBehaviorDesc mDesc;
    float mStateDuration = 0.0f;

    Prefab* mBody   = nullptr;
    Prefab* mTarget = nullptr;

    KitStateMachine<State> mFSM;
};

} // namespace toy::kit
