# 第9章 Physics

[API リファレンス目次](README.md)

コライダーで当たり判定を定義し、`PhysWorld` でシーンを問い合わせます。重力・接地とターゲット検出には、それぞれ専用の Component を使えます。

## コライダーと形状

| API | 挙動 |
|---|---|
| `ColliderComponent::SetFlags(flags)` / `AddFlag(flag)` / `RemoveFlag(flag)` | 壁、地面、当たり判定の役割などをビットマスクで指定します。 |
| `HasAnyFlag(mask)` / `HasAllFlags(mask)` | マスクのいずれか、またはすべてのフラグを持つか調べます。 |
| `BoundingVolumeComponent::ComputeBoundingVolume(min, max)` / `ComputeFromMeshComponent(mesh)` | 座標の範囲やメッシュから境界形状を作ります。 |
| `LaserColliderComponent::SetRayLength(length)` / `GetRay()` | レーザー用コライダーのレイの長さと形状を扱います。 |

コライダーの形状には `GetBoundingVolume()` からアクセスできます。形状とフラグを設定してから、衝突判定やレイの問い合わせに使います。

[ColliderComponent.h](../../ToyLib/include/Physics/ColliderComponent.h) · [ColliderFlags.h](../../ToyLib/include/Physics/ColliderFlags.h) · [BoundingVolumeComponent.h](../../ToyLib/include/Physics/BoundingVolumeComponent.h) · [LaserColliderComponent.h](../../ToyLib/include/Physics/LaserColliderComponent.h)

## 問い合わせ・重力・センサー

| API | 挙動 |
|---|---|
| `Application::GetPhysWorld()` | シーンの物理ワールドを取得します。 |
| `PhysWorld::Raycast(origin, dir, maxDist, flagMask, outHit)` | フラグが一致する有効なコライダーの OBB を調べ、最も近いヒットを返します。 |
| `PhysWorld::QueryView(desc, outHits)` | 視野条件に合う対象を問い合わせます。 |
| `GravityComponent::Jump()` / `IsGrounded()` / `GetVelocityY()` | ジャンプ、接地状態、鉛直速度を扱います。 |
| `SensorComponent::GetNearestActor()` / `GetBestTarget()` | センサーが絞り込んだ候補から、最も近い Actor や最適なターゲットを取得します。 |

`Raycast()` が成功した場合、`RaycastHit` から衝突点、法線、距離、Actor を参照できます。

[PhysWorld.h](../../ToyLib/include/Physics/PhysWorld.h) · [GravityComponent.h](../../ToyLib/include/Physics/GravityComponent.h) · [SensorComponent.h](../../ToyLib/include/Physics/SensorComponent.h)

## 使用例

指定した位置から Z 軸の正方向へレイを飛ばし、壁のフラグを持つコライダーとの衝突を調べます。

```cpp
#include "ToyLib.h"
#include "Physics/ColliderFlags.h"

bool FindWall(toy::Application& app, const Vector3& origin,
              toy::RaycastHit& hit)
{
    return app.GetPhysWorld()->Raycast(
        origin, Vector3::UnitZ, 10.0f, toy::C_WALL, hit);
}
```
