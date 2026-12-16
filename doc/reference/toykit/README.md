# ToyKit API リファレンス

[ToyKit でゲームを作る](../../toykit/README.md)

[ToyLib API リファレンス](../toylib/README.md)

ToyKit は ToyLib の Actor、Component、UI を組み合わせて、シーンとゲーム内のオブジェクトを組み立てるための C++ ツールキットです。通常は [`ToyKit.h`](../../../ToyKit/include/ToyKit.h) をインクルードします。名前空間は `toy::kit` です。

地面の配置からキャラクターの操作、クリア・敗北時の遷移までの手順は [ToyKitでフィールドを作り、ステージを進める](../../toykit/field.md) を参照してください。

| 章 | 内容 |
|---|---|
| [1. KitCore](01-kit-core.md) | シーンの構築と遷移、ポーズメニュー、ステートマシン |
| [2. KitPrefab](02-kit-prefab.md) | キャラクター、飛翔物、静的オブジェクトの構成・操作・配置 |
| [3. KitBehavior](03-kit-behavior.md) | Prefab と振る舞いの組み合わせ、追跡・逃走 |
| [4. KitSignal](04-kit-signal.md) | 衝突、接地、ロックオン状態の通知 |
| [5. KitCharacter](05-kit-character.md) | モデル定義、Character Designerとの連携、JSONからの敵・NPC生成 |
| [6. KitObject](06-kit-object.md) | Object Designer の定義、Actor への配置、エフェクトの追従 |
| [7. KitScenario](07-kit-scenario.md) | セリフ、ナレーション、選択肢、終了通知 |
| [8. KitHUD](08-kit-hud.md) | HUD の表示枠、親子配置、アンカーと座標計算 |
| [9. KitCutscene](09-kit-cutscene.md) | 二人の会話構図、振り向き、視点の復帰と中断 |

現行APIを使う上での課題と追加機能の優先順位は [機能候補](../../development/roadmap/toykit.md) にまとめています。設計方針や Actor の寿命管理については、[ToyKit 設計方針](../../development/design/toykit.md) と [Actor ライフサイクルのルール](../../toykit/actor-lifecycle.md) を参照してください。
