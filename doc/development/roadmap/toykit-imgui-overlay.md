# ImGui を ToyKit に移す計画

計画段階。基点は `main` の `7f401cb8`、作業ブランチは `codex/toykit-imgui-overlay`。以下の型名は設計案で、現在の API は [開発機能リファレンス](../../reference/toylib/12-engine-developer.md) を参照。

## 完了条件

- ToyLib と ToyGen の単体利用では ImGui のヘッダー、実装、リンクが不要になる。ToyLib から ToyKit への依存を作らない。
- 既存の GameApp はゲーム画面への重ね描きと別ウィンドウ表示の両方を維持する。別ウィンドウの初期化に失敗した場合も画面内で編集できる。
- ランチャー、設定、各 Designer、ゲームの直接起動、ランチャーへの復帰を維持する。ゲームの C++ コードに ImGui の初期化を追加しない。
- F3 は開発者モード、F9 と F10 はさらに Studio 管理中のゲームに限定する。F9 は Scene Selector、環境編集は F10 → Environment。F12 の音量調整は現在どおり開発者モードに依存させない。

今回の対象は依存関係の整理。StudioApp の新設、任意の描画パスへの挿入、複数オーバーレイの管理は含めない。

## 依存関係と所有権

| 所属 | 担当 |
|---|---|
| ToyLib | Application と SDL イベントループ、入力、ゲーム UI、DebugStats、DebugDraw、GL/Vulkan のフレーム管理、任意の追加描画呼び出し |
| ToyKit | アプリに取り付ける UI 実装、ImGuiSystem、DebugMonitor、EditorUI、IME、音量パネル、ランチャーと設定画面、ImGui 用 GL/Vulkan/SDL バックエンド |
| Studio | 各 Designer の画面と編集ロジック。既存の ImGui 呼び出しは ToyKit 側の UI 用ターゲットを通じてビルドする |
| GameApp | アプリ生成時に ToyKit の UI を取り付ける。ToyGen 製ゲームも GameApp 経由なら同じ機能を使える |

「ToyKit に閉じ込める」範囲は ImGui の配布、ビルド、初期化、描画、終了処理とする。Studio の画面を描くコードまで ToyKit に移す必要はない。ToyLib 単体のアプリは UI 実装なしでも起動でき、その場合に F3 と F12 のパネルは提供しない。

## 追加描画の契約

[IRenderer::Draw](../../../ToyLib/src/Render/IRenderer_DrawPass.cpp) の現在の `gui->Submit()` を、任意の `IRenderOverlay` への同期呼び出しに置き換える。Renderer はフレーム中だけ参照を借り、所有・保存しない。パネルの登録順や ImGui コンテキストの選択は ToyKit が管理する。

```cpp
// ToyLib 側の概略。描画コンテキストはこの呼び出し中だけ有効。
struct IRenderOverlay {
    virtual ~IRenderOverlay() = default;
    virtual void Render(const OverlayContext& context) = 0;
};

// IRenderer::Draw(IRenderOverlay* overlay = nullptr) の末尾
DrawUIPass();
DrawFadePass();
if (overlay) SubmitOverlay(*overlay);
EndFrame();
```

1. [Application::RunLoop](../../../ToyLib/src/Engine/Core/Application.cpp) でゲーム更新後、ゲーム描画開始前に UI を構築する。カメラや環境の編集を同じフレームに反映し、描画時間の計測範囲も保つ。
2. 別ウィンドウは既存の SDL Renderer と専用コンテキストで描画する。画面内のマーカーや F12 は別ウィンドウと併用できるため、両経路を排他的にしない。
3. メイン画面の最終パスでだけ、フェードの後、Present の前に最大 1 回追加描画する。オフスクリーン、キャプチャ、フレーム開始失敗、デバイス喪失時には発行しない。空の描画データは ToyKit 側で省く。
4. 初期化・フレーム準備・終了は ToyKit が担当する。最後のパネルを閉じたら GPU の利用完了を待ってバックエンドを解放する。アプリ終了時はゲーム側のパネル解除、UI の終了、Renderer と SDL の破棄の順を守る。初期化途中の失敗でも二重解放しない。

### バックエンドの境界

| 項目 | OpenGL | Vulkan |
|---|---|---|
| 初期化 | 現在の GL コンテキストで既存の GLSL 設定を使用 | Instance、物理・論理デバイス、描画キューとファミリ、画像数、同時実行フレーム数、画面用レンダーパスを参照 |
| フレーム中 | ゲーム画面のコンテキストで描画し、変更した GL 状態を復元 | 有効な画面用パス内で現在のコマンドバッファに記録。Submit、Present、同期は Renderer が担当 |
| リサイズ | DPI、論理座標、描画先サイズを更新 | 再構築成功後に世代を更新。次の描画で世代差を検出し、必要なパイプラインや画像数依存リソースを再作成 |

初期化用の情報とフレーム限定の情報を分ける。固有の型は各バックエンドのヘッダーに限定し、共通の `IRenderer.h` に Vulkan や ImGui のヘッダーを持ち込まない。GPU ハンドルの所有権は移さない。現在の [Vulkan 描画](../../../ToyLib/src/Render/VK/VKRenderer_ImGui.cpp) のガードと [再構築処理](../../../ToyLib/src/Render/VK/VKRenderer_Frame.cpp) の待機順を引き継ぐ。描画先の世代管理で `mImGuiPipelineDirty` を置き換え、エディタの編集中データは維持する。

## 実装順と各段階の確認

各段階をビルド可能な単位にする。移行中は旧実装と新実装から同じフレームを二重に描画しない。

### 1. 現状の記録と描画境界の導入

- [ImGuiSystem::Render / Submit](../../../ToyLib/src/Engine/Developer/ImGuiSystem.cpp) の呼び出し順、画面キャプチャ、入力、フルスクリーン切替を移行前に記録する。
- 既存の ImGuiSystem を一時的に追加描画の実装として接続する。まず `IRenderer::Draw` が ImGuiSystem を直接受け取る依存を切る。
- ToyLibTests に描画順を記録するテスト用実装を追加する。未登録時、通常時、キャプチャ併用時、BeginFrame 失敗時の回数と順序を確認する。

### 2. Application から UI の所有と処理を分離

- ToyLib に任意のアプリ拡張インターフェースを設ける。Application が 1 個を所有し、未設定なら通常のゲームループだけを実行する。SDL 初期化前の IME 設定、フォント設定、InitGame 前のパネル登録準備、イベント処理、入力、更新、描画準備、終了の順を保つ。
- [ランチャー](../../../ToyLib/src/Engine/Launcher/Launcher.cpp) の共通生成処理で、アプリ生成後かつ `Initialize()` 前に接続する。`--game` 直接指定も同じ経路を使う。ランチャーを通らない GameApplication、テスト、サンプル用には ToyKit 側の明示的な接続手段を用意し、二重登録を防ぐ。
- ToyKit 側のアクセサーに `GetImGuiSystem()` と `GetDebugMonitor()` の利用箇所を移す。拡張なしのテストやアプリでも null 参照を起こさない。F3 無効時も Designer と F12 に必要な UI は使えるようにする。
- 別ウィンドウにフォーカスがある間のゲーム入力抑止、F3・F9・F10 の通過、IME とマウス座標の補正、閉じた直後の入力復帰を確認する。

### 3. 描画実装とビルド依存を ToyKit に移す

- GL と Vulkan のネイティブ情報を渡す境界を実装する。両方の ImGui バックエンドを移してから `InitImGui`、`BeginImGuiFrame`、`DrawImGui`、`ShutdownImGui` を Renderer から削除する。
- ImGuiSystem、DebugMonitor、EditorUI、ImeOverlay、ランチャー UI と設定画面を ToyKit 側へ移す。ランチャー自身はゲーム起動前に SDL を使うため、ゲームの UI とコンテキストを共有しない。
- ImGui 本体とライセンスを `ToyKit/External/imgui` に移す。[CMakeLists.txt](../../../CMakeLists.txt) で ToyKit 側の専用ターゲットに一度だけコンパイルし、ToyKit と StudioTools に必要な範囲でリンクする。ToyLib の公開 include、PCH、集約ヘッダーから ImGui を外す。
- [ゲーム登録テンプレート](../../../cmake/GameFactories.h.in)、[起動コード](../../../Game/RegisterGame.cpp)、[各ターゲット](../../../cmake/ProjectTargets.cmake)、macOS の MacWindow.mm、Xcode の検索パスも更新する。GeneratedProjects に ToyKit の include パスを追加しない。
- 新規ビルドディレクトリで ToyLib、ToyGen とその利用例を個別にビルド・リンクし、コンパイルコマンドとリンク結果に ImGui が含まれないことを確認する。静的ライブラリの生成だけで判定しない。

### 4. 回帰確認とドキュメント移行

| 確認項目 | 合格条件 |
|---|---|
| OpenGL / Vulkan × 画面内 / 別ウィンドウ | 4 通りで表示、操作、サイズ変更、最小化復帰、終了ができる。別ウィンドウ作成失敗時は画面内に戻る |
| F3 / F9 / F10 / F12 | 各キーの利用条件、ポーズ、パネル開閉、音量操作が移行前と一致。F9 で Environment は開かない |
| Studio 管理の有無 | 未導入ゲームでは F9・F10 が無効。Studio Config での導入、管理後の編集が可能 |
| ゲーム描画 | フェード中もパネルが見える。キャプチャにパネルが混入せず、カメラ編集が 1 フレーム遅れない |
| ランチャーと各 Designer | 全ツールの起動・終了、直接起動、ゲームへの切替、設定保存、日本語入力、DPI 変更が正常 |
| Vulkan の寿命 | 連続リサイズ、パネルの開閉、ゲーム再起動で検証レイヤーのエラーや破棄済みオブジェクト参照がない |

ToyLibTests、ToyKitTests、StudioTests、GameTests と既存のスモークテストを実行し、未検証の環境は明記する。開発機能、音量調整、パネル登録のコード例、構成図、移動したファイルへのリンクを更新する。公開 API の移行先と、単体利用時の機能差も記載する。
