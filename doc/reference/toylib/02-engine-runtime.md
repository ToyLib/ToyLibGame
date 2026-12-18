# 第2章 Engine Runtime

[API リファレンス目次](README.md)

入力のフレーム状態、アニメーションの再生状態、ゲーム内時刻、単一起動を扱います。

ヘッダーは役割ごとに分かれています。入力とショートカットは `Input/`、再生処理とフラグは `Animation/`、ゲーム内時刻は `Environment/`、単一起動は `Engine/Runtime/` です。アニメーションのデータ定義と読み込みは `Asset/Animation/` にあります。

## 入力

ゲームとランチャーは、Developer Mode の設定にかかわらず **Ctrl+Shift+Q** で終了します。macOS では **⌘+Q** も使えます。

**Esc** はゲーム側で自由に使えます。キャンセルを許可した選択肢や確認ダイアログでは、B ボタンと同じ操作になります。独自の UI では `state.Keyboard.GetKeyState(SDL_SCANCODE_ESCAPE) == EPressed` で押した瞬間を判定できます。

| API | 挙動 |
|---|---|
| `InputSystem::GetState()` | そのフレームの `InputState` を参照で取得します。 |
| `InputState::IsButtonDown(button)` | 論理ボタンが現在押されているかを調べます。 |
| `IsButtonPressed(button)` / `IsButtonReleased(button)` | そのフレームで押されたか、離されたかを調べます。 |
| `InputState::Keyboard` / `Mouse` / `Controller` | デバイス固有の入力状態を参照します。 |
| `InputSystem::LoadButtonConfig(defaultPath, userPath)` | 論理ボタンと物理入力の割り当てを設定ファイルから読み込みます。 |

操作の割り当てを設定で差し替えたいときは `GameButton` を使います。単発の操作には `IsButtonPressed()`、押し続ける操作には `IsButtonDown()` を使います。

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
    if (input.IsButtonPressed(toy::GameButton::A))
    {
        app.GetTimeOfDaySystem()->SetTime(6);
    }
}
```
