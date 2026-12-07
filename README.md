<p align="center">
  <img src="./toylib_logo.png" alt="ToyLib logo" width="300"/>
</p>

# ToyLib

## A lightweight C++ game engine for learning modern game programming

<p align="center">
  <a href="./LICENSE">
    <img src="https://img.shields.io/badge/License-MIT-blue.svg" alt="License: MIT">
  </a>
  <a href="https://github.com/ToyLib/ToyLibGame/issues">
    <img src="https://img.shields.io/github/issues/ToyLib/ToyLibGame" alt="Issues">
  </a>
  <a href="https://github.com/ToyLib/ToyLibGame/stargazers">
    <img src="https://img.shields.io/github/stars/ToyLib/ToyLibGame?style=social" alt="Stars">
  </a>
</p>

---

## 🧸 What is ToyLib?

ToyLibは、***Modern C++（C++20）でゲームプログラミングを学ぶための軽量ゲームエンジン／クラスライブラリ***です。

「***ゲームプログラマのオモチャ***」をコンセプトに、ソースコード全体を理解できる規模を維持しながら、本格的な3Dゲームを開発できます。

巨大なゲームエンジンをブラックボックスとして利用するのではなく、自ら改造し、仕組みを理解しながらゲーム開発を楽しむことを目指しています。

---

## 📁 リポジトリ構成

| ディレクトリ | 内容 |
|---|---|
| `ToyLib/` | エンジン本体（Actor/Component、描画、物理、音、UI など） |
| `ToyKit/` | ゲーム開発用テンプレート（シーン管理、Prefab、Behavior、Signal） |
| `Game/` | サンプル（`OniTaiji` / `TestRPG` / `Fermat` / `SpiralGalaxy`）とそのアセット・設定 |
| `doc/` | 設計ルール・利用ガイド、CMake / VSCode 設定テンプレート |
| `tools/` | 開発者向け補助ツール（設定エディタ、glTFアニメーション一覧） |
| `toylib_api_reference.md` | 主要クラスの API リファレンス |

名前空間は `toy::`（ToyKit は `toy::kit::`）です。

FERMAT の起動方法、操作キー、オートプレイの見方は [FERMAT 操作マニュアル](./doc/Fermat_Manual.md) を参照してください。

---

# ライブラリ構成

## ToyLib（基本ライブラリ）

ゲームエンジンとして共通に利用する機能を提供します。

### Engine Core

- Actor / Component ベースの構成
- `Application` を継承してゲームを作り、`TOYLIB_REGISTER_APP`（単体アプリ）か `TOYLIB_REGISTER_LAUNCHER`（起動画面つき）で登録
- 入力システム（キーボード / ゲームパッド、JSON によるボタン割り当て）
- 昼夜サイクル（TimeOfDaySystem）

### Rendering

- **OpenGL / Vulkan のデュアルバックエンド**（`Application_Settings.json` の `renderer_backend` で `GL` / `VK` を切り替え。ゲームコードは共通）
- スケルタルアニメーション対応3Dモデル（glTF 推奨 / FBX / DirectX X など、Assimp 経由）
- シャドウマッピング
- ポイントライト、時間帯によるライティング変化、フォグ
- GPU パーティクル（JSON で定義）
- スプライト / テキスト / ビルボード / 9スライススプライト
- シーンキャプチャ、レンダーサーフェス
- ポストエフェクト（Sepia / CRT / FeilyLand / Noisy / Grayscale / Monochrome / Watercolor / OldFilm、最大2段チェーン）

### Environment

- スカイドーム
- 天候表現（雨・雪などのドーム / スクリーンオーバーレイ）、積雪フィールド

### Camera

- 追従カメラ / オービットカメラ / 定点カメラ
- CameraManager によるカメラ切り替え

### Movement

- 方向移動 / FPS移動 / 追従移動 / 慣性移動 / オービット移動

### Physics

- 衝突判定（OBB 等のバウンディングボリューム、レーザーコライダー）
- 重力処理、地形衝突、壁判定
- 距離・方角センサー

### Audio

- 3Dサウンド（OpenAL Soft）
- BGMストリーミング再生（Ogg Vorbis）
- サウンドミキサー

### UI

- UIスタックによる入力の配送、アンカー付きレイアウト
- メッセージウィンドウ（折り返し・改ページ・文字送り）
- 選択リスト、選択肢付きメッセージ、確認ダイアログ
- UI の Tween アニメーション
- UI 表示中のシーンポーズ
- 枠・背景・カーソルはコード生成テクスチャで描画（画像アセット不要）

### Utility

- JSONによる各種設定（アプリケーション / レンダラー / 入力 / パーティクル）
- デバッグ描画・デバッグオーバーレイ・統計表示
- ログ出力、数学・イージング・フラスタム関連ユーティリティ

---

## ToyKit（ゲームテンプレート）

ゲーム開発を素早く始めるためのテンプレートライブラリです。

- **KitCore** — シーン（`IScene`、Environment / World / SpawnCharacters / UI の4フェーズ）、シーン遷移（`GameFlow`）、ステートマシン
- **KitPrefab** — Humanoid / Creature / Projectile / StaticObject などの Actor テンプレートと配置
- **KitBehavior** — `Agent` + `IBehavior` による振る舞いの組み立て（Chase / Flee など）
- **KitSignal** — ゲームイベントを扱うシグナル

---

## Game（サンプルゲーム）

- **OniTaiji** — ToyKit を使ったサンプル（タイトル / ストーリー / フィールド / 雪原シーン）
- **TestRPG** — ToyLib を直接使ったサンプル
- **Minesweeper** — Windows 3.1 時代の立体タイルをモチーフにしたマインスイーパ。左クリックで開く、右クリックで旗、`1`〜`3` で難易度変更、`R` で再スタート。
- **Sand Cascade** — 着地したピースが砂に崩れる落ちものパズル。同じ色で左右の壁をつなぐと消える。[ルールと操作](Game/SandCascade/README.md)

`GameApp` の起動時に表示される一覧でゲームを選びます。 [ゲームの起動方法](#起動するゲーム)

---

# クロスプラットフォーム

ToyLibは、同じゲームコードを

- Windows
- macOS
- Linux

でそのままビルド・実行できる **完全なソース互換** を目標としています。

プラットフォーム固有のコードを書くことなく、各OSでゲームを開発できます。

---

# 使用ライブラリ

- SDL3 / SDL3_image / SDL3_ttf
- OpenGL（glad）
- Vulkan（シェーダーは `glslc` で SPIR-V にビルド時コンパイル）
- Assimp
- OpenAL Soft
- stb_vorbis
- nlohmann/json

---

# ビルド

CMake 3.15 以上と C++20 対応コンパイラが必要です。Vulkan SDK と `glslc`（shaderc）も必要です。

`PrepareRun` ターゲットはゲーム本体のビルドに加えて、シェーダー・アセット・設定ファイルを実行ディレクトリへコピーします。実行時はその出力ディレクトリをカレントディレクトリにしてください。

## Windows

- Visual Studio 2026 / Visual Studio Code
- CMake
- vcpkg（インストール先をユーザー環境変数 `TOYLIBGAME_VCPKG_ROOT` に設定し、Visual Studio またはターミナルを起動し直してください）

```bash
vcpkg install sdl3 sdl3-image sdl3-ttf assimp openal-soft shaderc vulkan --triplet x64-windows
```

```bash
cmake --preset windows
```

```bash
cmake --build --preset windows-debug-run
```

実行ファイルは `build/Debug/GameApp.exe`（Release は `build/Release/`）に出力されます。

## macOS

- Xcode（`ToyLibGame.xcodeproj`）/ Visual Studio Code
- CMake
- Homebrew

```bash
brew install sdl3 sdl3_image sdl3_ttf assimp openal-soft shaderc vulkan-loader molten-vk
```

```bash
cmake -B build && cmake --build build --target PrepareRun
```

## Linux

- Visual Studio Code
- GCC / G++、GDB
- CMake

SDL3 系のシステムパッケージが無い場合は、`ToyLib/External/SDL3` などにソースを置くと自動でソースビルドにフォールバックします（`TOYLIB_LINUX_USE_VENDORED_SDL3`）。

```bash
cmake -B build && cmake --build build --target PrepareRun
```

※ Ubuntu系ディストリビューションで動作確認済みです。

macOS / Linux では実行ファイルは `build/GameApp` に出力されます。VSCode 用の設定は [`.vscode/`](./.vscode/) に含まれています。

---

# 設定ファイル

| ファイル | 内容 |
|---|---|
| `ToyLib/Settings/*.json` | アプリケーション・レンダラー・入力のデフォルト設定 |
| `Game/Settings/System/*.json` | 環境ごとの上書き設定（git 管理外。起動画面の「設定」メニューか [`tools/settings_editor.py`](./tools/settings_editor.py) で編集） |
| `Game/Settings/*.json` | ゲーム固有の設定（パーティクル、キャラクターなど） |

## 起動するゲーム

`GameApp` を起動するとゲーム一覧が表示されます。初回は一覧の先頭が選ばれます。ゲーム名をクリックするか、上下キーで選んで Enter を押すと起動します。ゲームを終了すると一覧に戻り、直前のゲームが選択されます。一覧で Esc を押すかウィンドウを閉じると `GameApp` が終了します。

起動画面を通さずに起動するには、`--game` にフォルダ名（`<ID>`）を指定します。この場合、ゲームを終了すると `GameApp` も終了します。名前が見つからないときは、指定できる名前をログに出して一覧を表示します。

```bash
cd build && ./GameApp --game OniTaiji
```

VS Code や Xcode では、起動設定の引数に `--game OniTaiji` を追加します。

一覧には `Game/<ID>/Entry.h` のあるゲームが並びます。`ListPriority` は数字が小さいほど上に表示され、未指定のゲームは優先度を指定したゲームの後に並びます。同じ優先度ならフォルダ名順です。ゲームを追加するときは、ゲーム本体と `Entry.h` を置き、起動クラスの `Application` と表示名の `DisplayName` を定義してビルドします。

描画バックエンドは、起動画面の左メニュー「設定」→ Application の「レンダラー」で `VK`（Vulkan）か `GL`（OpenGL）を選んで保存します。値は `Game/Settings/System/Application_Settings.json` の `renderer_backend` で、次にゲームを起動すると反映されます。[設定エディター](./tools/settings_editor.py)でも変更でき、VS Code の「実行とデバッグ」からは **Tools: Settings Editor** で開けます。

起動画面左のメニューにある「設定」の Application・Renderer・InputConfig では、それぞれ `Application_Settings.json`・`Renderer_Settings.json`・`InputConfig.json` を編集できます。未保存の変更があるページには `*` が付き、そのままゲームを起動または終了しようとすると、保存するか破棄するかを確認します。保存した内容は、次にゲームを起動すると反映されます。CMake のビルドでは、実行ディレクトリとソースツリーの両方の `Game/Settings/System/` に保存するため、再ビルドしても内容は戻りません。起動画面と設定画面は ToyLib の機能（[`ToyLib/src/Engine/Launcher`](./ToyLib/src/Engine/Launcher)）で、[Dear ImGui](./ToyLib/External/imgui)（MIT License）で描画しています。

CMake の実行ディレクトリに生成された設定を直接編集すれば、次回起動時に反映されます。ソースツリー側のローカル設定を編集した場合は、 `cmake --build build --target CopyRuntimeResources` を実行すると、C++ の再コンパイルなしで次回起動に反映できます。

### 3D 二重振り子

ゲーム一覧で **Double Pendulum** を選ぶと、固定支点からつながった2個のおもりが、重力と慣性で立体的に動きます。水色が基準、橙色が上の棒の初期角度を0.1°変えた比較用の振り子です。それぞれの線は先端のおもりの軌跡で、画面の TIP GAP は先端同士の距離です。

ドラッグで視点回転、ホイールでズーム、Spaceで一時停止、Sでスロー再生、Rで初期位置にリセットします。Tで軌跡、Cで比較表示を切り替えます。

### Langton's Ant

ゲーム一覧で **Langton's Ant** を選ぶと、アリが立体格子を上下左右に進みます。現在のセルの状態に応じて、アリ自身の向きを変え、セルの状態を切り替えて1マス進みます。色付きのセルは訪問の跡、金色の線は直近72歩の経路です。

**2** で XZ 平面モードを始めます。空のセルでは右に曲がってシアンにし、シアンのセルでは左に曲がって空に戻します。高さを変えずに1マスずつ進みます。注視点を中心に81×81マスを描画し、視点を回転したりズームアウトして全体を見渡したりできます。**3** で直前に選んでいた3Dルールに戻ります。切り替えると盤面は初期化されます。

| 現在のセル | Standard | Highway | 変更後の色 |
|---|---|---|---|
| 空 | 右へ旋回 | 右へ旋回 | シアン |
| シアン | 上へ旋回 | 上へ旋回 | 紫 |
| 紫 | 下へ旋回 | 上へ旋回 | ピンク |
| ピンク | 左へ旋回 | 前・右・上の軸を循環 | 空 |

Highwayモードでは46歩目から、27歩ごとに同じ軌跡が繰り返され、X・Y・Zの各方向へ1マスずつ伸びます。

| 操作 | 入力 |
|---|---|
| 一時停止・再開 | Space |
| 1ステップ進めて停止 | N |
| 速度調整（2〜2048ステップ/秒） | ↑ / ↓ |
| 最初からやり直す | R |
| XZ 平面 / 3D 格子に切り替える | 2 / 3 |
| 3D のルールを切り替えて最初からやり直す | H |
| 視点を回転・拡大縮小 | 左ドラッグ / ホイール |
| アリの現在位置に注視点を移す | F |
| 格子ガイドの表示切替 | G |
| 初期視点に戻す | C |

カメラの注視点は固定です。アリが画面外に出たら、Fでその時点の位置を中心にできます。

### Spiral Galaxy

起動時の一覧で **Spiral Galaxy** を選ぶと、1〜10201 の整数を星として描く 3D ビューアが起動します。
ウラムの螺旋を真上から眺め、カメラが傾いたあと、同じ整数の星がアルキメデスの螺旋に移動します。
約15秒の演出のあと、自由に操作できます。

[Spiral Galaxy 操作と実装の解説](./doc/SpiralGalaxy_Manual.md)に、操作キー、映像演出、螺旋の座標計算をまとめています。

---

# ドキュメント

- [API リファレンス](./toylib_api_reference.md)
- [ToyKit ゲームアーキテクチャ概要](./doc/Rules/ToyKit_Game_Architecture_Overview.md)
- [ToyKit Prefab マニュアル](./doc/Rules/ToyKit_Prefab_Manual.md)
- [KitPrefab / KitSignal リファレンス](./doc/Rules/ToyKit_KitPrefab_KitSignal_Reference.md)
- [Actor ライフサイクルのルール](./doc/Rules/ToyKit_Actor_Lifecycle_Rules.md)
- [ToyKit 設計ガイドライン](./doc/Rules/ToyKit_Design_Guidelines_Revise.md)
- [UI 利用ガイド](./doc/Rules/ToyLib_UI_Guide.md)
- [ポストエフェクト利用ガイド](./doc/Rules/ToyLib_PostEffect_Guide.md)

---

# 学習対象

ToyLibは以下のような方を対象としています。

- Modern C++を学びたい
- ゲームプログラミングを学びたい
- ゲームエンジンの内部構造を理解したい
- OpenGLやVulkanを使った描画技術を学びたい
- 自分でゲームエンジンを拡張しながら開発したい

---

## 📦 About this Repository

This repository hosts the **ToyLib core library** and the **ToyKit** game template, together with sample games
used for development, validation, and experimentation.

---

## 📚 License

This project is licensed under the [MIT License](./LICENSE).

You are free to use ToyLib in:
- personal projects
- educational use
- commercial products

---

## ⚠ Trademark Notice

The name **"ToyLib"** and its logo are unregistered trademarks of **Daisuke Nishimori**.
They may not be used to represent other projects without explicit permission.

---

## 🤝 Contact & Feedback

Questions, ideas, and suggestions are welcome.
Please open an issue on the
[GitHub Issues page](https://github.com/ToyLib/ToyLibGame/issues).
