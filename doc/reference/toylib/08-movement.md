# 第8章 Movement

[API リファレンス目次](README.md)

Actor の位置と向きをフレームごとに更新します。速度を直接設定する基本クラスに加え、入力、追従、慣性、周回に対応する派生クラスがあります。

## 速度と移動制御

| API | 挙動 |
|---|---|
| `SetForwardSpeed(speed)` / `SetRightSpeed(speed)` / `SetVerticalSpeed(speed)` | 前後、左右、上下の移動速度を設定します。 |
| `SetAngularSpeed(speed)` | Y 軸周りの回転速度を度/秒で設定します。 |
| `SetIsMovable(enabled)` / `SetIsTurnable(enabled)` | 移動と回転の許可フラグを設定します。移動を無効にすると速度もリセットされます。 |
| `Reset()` | 移動・回転速度をリセットします。 |

`MoveComponent` は設定した速度を毎フレームの経過秒数に応じて適用します。移動方向は Actor のローカル軸に従います。基底の `Update()` は設定済みの速度を適用し、許可フラグを参照する処理は派生クラスにあります。

[MoveComponent.h](../../../ToyLib/include/Movement/MoveComponent.h)

## 移動方式

| API | 挙動 |
|---|---|
| `DirMoveComponent` / `FPSMoveComponent` | 入力に応じた方向移動や FPS 向けの操作を扱います。 |
| `FollowMoveComponent::SetTarget(target)` / `SetFollowDistance(distance)` | 追従対象と目安の距離を設定します。 |
| `InertiaMoveComponent::SetTargetVerticalSpeed(speed)` / `SetAngularAcceleration(acc)` | 上下の目標速度や回転の加速度を設定します。 |
| `OrbitMoveComponent::SetCenterActor(center)` / `SetRadiusRange(min, max)` | 周回の中心と半径の範囲を設定します。 |

追従や周回の対象は Actor ポインタで指定します。対象の破棄時には参照を外すか、移動側も破棄する構成にします。

[DirMoveComponent.h](../../../ToyLib/include/Movement/DirMoveComponent.h) · [FPSMoveComponent.h](../../../ToyLib/include/Movement/FPSMoveComponent.h) · [FollowMoveComponent.h](../../../ToyLib/include/Movement/FollowMoveComponent.h) · [InertiaMoveComponent.h](../../../ToyLib/include/Movement/InertiaMoveComponent.h) · [OrbitMoveComponent.h](../../../ToyLib/include/Movement/OrbitMoveComponent.h)

## 使用例

Actor に基本の移動 Component を取り付け、前方へ進めます。

```cpp
#include "ToyLib.h"

void StartMovingForward(toy::Actor& actor)
{
    auto* move = actor.CreateComponent<toy::MoveComponent>();
    move->SetForwardSpeed(2.0f);
}
```
