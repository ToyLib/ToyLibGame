# 第3章 KitBehavior

[ToyKit API リファレンス目次](README.md)

`Agent<TPrefab>` は、Prefab と `IBehavior` を一組として所有します。同じ Prefab の見た目と構成を使いながら、個体ごとに行動を差し替えられます。

| API | 挙動 |
|---|---|
| `Agent<TPrefab>(app, behavior, args...)` | Prefab と Behavior を組み立て、衝突通知を接続して `OnStart()` を呼びます。 |
| `Agent::Update(dt)` / `ProcessInput(input)` | 呼び出し元のシーンなどからフレーム更新や入力を Behavior へ渡します。 |
| `GetBody()` / `GetBehavior()` | 所有する Prefab と Behavior にアクセスします。 |
| `IBehavior::OnStart(body)` / `OnUpdate(body, dt)` / `OnInput(body, input)` / `OnCollision(body, event)` | 独自の行動の初期化・更新・入力・衝突処理を実装します。 |
| `ChaseBehavior::SetTarget(target)` | 追跡先を指定します。視界センサーの検出で追跡を始め、停止距離や見失う距離の条件で待機に戻ります。 |
| `FleeBehavior::SetTarget(target)` | 逃走する相手を指定します。視界センサーの検出で逃走を始めます。 |
| `DirectionTowardPointXZ(body, point)` / `MoveTowardPointXZ(body, point, speed, dt, stopRange)` | XZ 平面で対象への方向を求め、停止距離を考慮して移動します。 |

標準の追跡・逃走は `HasSensorHit()` を開始条件に使い、移動先は `SetTarget()` で指定した Prefab の位置から求めます。対象は参照で保持されるため、行動を続ける間は生存させます。`MovementUtil` の移動ヘルパーは XZ 座標を操作します。経路探索や障害物回避が必要な場合は行動側で組み合わせます。

[Agent.h](../../../ToyKit/include/KitBehavior/Agent.h) · [IBehavior.h](../../../ToyKit/include/KitBehavior/IBehavior.h) · [ChaseBehavior.h](../../../ToyKit/include/KitBehavior/ChaseBehavior.h) · [ChaseBehaviorDesc.h](../../../ToyKit/include/KitBehavior/ChaseBehaviorDesc.h) · [FleeBehavior.h](../../../ToyKit/include/KitBehavior/FleeBehavior.h) · [FleeBehaviorDesc.h](../../../ToyKit/include/KitBehavior/FleeBehaviorDesc.h) · [MovementUtil.h](../../../ToyKit/include/KitBehavior/MovementUtil.h)

## 使用例

追跡 Behavior を Creature に取り付けます。体の設定では必要な視界センサーを有効にし、シーンの `Update()` から Agent を更新します。

```cpp
#include "ToyKit.h"

std::unique_ptr<toy::kit::Agent<toy::kit::Creature>> MakeChaser(
    toy::Application& app, const toy::kit::CreatureDesc& body,
    const toy::kit::ChaseBehaviorDesc& settings, toy::kit::Prefab& target)
{
    auto behavior = std::make_unique<toy::kit::ChaseBehavior>(settings);
    behavior->SetTarget(&target);
    return std::make_unique<toy::kit::Agent<toy::kit::Creature>>(
        &app, std::move(behavior), body);
}
```
