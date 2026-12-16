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

自作ゲームを起動画面に登録するには、`Game/<ID>/Entry.h` を作り、`game_entry::<ID>` 名前空間に起動クラスを指す `Application` と表示名の `DisplayName` を定義してビルドします。フォルダ名の `<ID>` には C++ の識別子を使います。`GameApp --game <ID>` で登録したゲームを直接起動できます。ゲームごとの[仮想解像度](doc/reference/toylib/01-engine-core.md#ゲームごとの仮想解像度)も `Entry.h` で指定できます。

登録後は [環境構築](doc/setup/README.md) と同じ手順で `PrepareRun` を再ビルドし、実行ファイルのあるディレクトリで起動します。制作ガイドの例では、`--game SignalTap` または `--game SphereDemo` を指定します。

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
