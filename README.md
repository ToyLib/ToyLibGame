<p align="center">
  <img src="./toylib_logo.png" alt="ToyLib logo" width="300"/>
</p>

# ToyLib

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

ToyLib は、C++20 でゲームプログラミングを学ぶための軽量ゲームエンジンです。「ゲームプログラマのオモチャ」をコンセプトに、描画や入力、シーン管理の仕組みをソースコードで追い、自分で拡張しながらゲームを作れるように設計しています。

## ライブラリ構成

<p align="center">
  <img src="./doc/library-architecture.svg" alt="ToyKit はゲーム開発を、ToyGen は AI コーディングを支援し、どちらも ToyLib を共通基盤として使います。" width="720"/>
</p>

| ライブラリ | 役割 | ドキュメント |
|---|---|---|
| [ToyLib](./ToyLib) | Actor / Component を土台に、OpenGL・Vulkan 描画、入力、衝突判定、3D 音響、UI を提供するエンジン本体です。名前空間は `toy::` です。 | [公開 API 一覧](./doc/api/README.md#公開-api-一覧) · [API リファレンス](./doc/api/README.md) |
| [ToyKit](./ToyKit) | ToyLib を使うゲームの構成を組み立てるためのライブラリです。シーン遷移、Prefab、Behavior、Signal を提供します。名前空間は `toy::kit::` です。 | [API リファレンス](./doc/api/toykit/README.md) · [アーキテクチャ概要](./doc/Rules/ToyKit_Game_Architecture_Overview.md) |
| [ToyGen](./ToyGen) | ToyLib を基盤に、AI コーディングでゲームやシミュレーションを組み立てるための C++20 ライブラリです。`ToyGen/ToyGen.h` から、形状、カメラ、ライトなどを追加する API を利用できます。名前空間は `toygen::` です。 | [使い方](./ToyGen/README.md) · [公開 API](./ToyGen/docs/SPEC.md) |

3D ワールドは左手座標系・Y-up で、Actor の前方はローカルの `+Z` です。 [座標系と変換](./doc/api/13-utils.md#座標系と変換)

## ビルド

C++20 対応コンパイラと CMake を使います。依存ライブラリのインストールからビルド・起動までの手順は、利用する OS の環境構築ガイドを参照してください。

- [Windows](./doc/Setup.md#windows)
- [macOS](./doc/Setup.md#macos)
- [Linux](./doc/Setup.md#linux)

## 起動するゲーム

自作ゲームを起動画面に登録するには、`Game/<ID>/Entry.h` を作り、`game_entry::<ID>` 名前空間に起動クラスを指す `Application` と表示名の `DisplayName` を定義してビルドします。フォルダ名の `<ID>` には C++ の識別子を使います。`GameApp --game <ID>` で登録したゲームを直接起動できます。

## 設定

既定値は [`ToyLib/Settings/`](./ToyLib/Settings) にあります。環境ごとの上書きは起動画面の「設定」または実行ディレクトリの `Game/Settings/System/` から変更できます。描画バックエンドは `Application_Settings.json` の `renderer_backend` に `GL`（OpenGL）または `VK`（Vulkan）を指定します。

## ドキュメント

- [ToyLib シェーダー一覧](./doc/api/06-render.md#シェーダー一覧)
- [ToyLib UI 利用ガイド](./doc/Rules/ToyLib_UI_Guide.md)
- [ToyLib ポストエフェクト利用ガイド](./doc/Rules/ToyLib_PostEffect_Guide.md)
- [ToyKit Prefab マニュアル](./doc/Rules/ToyKit_Prefab_Manual.md)
- [ToyKit Actor ライフサイクル](./doc/Rules/ToyKit_Actor_Lifecycle_Rules.md)
- [ToyKit 設計ガイドライン](./doc/Rules/ToyKit_Design_Guidelines_Revise.md)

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
