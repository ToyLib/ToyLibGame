# Studio 対応のゲームを作る

リポジトリ直下で次を実行します。ID は大文字の英字で始め、半角英数字と単独のアンダースコアを使います。既存のゲーム・ツールと同名の ID は使えません。

```sh
cmake -DID=MyGame -P cmake/NewGame.cmake
cmake -S . -B build
cmake --build build --target GameApp
```

ランチャーで **MyGame** を選択します。矢印キーか左スティックで移動すると計時が始まります。15 秒以内に師匠へ近づき、画面に表示された決定ボタンを押すとクリアです。結果画面から再挑戦できます。

## 変更する場所

| Game/MyGame 内のファイル | 役割 |
|---|---|
| Entry.h | 表示名 DisplayName とプロジェクトのマウント |
| GameApp.cpp | シーン登録、開始シーン、ポーズメニュー |
| Scenes/RunScene.h | 制限時間、クリア条件、カメラ、HUD への値の設定 |
| Studio/Scenes/Run/Layout.json | 地形、範囲、Player と Master の配置。F10 の Layout で変更 |
| Studio/Scenes/Run/Environment.json | 天候、時刻、照明 |
| Studio/HUDs/Run.json | Goal の位置・フォント・色 |
| Studio/Characters | Toby、Master の定義。モデルとフォントは [ToyKit 標準アセット](standard-assets.md) を参照 |

最初の変更例として Layout で師匠を移動して保存し、シーンを再読み込みします。判定は NPC に追従します。RunScene の TimedRound に渡す秒数を変えたときは再ビルドします。

## ひな形の検証

BUILD_TESTING を有効にして StarterSmoke ターゲットをビルドし、ビルド先で実行します。Fixtures/StarterFixture に生成したシーンを使い、環境・Player・HUD、待機中の残り時間、時間切れ時のメニュー表示を検査します。
