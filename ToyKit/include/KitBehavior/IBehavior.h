#pragma once

#include "KitSignal/Events.h"

namespace toy { struct InputState; }

namespace toy::kit {

class Prefab;

//=============================================================================
// IBehavior
//  Agent が本体（Prefab）に組み合わせる振る舞い。
//  同じ本体に対して、プレイヤー操作や NPC の行動を生成時に選べる。
//  本体の操作には Prefab の公開関数を使い、被弾などの通知は Signal で受け取る。
//=============================================================================
class IBehavior
{
public:
    virtual ~IBehavior() = default;

    // Agent の構築中に一度だけ呼ばれる。初期位置を記録する場合は AgentPlacement 付きで生成する。
    virtual void OnStart(Prefab& body) {}

    // Agent の更新時に本体がアクティブなら呼ばれる。
    virtual void OnUpdate(Prefab& body, float deltaTime) {}

    // 入力処理が必要な振る舞い（プレイヤー操作等）だけ override する
    virtual void OnInput(Prefab& body, const toy::InputState& state) {}

    // 本体の衝突通知から同期的に呼ばれる。相手のコライダーはこの呼び出し中だけ参照する。
    virtual void OnCollision(Prefab& body, const CollisionEvent& event) {}
};

} // namespace toy::kit
