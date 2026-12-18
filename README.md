<p align="center">
  <img src="./toylib_logo.png" alt="ToyLib logo" width="300"/>
</p>

# ToyLib Studio

<p align="center">
  <a href="./LICENSE">
    <img src="https://img.shields.io/badge/License-MIT-blue.svg" alt="License: MIT">
  </a>
  <a href="https://github.com/ToyLib/ToyLibStudio/issues">
    <img src="https://img.shields.io/github/issues/ToyLib/ToyLibStudio" alt="Issues">
  </a>
  <a href="https://github.com/ToyLib/ToyLibStudio/stargazers">
    <img src="https://img.shields.io/github/stars/ToyLib/ToyLibStudio?style=social" alt="Stars">
  </a>
</p>

ToyLib Studio は、軽量ゲームエンジン ToyLib を基盤に、C++20 でゲームプログラミングを学びながら作品を作れる開発環境です。

「ゲームプログラマのオモチャ」をコンセプトに、描画や入力、シーン管理の仕組みをソースコードで追い、自分で拡張しながらゲームを作れます。

## 目的から始める

[ドキュメント総合目次](doc/README.md) から制作手順、個別作品の解説、開発資料を探せます。

| やりたいこと | ガイド | 最初の確認 |
|---|---|---|
| 開発環境を作る | [環境構築](doc/setup/README.md) · [Windows](doc/setup/README.md#windows) · [macOS](doc/setup/README.md#macos) · [Linux](doc/setup/README.md#linux) | 依存ライブラリを入れ、`PrepareRun` をビルドしてゲーム一覧を開く |
| ToyKit でゲームを作る | [ゲーム制作ガイド](doc/toykit/README.md) | 合図に合わせてキーを押すゲームを作り、成功・失敗・再挑戦を試す |
| ToyGen で作品を生成する | [AI への依頼例と最小コード](doc/toygen/README.md) | 球体とカメラを生成し、タイミングを合わせて遊ぶゲームに発展させる |

初めての方は環境構築を済ませてから、作りたい作品に合わせて ToyKit または ToyGen のガイドに進んでください。

## ライブラリ構成

<p align="center">
  <img src="./doc/library-architecture.svg" alt="ToyKit はゲーム開発を、ToyGen は AI コーディングを支援し、どちらも ToyLib を共通基盤として使います。" width="720"/>
</p>

[ToyLib](ToyLib) が描画・入力・物理・音声・UI を提供します。[ToyKit](ToyKit) はシーン遷移やキャラクターの振る舞いを組み立てるためのライブラリです。[ToyGen](ToyGen) は AI コーディングでゲームやシミュレーションを生成するためのライブラリです。

## 起動するゲーム

自作ゲームを起動画面に登録するには、`Game/<ID>/Entry.h` を作り、`game_entry::<ID>` 名前空間に起動クラスを指す `Application` と表示名の `DisplayName` を定義し、「次回のビルド」で選択してビルドします。フォルダ名の `<ID>` には C++ の識別子を使います。`GameApp --game <ID>` で登録したゲームを直接起動できます。ゲームごとの[仮想解像度](doc/reference/toylib/01-engine-core.md#ゲームごとの仮想解像度)も `Entry.h` で指定できます。

登録後は [環境構築](doc/setup/README.md) と同じ手順で `PrepareRun` を再ビルドし、実行ファイルのあるディレクトリで起動します。制作ガイドの例では、`--game SignalTap` または `--game SphereDemo` を指定します。

### 描画 API を選ぶ

ゲーム名の右の **GL**（OpenGL）または **VK**（Vulkan）で、今回だけ描画 API を指定して起動できます。タイトルをクリックするか Enter を押すと、設定の `renderer_backend` を使います。`--game <ID>` で直接起動するときも同じです。ボタンによる選択は設定ファイルに保存されません。

Vulkan 専用作品は **VK** だけを表示し、通常起動・直接起動ともに Vulkan を使います。[Entry.h の指定方法](doc/reference/toylib/01-engine-core.md#ゲームごとの描画-api)を参照してください。

### 次回のビルド対象を選ぶ

「次回のビルド」は作業ディレクトリから見て `Game/*/Entry.h` または `Sandbox/*/Entry.h` が1件以上ある場合だけ表示されます。リポジトリ直下で `./build/GameApp` を起動すると表示され、`build/` 内で `./GameApp` を起動すると非表示になります。ゲームを選ぶと、ソース側の `Game/ActiveGames.txt` にフォルダ名が1行ずつ自動保存されます。ランチャーを終了し、IDE または `cmake --build build --target PrepareRun` でビルドしてください。起動中のゲーム一覧は変わりません。ToyLib Studio のツールは常に使えます。

- 初回は全作品が未選択です。ゲーム一覧の「ビルド対象を選択」から追加できます。新作も初期状態は未選択です。「全選択」は現在の全作品を保存します。
- 「全解除」は空ファイルを保存し、ツールだけを残します。ファイルを削除しても全作品が未選択になります。設定は Git 管理外で、同じソースを使うビルド間で共有されます。
- CMake は選択したゲームだけをコンパイル・リンクし、各作品の `Assets` と `Studio` をコピーします。以前コピーしたファイルは削除しません。ソースのルートを作業ディレクトリにしてください。
- 付属の `ToyLibStudio.xcodeproj` では共有 Scheme の `ToyLibStudio` を選んで ⌘R でビルドします。Build の Pre-action が毎回 `Game/ActiveGames.txt` から `cmake/ActiveGames.xcconfig` を生成し、未選択作品の C++ ソースをコンパイル・リンク対象から外します。生成ファイルは Git 管理外です。コマンドラインでも `xcodebuild -project ToyLibStudio.xcodeproj -scheme ToyLibStudio -configuration Debug build` のように Scheme を指定してください。

### Sandbox で試作する

`Sandbox/` はローカルの試作用です。Git で共有するのは `Sandbox/.gitignore` だけです。試作は Git にバックアップされません。

1. ToyGen なら `Sandbox/MyTrial/Entry.h` を作ります。ToyKit の雛形を使う場合は、リポジトリ直下で `cmake -DID=MyTrial -DSANDBOX=ON -P cmake/NewGame.cmake` を実行します。
2. ランチャーの「次回のビルド」でオレンジ色の Sandbox 表示がある作品を選び、再ビルドします。選択は `Game/ActiveGames.txt` に共通の ID で保存されます。
3. Git で共有したくなったら、作品フォルダごと `Game/MyTrial/` に移動して再ビルドします。選択状態は維持されます。`Game/`、`Sandbox/`、`tools/Studio/` を通して ID は一意にしてください。

ランチャーは `Entry.h` の場所を基に、ゲーム初期化前に作品の `Assets/` と `Studio/` をマウントします。例えば `Sandbox/MyTrial/Assets/pin.wav` は `GetAssetManager()->GetSoundEffect(toy::Mount::Assets, "pin.wav")` で読み込みます。作品内のコードで `Sandbox/MyTrial/` や `Game/MyTrial/` を直接指定すると、移動したときに参照が切れます。Studio Config と各 Designer からも試作を開けます。

### 作品専用の Compute Shader をビルドする

`Game/<ID>/Shaders/VK/` または `Sandbox/<ID>/Shaders/VK/` に `.comp` を置きます。CMake と Xcode は「次回のビルド」で選択した作品について、サブフォルダも含めて `glslc` でコンパイルします。作品内の `Shaders/VK/` をインクルードの検索先に使えます。

例えば `Sandbox/MyTrial/Shaders/VK/sim/Move.comp` は実行ファイルの隣の `ProjectShaders/MyTrial/sim/Move.comp.spv` に出力されます。配布時には `ProjectShaders/` も同梱してください。ここは生成物専用で、選択を外した作品、削除したソース、コンパイルに失敗したソースの古いバイナリはビルド時に削除されます。

ToyGen からは [ComputeShaderPath](doc/reference/toygen/README.md#作品専用の-compute-shader) で参照できます。

## 参考情報

| 調べたいこと | リファレンス |
|---|---|
| ToyLib のエンジン機能（`toy::`） | [API 目次](doc/reference/toylib/README.md) · [公開 API 一覧](doc/reference/toylib/README.md#公開-api-一覧) · [シェーダー一覧](doc/reference/toylib/06-render.md#シェーダー一覧) |
| ToyKit のシーン・Prefab・Behavior・Signal（`toy::kit::`） | [ToyKit API](doc/reference/toykit/README.md) |
| ToyGen の形状・カメラ・ライト（`toygen::`） | [ToyGen 公開 API](doc/reference/toygen/README.md) |

3D ワールドは左手座標系・Y-up で、Actor の前方はローカルの `+Z` です。 [座標系と変換](doc/reference/toylib/13-utils.md#座標系と変換)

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
[GitHub Issues page](https://github.com/ToyLib/ToyLibStudio/issues).
