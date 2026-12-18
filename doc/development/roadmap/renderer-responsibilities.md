# Renderer の責務分離計画

起点は main の `b87f6b8d`。作業ブランチは `codex/renderer-responsibilities`。計画段階。各 Phase を単独でビルド・検証可能にし、個別にコミットする。

## 分離の基準

[IRenderer::Draw](../../../ToyLib/src/Render/IRenderer_DrawPass.cpp) は GL・VK 共通の描画順を決めている。FrameQueueBuilder、SceneCaptureScope、BucketTraversal も既に共通化されている。一方、VKRenderer は実装ファイルが分かれていても、デバイスの作成、画面の再構築、フレーム同期、描画用の状態を同じクラスが所有する。

今回は Vulkan の初期化、画面再作成、毎フレームの送信という寿命の異なる三つの処理を分ける。各ハンドルについて生成、利用、失敗時の後始末、破棄の担当を追えることを完了条件にする。行数や FPS は採用基準にしない。

| 担当（新設名は仮） | 所有する状態と操作 | 境界 |
| --- | --- | --- |
| IRenderer | 共通の描画順、キュー構築、カメラの一時切り替え、描画統計 | Vulkan 型を追加しない |
| VKRenderer | 各担当の初期化と終了の順序、描画先の選択、各パスの記録、既存 API | 再構築の依存関係を調整する |
| VKDeviceContext | Instance、Debug Messenger、Surface、物理・論理デバイス、キューとファミリー、デバイス単位の回収キュー | SDL ウィンドウは借用。描画パスや画面サイズを知らない |
| VKSwapchain | Swapchain、画像とビュー、深度資源、形式・寸法、画像別の提示用セマフォ | 画像別に保持するフェンスは借用。Pipeline と Shadow は生成しない |
| VKFrameContext | コマンドプール、フレームスロット、フェンス、取得用セマフォ、送信番号、カウンター、フレーム中のジオメトリ参照 | フレーム開始・送信・完了を管理。描画内容は決めない |

VKRenderer が各担当を合成する。新しいクラスには必要な引数と借用参照を渡し、VKRenderer への逆参照やグローバルな取得経路を増やさない。所有ハンドルのコピーを禁止し、旧メンバーとの二重管理を避ける。

## 維持する動作

- Capture → Shadow → Background → Sky → World → OverlayScreen → PostEffect → UI → Fade → 外部 Overlay → EndFrame の順序と各段の実行条件を維持する。BeginFrame 失敗時のキャプチャ要求の破棄も維持する。
- [GPU 寿命管理](gpu-resource-lifetime.md)の送信番号、デバイスごとの弱参照、記録中止と終了時の回収を継承する。通常フレームに全体待機を追加しない。
- ゲーム・ToyGen・ToyKit の呼び出し、GL の描画経路、TOY_ENABLE_OPENGL の既定値、Vulkan 1.4 の機能要件、シェーダーと Push Descriptors を維持する。
- Render Graph 化、Material・Shader の再設計、別バックエンドの追加は別計画とする。既存の VKPipelineLibrary、VKComputeQueue、VKDeviceRetirement を再利用する。

## Phase 0　依存関係と比較基準

1. VKRenderer の公開メソッドを実際の呼び出し元ごとに整理する。ImGuiRenderer の GetOverlayDevice・GetOverlayFrame・WaitIdle、ComputeProgram・PointCompute・Particle、RenderBackendState、RenderResourceFactory を重点的に追う。
2. 初期化、通常描画、再作成、途中失敗、終了の順序と、所有・借用の一覧を記録する。フレーム番号と取得画像番号は別に扱う。
3. 前回の Field 3 枚と First Light 7 枚、描画回数、寿命管理の終了ログを再確認する。RenderTests と OverlaySmoke を調べ、足りない状態遷移のテストを先に追加する。

完了条件は、移行前後を同じ入力で比較でき、各ハンドルの最終利用者と破棄担当が判明していること。

## Phase 1　デバイスの初期化と終了

VKRenderer_Swapchain.cpp の CreateInstance から CreateDeviceAndQueues までと、VKRenderer_Lifecycle.cpp の対応する終了処理を VKDeviceContext へ移す。機能・拡張・キュー選択は既存の判定を使う。デバイス確立後に回収キューを公開し、コマンドプールは作成後に登録する。RenderBackendState への公開・解除の担当は一つにする。

終了時は GPU 待機、参照元と子リソースの解放、残りの回収、公開ハンドルの無効化、デバイス・Surface・Instance の破棄の順序を守る。初期化失敗時は作成済みの範囲だけを片付ける。

完了条件は初期化と終了を繰り返しても古いデバイスを参照せず、途中失敗後の再終了が安全で、既存の Compute と ImGui が動くこと。

## Phase 2　画面と再作成

VKRenderer_Swapchain.cpp の残りと VKRenderer_Frame.cpp の CleanupSwapchain から画面依存資源を移す。画像別配列は実際の画像数で作り直す。サイズ 0、リサイズ、VSync 切り替え、OUT_OF_DATE と SUBOPTIMAL の扱いを確認する。

VKRenderer が待機と回収、画面・深度の再作成、通常 Pipeline、Shadow 資源、Shadow Pipeline の順序を調整する。全工程が成功した時だけ ImGui に公開する世代番号を更新する。途中失敗時に古いビューや未完成の描画先を公開しない。

完了条件は連続リサイズ、最小化・復帰、VSync 切り替え、2 段 PostEffect、外部 Overlay の再作成で世代と描画先が一致すること。

## Phase 3　フレーム同期と送信

FrameSync とコマンドプールを VKFrameContext に移す。フェンス待機、画像取得、記録開始、送信、提示の結果を区別する。VKRenderer は取得したコマンドバッファに Compute、バリア、描画を記録する。画像フェンスの参照をフェンス再利用前に解除し、提示用セマフォは画像単位で選ぶ。

送信成功時にだけ番号を確定し、提示失敗でも取り消さない。取得失敗とタイムアウトは新しい完了として扱わない。フェンスのリセットは送信直前に行う。一時コマンドは VKUtil の独立した同期を維持する。

完了条件は 1〜3 スロットの模擬テスト、同一フェンスの再待機、取得画像順の入れ替わり、送信失敗後の停止、連続 Reset と読み戻しで早期解放や二重回収がないこと。

## Phase 4　外部との境界と回帰確認

- GetOverlayDevice は有効な画面の情報、GetOverlayFrame は描画中だけ有効な借用情報を返す。Capture 中、無効な画面、デバイス喪失時の既存条件を検証する。Compute 利用者に新しい内部クラスを直接公開しない。
- 移行用の重複状態や委譲だけの内部関数を削除する。所有者の逆参照、公開 API の意図しない変更、GL 無効時の依存、CMake と Xcode のソース収録漏れを確認する。
- CMake Debug の両対応版・VK 専用版で CTest、両対応版の GL・VK と専用版の VK で OverlaySmoke、PointComputeSmoke、FirstLightSmoke を実行する。Xcode Debug も両構成をビルドする。
- 同一環境の Release で基準画像 10 枚と描画回数を比較する。同期検証エラーなし、正常終了時の登録数と回収数が一致、保留ゼロを確認する。実機確認と模擬テスト、未検証の OS・GPU を区別して記録する。

各 Phase で関連するテストを実行する。画像差や同期エラーが出た場合は、その段階で原因を切り分ける。次の候補は Shadow、SceneCapture、PostEffect のパスごとの資源管理とする。

## 実施記録

### Phase 0

- ImGuiRenderer は GetOverlayDevice、GetOverlayFrame、WaitIdle を通じてデバイスとフレームを借用する。ComputeProgram、PointCompute、VKParticleBackend は GetVKDevice、GetVKPhysicalDevice、ComputeQueue、RetireComputeResources を利用する。RenderResourceFactory はバックエンドを選び、Texture・頂点バッファ・描画先は RenderBackendState から生成元のハンドルと回収キューの弱参照を得る。
- 初期化順はデバイス → 画面と深度 → コマンドと同期 → 共通ジオメトリ → Pipeline → 定数・影。再作成時には画面と深度、通常 Pipeline、影資源、影 Pipeline を更新する。終了時は待機後に描画側の参照を外し、子資源を破棄してからデバイスを閉じる。上表を各ハンドルの所有権の基準とする。
- M4 Pro / KosmicKrisp で移行前の Field 3 枚、First Light 7 枚が保存済み基準と一致。Field の描画回数は 441・443・279、RTT は各 14。OverlaySmoke に連続リサイズ後の VSync 切り替えと復元、世代更新とデバイス同一性の確認を追加した。
