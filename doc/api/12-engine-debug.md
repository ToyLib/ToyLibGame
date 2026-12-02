# 第12章 Engine Debug

[API リファレンス目次](README.md)

デバッグ線、当たり判定のワイヤ表示、フレーム統計のオーバーレイを使って、実行中の状態を調べられます。

## デバッグ描画

| API | 挙動 |
|---|---|
| `Application::SetEnableDebug(enabled)` | 初期化時にデバッグ用 Actor と描画システムを作成するかを設定します。 |
| `DebugDraw::Line(a, b)` / `Ray(origin, dir, length)` | ワールド座標で線分やレイを登録します。 |
| `DebugDraw::Box(min, max)` / `Sphere(center, radius, segments)` | 軸に沿った箱や球の輪郭を登録します。 |
| `DebugDraw::Arrow(origin, dir, length)` / `Clear()` | 向きを示す矢印を登録するか、蓄積した線を消去します。 |

デバッグを有効にして起動した後に描画を登録します。デバッグ線の表示は F5 で切り替えられます。毎フレーム登録し直す場合は、先に `Clear()` を呼びます。

[DebugDraw.h](../../ToyLib/include/Engine/Debug/DebugDraw.h) · [DebugDrawSystem.h](../../ToyLib/include/Engine/Debug/DebugDrawSystem.h) · [DebugDrawActor.h](../../ToyLib/include/Engine/Debug/DebugDrawActor.h) · [DebugDrawComponent.h](../../ToyLib/include/Engine/Debug/DebugDrawComponent.h)

## 統計とワイヤ表示

| API | 挙動 |
|---|---|
| `Application::GetDebugStats()` | ミリ秒単位の各処理時間など、デバッグ統計を参照します。 |
| `DebugOverlayActor::SetEnabled(enabled)` | デバッグ統計のオーバーレイ表示を設定します。 |
| `DebugOverlayActor::SetWireVisible(visible)` | デバッグ用ワイヤ表示の状態を設定します。 |
| `DebugWireframeComponent` | デバッグ表示に使うワイヤフレーム Component です。 |

組み込みのデバッグ用 Actor は、デバッグを有効にした `Application` が初期化時に作成します。

[Application.h](../../ToyLib/include/Engine/Core/Application.h) · [DebugStats.h](../../ToyLib/include/Engine/Debug/DebugStats.h) · [DebugOverlayActor.h](../../ToyLib/include/Engine/Debug/DebugOverlayActor.h) · [DebugWireframeComponent.h](../../ToyLib/include/Engine/Debug/DebugWireframeComponent.h)

## 使用例

デバッグを有効にして起動したゲームで、Actor の前方を矢印で表示します。毎フレーム描く場合は、呼び出し側でフレームの先頭に一度だけ線を消去します。

```cpp
#include "ToyLib.h"

void DrawForward(const toy::Actor& actor)
{
    toy::DebugDraw::Arrow(actor.GetPosition(), actor.GetForward(), 2.0f);
}
```
