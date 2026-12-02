# 第1章 KitCore

[ToyKit API リファレンス目次](README.md)

`GameFlow` が現在のシーンを所有し、入力・更新・遷移を管理します。`IScene` の派生クラスでシーンごとの構成と振る舞いを定義します。

## シーンの構築と遷移

| API | 挙動 |
|---|---|
| `GameFlow(app)` / `SetInitialScene(scene)` | アプリケーションにフローを結び付け、最初のシーンを初期化してフェードインします。初期シーンの設定は起動時の1回です。 |
| `GameFlow::ProcessInput(input)` / `Update(deltaTime)` | `Application` の対応するフックから呼びます。通常状態ではシーンに処理を転送し、遷移中はフェードと切り替えを進めます。 |
| `RequestChange(next)` | 次のシーンへのフェード付き遷移を予約します。複数の要求は最後の行き先を使い、進行中の暗転は維持します。`nullptr` は無視されます。 |
| `GameFlow::Shutdown()` | ポーズメニューを閉じて破棄を予約し、遷移予約を取り消して現在のシーンを一度だけ終了します。 |
| `IScene::DefineEnvironment()` / `DefineWorld()` / `SpawnCharacters()` / `DefineUI()` | シーン開始時にこの順に呼ぶ構築フックです。必要なフェーズをオーバーライドします。 |
| `IScene::CreateActor<T>(args...)` | Actor を Application に作成し、シーンの終了処理に登録します。 |
| `IScene::UnloadScene()` | シーン独自の終了処理を行います。続いて、登録された Actor の破棄が予約されます。 |

`GameFlow::Init()` の現行実装は空です。通常の遷移では、暗転中に旧シーンを終了し、次の更新で新シーンを構築します。ゲーム終了時は `Application::ShutdownGame()` から `GameFlow::Shutdown()` を呼び、その後でフローを破棄します。Prefab と Agent はシーンメンバーなどで所有します。

[GameFlow.h](../../../ToyKit/include/KitCore/GameFlow.h) · [IScene.h](../../../ToyKit/include/KitCore/IScene.h)

## ポーズと状態遷移

| API | 挙動 |
|---|---|
| `EnablePauseMenu(desc)` / `IsPauseMenuOpen()` / `ClosePauseMenu()` | 共通ポーズメニューを設定し、開閉状態の確認や明示的な終了を行います。 |
| `IScene::AllowsPause()` / `GetPauseMenuItems()` | シーンでポーズ可能か、シーン固有の項目があるかを指定します。項目は再開、シーン固有、ゲーム共通の順です。 |
| `PauseMenuItem::closeMenu` | `false` にするとメニューを維持したまま選択コールバックを実行します。 |
| `KitStateMachine<T>::Register(...)` / `Start(initial)` | 更新・入場・退場コールバックを登録し、初期状態を一度だけ開始します。 |
| `To(next)` / `Update(deltaTime)` | 遷移を予約し、次の更新の先頭で適用します。同じ状態への遷移では入退場処理を実行しません。 |
| `GetState()` / `GetTimer()` / `IsEnterFrame()` | 現在の状態、経過秒数、入場直後の最初の更新を確認します。 |

モーダルUIが入力を捕捉している間は、`GameFlow` はシーンへ入力を転送しません。ゲームの一時停止を要求するUIが開いている間は、通常状態のシーン更新も止まります。

[PauseMenu.h](../../../ToyKit/include/KitCore/PauseMenu.h) · [KitStateMachine.h](../../../ToyKit/include/KitCore/KitStateMachine.h)

## 使用例

`Application::InitGame()` から最初のシーンを設定し、その後アプリケーションの入力・更新フックから返されたフローを駆動します。終了フックでは `flow->Shutdown()` を呼びます。

```cpp
#include "ToyKit.h"

class FieldScene final : public toy::kit::IScene
{
protected:
    void DefineEnvironment() override
    {
        GetApp()->GetTimeOfDaySystem()->SetTime(9);
    }
};

std::unique_ptr<toy::kit::GameFlow> StartGame(toy::Application& app)
{
    auto flow = std::make_unique<toy::kit::GameFlow>(&app);
    flow->SetInitialScene(std::make_unique<FieldScene>());
    return flow;
}
```
