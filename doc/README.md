# ToyLib Studio ドキュメント

[ToyLib Studio のトップ](../README.md)

## 1. 開発環境を作る

[リポジトリを取得](setup/README.md#リポジトリの取得)し、[Windows](setup/README.md#windows)・[macOS](setup/README.md#macos)・[Linux](setup/README.md#linux) の手順でゲーム一覧が開くことを確認します。起動できない場合は [トラブルシューティング](setup/README.md#ビルドや起動でエラーが出る場合) を参照してください。

## 2. ToyKit でゲームを作る

まず [Signal Tap を作る](toykit/README.md) で、入力、時間制限、勝敗、再挑戦までを実装します。次に、自分のゲームに必要な部分を追加します。

| 作りたいもの | 読むガイド |
|---|---|
| タイトル、プレイ、結果画面をつなぐ仕組み | [シーンとゲームの全体構成](toykit/architecture.md) |
| 地形、障害物、ゴールのあるステージ | [フィールドとクリア判定](toykit/field.md) |
| 新作のシーンを作り、キャラクター、配置、天候、BGM を調整する | [Character Designer と Scene Editor の導入](toykit/character-workflow.md) |
| 炎、水しぶき、雪などの演出を作って配置する | [Particle Designer](../tools/Studio/ParticleDesigner/README.md) |
| 初期シーンと Signal によるシーン遷移を編集する | [Game Flow Designer](../tools/Studio/FlowDesigner/README.md) |
| セリフやナレーション、選択肢の分岐を編集する | [Scenario Designer](../tools/Studio/ScenarioDesigner/README.md) |
| 当たり判定や環境音のある小物を作って配置する | [Object Designer](../tools/Studio/ObjectDesigner/README.md) |
| 操作キャラクターや NPC | [Prefab と行動の組み合わせ](toykit/prefab.md) |
| シーン終了時の後片付け | [Actor のライフサイクル](toykit/actor-lifecycle.md) |
| スコアやメニュー、画面演出 | [UI](toykit/ui.md) · [ポストエフェクト](toykit/post-effects.md) |

## 3. ToyGen で作品を生成する

[AI への依頼と最小コード](toygen/README.md) で球体を表示し、カメラ操作を確認します。次に [衛星の動き、入力判定、再挑戦](toygen/README.md#デモにルールを加えてゲームにする) を順番に追加します。

## ToyLib と ToyKit の内部構造を調べる

[全体構成](development/architecture/toylib-toykit.md) · [1 フレームの処理順](development/architecture/frame.md) · [設計判断と変更後の確認方法](development/design/runtime.md)

## 参考情報

- [API リファレンス](reference/README.md) でクラスや関数の引数、戻り値を調べる
- [作品別の資料](examples/README.md) で操作方法や特定のキャラクターの実装を調べる
- [開発者向け資料](development/README.md) でライブラリの設計判断や今後の課題を確認する
