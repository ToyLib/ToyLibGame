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
| `DebugMonitor::SetEnabled(enabled)` | デバッグ統計のオーバーレイ表示を設定します。 |
| `DebugMonitor::SetWireVisible(visible)` | デバッグ用ワイヤ表示の状態を設定します。 |
| `DebugWireframeComponent` | デバッグ表示に使うワイヤフレーム Component です。 |

`Application` はデバッグ有効時に `DebugMonitor` を生成します。`GetDebugMonitor()` はデバッグ無効時には `nullptr` を返します。モニターは Actor 数に含まれず、UI のポーズ中も統計を更新します。

F3 で右上の ImGui パネルを開閉します。ゲームを止めずに統計を確認でき、各見出しはクリックで折りたためます。

- **Performance** のグラフは直近 180 フレームの実測 FPS を左から右へ表示します。下の数値は表示中のフレーム数と最低・最高 FPS です。F3 を開き直すと履歴をリセットします。見出しの FPS は平滑化した値で、ほかの統計値とともに約 0.25 秒ごとに更新します。
- **Renderer** のチェックボックスで VSync、デバッグ用ワイヤ、影を切り替えます。設定ファイルには保存しません。F2 は VSync、F4 はワイヤ表示に対応します。Onitaiji ではプレイ中に F6 で影を切り替えることもできます。
- **Scene** には Actor 数や描画回数、**Update breakdown** には物理やゲーム更新などの処理時間を表示します。

`DebugStats::DeltaTimeMs` と `FPS` は実際のフレーム間隔から算出します。ゲーム更新には従来どおり最大 25 ms の時間刻みを使用します。

[Application.h](../../ToyLib/include/Engine/Core/Application.h) · [DebugStats.h](../../ToyLib/include/Engine/Debug/DebugStats.h) · [DebugMonitor.h](../../ToyLib/include/Engine/Debug/DebugMonitor.h) · [DebugWireframeComponent.h](../../ToyLib/include/Engine/Debug/DebugWireframeComponent.h)

## 使用例

デバッグを有効にして起動したゲームで、Actor の前方を矢印で表示します。毎フレーム描く場合は、呼び出し側でフレームの先頭に一度だけ線を消去します。

```cpp
#include "ToyLib.h"

void DrawForward(const toy::Actor& actor)
{
    toy::DebugDraw::Arrow(actor.GetPosition(), actor.GetForward(), 2.0f);
}
```

## ImGui の開発用パネル

[ImGuiSystem.h](../../ToyLib/include/Engine/Debug/ImGuiSystem.h) の `RegisterPanel()` に描画処理を登録します。返されたハンドルをパネルの所有者が保持し、閉じるときに `reset()` します。最後のハンドルを破棄すると登録が解除されます。

```cpp
#include "ToyLib.h"
#include <imgui.h>

class StatsPanel
{
public:
    void Open(toy::Application& app)
    {
        mPanel = app.GetImGuiSystem()->RegisterPanel([&app]
        {
            if (ImGui::Begin("Frame stats"))
                ImGui::Text("%.1f FPS", app.GetDebugStats().FPS);
            ImGui::End();
        });
    }

    void Close() { mPanel.reset(); }

private:
    toy::ImGuiSystem::PanelHandle mPanel;
};
```

- 登録・解除はメインスレッドで行います。コールバックが参照するオブジェクトを破棄する前に登録を解除してください。
- `Application` が入力処理の開始時に初期化し、ゲーム更新後に全パネルを登録順に描画します。描画中に追加したパネルは次のフレームから表示されます。
- パネルの登録だけではゲームを停止せず、入力も遮断しません。`WantsMouse()` と `WantsKeyboard()` は直前のフレームで ImGui が入力を必要としていたかを返します。モーダル画面の一時停止や入力制御には既存の `UIStack` を使います。
- F3・F9・F10 はゲーム UI の仮想解像度（標準 1280×720）を基準に配置します。マウス位置と描画倍率は同じ `UIScaleInfo` から計算します。ゲーム内では OpenGL 3 または Vulkan 用の Dear ImGui 公式バックエンドが、通常 UI とフェードの後に直接描画します。ランチャーは引き続き SDL Renderer を使用します。
- パネルのコールバックはゲーム更新後、シーンの描画前に実行されます。F3 の Render 時間には ImGui の描画コマンド発行が含まれます。パネルのレイアウト計算は Render の計測開始前に行います。
- Vulkan ではリサイズや VSync 切り替えに伴いスワップチェーンが再作成されると、次のパネル描画時にパイプラインを更新します。最後のパネルを閉じる際は GPU の処理完了を待ってリソースを解放します。

## Lighting Editor

デバッグ有効時に F9 で [LightingEditor](../../ToyLib/include/Engine/Debug/LightingEditor.h) を開閉します。ゲーム進行は止まりません。タイトルバーをドラッグすると F3 や F10 と並べて使えます。`Application::GetLightingEditor()` はデバッグ無効時に `nullptr` を返します。

- **Environment details** は参照専用です。`LightingManager::IsWeatherControlled()` は WeatherDomeComponent の登録中に true を返し、パネルに「AUTO / Weather」と表示されます。環境光、平行光源、太陽の強さ、霧の現在値を確認できます。
- **Point lights** は登録済みの光源を所有 Actor の名前で一覧表示します。見出しを開いて有効状態、色、強度、半径、距離減衰の定数項・一次項・二次項を変更できます。位置は所有 Actor に追従するため参照専用です。無効にした光源も再度有効にできます。
- 変更はシーン内の光源に即時反映し、パネルを閉じても維持します。ファイルには保存しないため、シーンを読み直すと初期設定に戻ります。
