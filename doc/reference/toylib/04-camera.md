# 第4章 Camera

[API リファレンス目次](README.md)

カメラは Actor に取り付ける Component です。追従、周回、定点の各方式から選び、`CameraManager` で表示に使うカメラへ切り替えます。

## カメラの選択

| API | 挙動 |
|---|---|
| `Application::GetCameraManager()` | アプリケーションのカメラ管理を取得します。 |
| `CameraManager::SetActiveCamera(camera)` / `GetActiveCamera()` | 表示に使うカメラを切り替え、現在のカメラを取得します。 |
| `CameraComponent::UpdateCamera(deltaTime)` | 独自カメラで視点の更新を実装するフックです。 |
| `CameraComponent::OnActivated(...)` | 切り替え時に呼ばれます。派生カメラが以前の視点を引き継ぐために使えます。 |

カメラ Component は生成時にマネージャーへ登録されます。Component の寿命は取り付け先の Actor が管理します。

[CameraManager.h](../../../ToyLib/include/Camera/CameraManager.h) · [CameraComponent.h](../../../ToyLib/include/Camera/CameraComponent.h)

## カメラの種類

| API | 挙動 |
|---|---|
| `FixedCameraComponent::LookAt(eye, target)` | 視点と注視点をワールド座標で設定します。 |
| `FollowCameraComponent::SetDistance(horz, vert)` | 所有 Actor を追うカメラの水平距離と高さを設定します。 |
| `FollowCameraComponent::SnapToIdeal()` | 追従カメラを設定位置へ移します。壁判定を有効にして途中に壁があれば手前に止めます。 |
| `OrbitCameraComponent` | 入力に応じて対象の周りを回るカメラです。 |
| `SetWallCollisionEnabled(bool)` / `IsWallCollisionEnabled()` | 壁判定を個別に設定・取得します。Orbit は既定でオン、Follow はオフです。Orbit の地面補正は独立しています。 |
| `SetFreezeYInAir(enable)` | 追従・周回カメラで、所有 Actor が空中にいる間の高さ制御を有効にします。 |

Follow と Orbit は [壁の検出処理](../../../ToyLib/src/Camera/CameraCollision.cpp) を共有します。壁判定を有効にした Follow は本体からカメラ側にある `C_WALL` の手前まで視点を寄せ、遮蔽が解けるとスプリングで元の距離へ戻ります。本体より前方の注視点と本体の間にある壁は対象外です。Orbit は距離と遮蔽を補間し、地面との距離も補正します。

固定の構図には定点カメラを使えます。プレイヤーに付けるカメラでは追従か周回を選び、必要に応じて空中での高さ制御を調整します。

[FixedCameraComponent.h](../../../ToyLib/include/Camera/FixedCameraComponent.h) · [FollowCameraComponent.h](../../../ToyLib/include/Camera/FollowCameraComponent.h) · [OrbitCameraComponent.h](../../../ToyLib/include/Camera/OrbitCameraComponent.h) · [CameraAirYController.h](../../../ToyLib/include/Camera/CameraAirYController.h)

## 使用例

カメラ用 Actor を生成し、原点を見下ろす定点カメラに切り替えます。

```cpp
#include "ToyLib.h"

void UseFixedCamera(toy::Application& app)
{
    auto* actor = app.GetActorManager()->Create<toy::Actor>();
    auto* camera = actor->CreateComponent<toy::FixedCameraComponent>();
    camera->LookAt(Vector3(0.0f, 5.0f, -10.0f), Vector3::Zero);
    app.GetCameraManager()->SetActiveCamera(camera);
}
```
