# 第2章 Engine Runtime

[API リファレンス目次](README.md)

入力のフレーム状態、アニメーションの再生状態、ゲーム内時刻、単一起動を扱います。

ヘッダーは役割ごとに分かれています。入力とショートカットは `Input/`、再生処理とフラグは `Animation/`、ゲーム内時刻は `Environment/`、単一起動は `Engine/Runtime/` です。アニメーションのデータ定義と読み込みは `Asset/Animation/` にあります。

## 入力

ゲームとランチャーは、Developer Mode の設定にかかわらず **Ctrl+Shift+Q** で終了します。macOS では **⌘+Q** も使えます。

**Esc** はゲーム側で自由に使えます。キャンセルを許可した選択肢や確認ダイアログでは、B ボタンと同じ操作になります。独自の UI では `state.Keyboard.Pressed(toy::Key::Escape)` で押した瞬間を判定できます。

| API | 挙動 |
|---|---|
| `InputSystem::State()` | そのフレームの `InputState` を参照で取得します。 |
| `InputState::Down(button)` | 論理ボタンが現在押されているかを調べます。 |
| `Pressed(button)` / `Released(button)` | そのフレームで押されたか、離されたかを調べます。 |
| `InputState::Keyboard` / `Mouse` / `Gamepad` | デバイス固有の入力状態を参照します。 |
| `InputSystem::LoadButtonConfig(defaultPath, userPath)` | 論理ボタンと物理入力の割り当てを設定ファイルから読み込みます。 |

操作の割り当てを設定で差し替えたいときは `Button` を使います。単発の操作には `Pressed()`、押し続ける操作には `Down()` を使います。

ゲームは `ProcessInput(const toy::InputState& input)` に届く値を使います。コピーは次のフレームに進んでも変わりません。同じ操作に複数のキーを割り当てると、最初の押下と最後の解放だけを通知します。既存の InputConfig.json の KeyW、KeyA、KeyS、KeyD は Button の Up、Left、Down、Right に対応します。カメラは右スティックも独立して参照します。

```cpp
if (input.Keyboard.Pressed(toy::Key::Space)) Jump();
if (input.Mouse.Down(toy::MouseButton::Left)) Drag(input.Mouse.Delta());
if (input.Gamepad.IsConnected()) Move(input.Gamepad.LeftStick());
```

各デバイスで `State(code)` は ButtonState の Idle、Pressed、Held、Released を返します。マウスの Position はウィンドウの論理座標、Delta と Wheel はフレーム内の累積値です。パッドは 1 台を自動選択し、切断後に再接続できます。

モーダル UI が入力を占有したフレームでは通常のゲームフックを呼ばず、必要なメニュー操作だけを `ProcessCapturedInput` で扱います。別窓の操作中は F3、F7、F9、F10 だけを配信します。`InputSystem::State()` は配信前の診断用で、別窓の操作中もパッドの状態を含みます。入力先は `Capture()` で確認できます。

[InputSystem.h](../../../ToyLib/include/Input/InputSystem.h)

## アニメーション再生

| API | 挙動 |
|---|---|
| `AnimationPlayer::Play(animID, loop = true)` | 指定したアニメーションを再生します。 |
| `PlayOnce(animID, nextAnimID)` | 指定したアニメーションを一度再生し、終了後に次のアニメーションへ移ります。 |
| `PlayBlend(fromAnimID, toAnimID, duration)` | 指定した2つのアニメーションをブレンドして切り替えます。 |
| `SetPlayRate(rate)` / `Pause(paused)` / `IsFinished()` | 再生速度、一時停止、再生の終了状態を扱います。 |

`SkeletalMeshComponent` で再生する場合は、メッシュを設定した後に `GetAnimPlayer()` で再生状態を操作できます。

[AnimationPlayer.h](../../../ToyLib/include/Animation/AnimationPlayer.h) · [SkeletalMeshComponent.h](../../../ToyLib/include/Graphics/Mesh/SkeletalMeshComponent.h)

## ゲーム内時刻と単一起動

| API | 挙動 |
|---|---|
| `TimeOfDaySystem::SetTime(hour, minute, second)` | ゲーム内時刻を設定します。 |
| `SetTimeScale(scale)` / `SetRunning(r)` | ゲーム内時刻の進行速度と進行の有無を設定します。 |
| `GetHourFloat()` / `GetTimeOfDay01()` | 時刻を時間単位または一日を1とする割合で取得します。 |
| `SingleInstance::IsLocked()` | 単一起動用のロックを取得できたかを返します。 |

通常のゲームループでは `Application` がゲーム内時刻を更新します。単一起動のロックは `SingleInstance` インスタンスの寿命に結び付いています。

[TimeOfDaySystem.h](../../../ToyLib/include/Environment/TimeOfDaySystem.h) · [SingleInstance.h](../../../ToyLib/include/Engine/Runtime/SingleInstance.h)

## 使用例

論理ボタン A を押したフレームだけ、ゲーム内時刻を朝6時に設定します。

```cpp
#include "ToyLib.h"

void HandleClockInput(toy::Application& app, const toy::InputState& input)
{
    if (input.Pressed(toy::Button::A))
    {
        app.GetTimeOfDaySystem()->SetTime(6);
    }
}
```
