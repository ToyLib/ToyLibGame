# Shadow・SceneCapture・PostEffect のリソース管理分離

起点は main の `3e6f4202`。作業ブランチは `codex/render-pass-resources`。[Renderer の責務分離](renderer-responsibilities.md)に続く実装計画。計画書を先にコミットし、各 Phase は単独でビルド・検証できる単位でコミットする。

## 目的と境界

パス固有の資源について、生成、再利用の条件、部分失敗の後始末、破棄を一つのクラスで追えるようにする。クラス名は仮称。

| 担当 | 所有するもの | 借用・連携 |
| --- | --- | --- |
| VKSceneCaptureResources | 8 枠のフレーム別 Uniform、次の枠と使用中の枠 | set 0 のレイアウト、共通 Pool、フレーム番号。出力先はリクエスト側が保持 |
| VKShadowResources | 2 カスケードの深度画像・メモリ・ビュー・レイアウト状態、Sampler、Uniform、フレーム別 set 3、深度形式・範囲 | 共通 Pool、Pipeline の set 0・3 レイアウト、初期遷移用コマンド |
| VKPostEffectResources | SceneRT、2 段用の中間 RT、再利用判定に必要な形式・寸法 | 画面情報、VKPipelineLibrary の PostEffect と PostEffectMid |
| VKRenderer | 各担当を呼ぶ順序、パスの記録、描画中のカスケードと描画先の選択 | 既存の VKDeviceContext、VKSwapchain、VKFrameContext を使う |
| IRenderer | 描画順、Capture キューとカメラ復元、影・ポスト設定 | ゲーム側の API を維持する |

- 各クラスはコピー禁止。デバイス、Pool、レイアウト、フレーム番号は必要な範囲で借りる。VKRenderer への逆参照、新しいグローバル取得経路、パスごとの Pool は追加しない。
- Descriptor Set は確保元の Pool が有効な間に返却する。Pipeline とそのレイアウトの所有者は VKPipelineLibrary に統一する。再構築をまたいで古い Pipeline ポインタを保持しない。
- [GPU リソースの寿命管理](gpu-resource-lifetime.md)を継承する。通常フレームに全体待機を増やさない。描画順、シェーダー、Push Descriptors、GL の描画動作を維持する。性能調査、Render Graph 化、汎用 Pass 基底の導入は範囲外。

## Phase 0　依存関係と比較基準

- VKRenderer の Lifecycle、Frame、Pipelines、Draw と各パスを追い、初期化、画面再作成、失敗、終了時の順序を記録する。特に Pipeline 再作成時の借用レイアウトと既存 Set の互換性を確認する。
- Field 3 枚と First Light 7 枚の Release 基準、Field の描画回数 441・443・279、各 RTT 14 を再確認。既存テストが通る状態で、複数 Capture、影の切替、2 段ポスト中の連続リサイズの観測点を用意する。
- 完了条件は各資源の最後の利用者と破棄担当が明確で、後続フェーズを同じ入力で比較できること。

## Phase 1　SceneCapture

[SceneCapture](../../../ToyLib/src/Render/VK/VKRenderer_SceneCapture.cpp) の枠管理から始める。画面依存の画像を所有しないため、フレーム単位の借用を先に検証できる。

- Uniform の一括作成・途中失敗時の解放、フレーム開始時の枠リセット、枠確保、Upload、描画用 Set の取得を移す。枠番号とフレーム番号を別に扱う。
- 使用中の枠はスコープ終了時に解除し、同一フレームの使用済み枠は再利用しない。カメラ・キューの復元は SceneCaptureScope に残す。UBO の値の組み立てと DrawToRenderTarget は描画側に残す。
- 完了条件は 0・1・8・9 件で 9 件目だけを警告してスキップし、次フレームで再び 8 件使えること。無効な出力先や途中終了後も通常描画の Set とカメラが復元され、Field の鏡面と水面が一致すること。

## Phase 2　Shadow

[Shadow](../../../ToyLib/src/Render/VK/VKRenderer_Shadow.cpp) の深度資源、Uniform、サンプリング用 Set と画像遷移をまとめる。

- 深度形式決定、画像・ビュー・Sampler、Uniform、初期レイアウト遷移、set 3 の準備を一連の処理にする。失敗時は作成済みの範囲だけ解放し、二度目の破棄も安全にする。
- ライト行列、カスケード選択、描画記録、影 Pipeline の構築は Renderer 側に残す。深度形式確定後に影 Pipeline を構築する。再作成時の依存順を初期化と照合し、重複する Set 作成経路と未使用の Pool 記録を整理する。
- 完了条件は初回の影 OFF、ON → OFF → ON、両カスケード、スキン付きメッシュ、リサイズと VSync 変更後に古いビューや Set を使わず、書き込みとサンプリングの同期エラーがないこと。

## Phase 3　PostEffect

[PostEffect](../../../ToyLib/src/Render/VK/VKRenderer_PostEffect.cpp) と BeginFrame に分散した描画先の準備をまとめる。

- IRenderer の mSceneRT・mPostMidRT の参照元を再確認し、GL 側は GLRenderer に同じ保持方法で移し、VK 側は専用クラスが所有する。共通基底には PostEffectDesc を残す。
- 0 段は画面へ直接、1 段は SceneRT、2 段は中間 RT も使う。画面寸法と色形式を照合し、同サイズで形式が変わる場合も再作成する。Pipeline 再構築後はライブラリの有効性を確認し、古い準備済みフラグに依存しない。
- 必要な RT と Pipeline は画像取得前に準備する。失敗時は未消費の取得セマフォを残さず再試行できるようにする。再作成前の RT は GPU 完了まで保護する。
- 完了条件は 0 → 1 → 2 → 0 段、2 段中の連続リサイズ、再作成失敗後の復帰、UI・Fade・外部 Overlay の合成順を確認し、First Light の基準画像が一致すること。

## Phase 4　統合と回帰確認

- 各 Phase で RenderTests と該当する描画テストを実行する。最後に Capture・影・2 段ポストの同時使用、連続リサイズ、終了・再初期化を確認する。失敗注入や模擬テストは実機で再現したケースと区別する。
- CMake Debug の両対応版と VK 専用版で CTest、Xcode Debug も両構成でビルドする。両対応版の GL・VK と専用版の VK で OverlaySmoke、PointComputeSmoke、FirstLightSmoke を実行する。
- Release で GraphicsBaseline.py と PushBaseline.py を実行し、基準画像 10 枚と描画回数を照合する。Vulkan 同期検証エラーなし、終了時の登録数と回収数の一致、保留ゼロを確認する。
- 旧メンバーと不要な委譲を削除し、参照ドキュメントと実施記録を更新する。差分が出たら該当 Phase で原因を調べ、基準画像の更新で済ませない。

## 実施記録

### Phase 0

- M4 Pro / KosmicKrisp の Release で Field 3 枚と First Light 7 枚が一致。Field の描画回数は 441・443・279、RTT は各 14。比較フレームの後に影の再有効化と 0 → 1 → 2 → 0 段の切替を追加し、2 段中に 2 回リサイズする。
- Mesh の set 0 を使う Capture はフレーム数とレイアウト定義が変わらない画面再作成では継続利用する。Shadow は set 3 と深度画像を再作成する。両者は終了時に共通 Pool より先に解放する。PostEffectMid は通常 Pipeline の再構築で失効するため、次回の 2 段描画前に再確認する。

### Phase 1

`VKSceneCaptureResources` は確保元の Pool を借用し、8 枠の Uniform をまとめて管理する。Slot のスコープを抜けると使用中の印だけを解除し、記録済みの枠は次のフレーム開始まで再利用しない。RenderTests で 0・1・8・9・8 件、入れ子の拒否とスコープ終了を模擬した。Field の画像 3 枚と描画回数が一致した。

### Phase 2

`VKShadowResources` が画像ごとのレイアウトを追跡する。初期化時には両カスケードを 1 回の一時コマンドでサンプリング可能にする。Sprite の set 0 と Mesh の set 3 は確保時に借り、ライト行列と描画順は Renderer に残した。初回と画面再作成時の影 Pipeline 構築を一本化した。RenderTests と基準画像 10 枚の比較が通った。

### Phase 3

GLRenderer が GL の描画先を保持し、VK は `VKPostEffectResources` が画面の色形式と寸法に合わせてシーン画像を準備する。中間画像は固有の色形式で 2 段時に用意する。Pipeline の準備済みフラグを廃止し、画像取得前にライブラリを確認する。RenderTests と Field の比較が通った。First Light の初回比較では全 7 枚に差が出た。コードと基準画像を変更せず再実行し、同一実行ファイルでの追加 3 回を含め 4 回連続で一致した。初回の原因は未特定。

### Phase 4

- 各クラスの実装を専用ファイルに置き、使われていないカスケード番号と旧メンバーを削除した。無効な Capture 画像は枠の取得前に除外する。
- ScenePostEffect が毎フレーム設定を適用するため、GraphicsBaseline と OverlaySmoke はシーン更新後に対象期間の効果を指定する。Field の影 OFF・再有効化と連続リサイズの前後で Capture 2 件、RTT 描画 14 回、影描画の有無を検査した。最終版の Release で基準画像 10 枚と所定の描画回数が一致した。
- M4 Pro で CMake Debug の両対応版・VK 専用版とも CTest 20/20、Xcode Debug も両構成でビルド成功。PointComputeSmoke、OverlaySmoke、FirstLightSmoke は両対応版 GL・VK と専用版 VK の計 9 件成功。同期検証エラーなし。各 VK 構成で回収は PointCompute 96/96 件を 2 回、Overlay 16/16 件、First Light 8/8 件、各保留 0 件。
- ビルド内の検証用コピーで初回の影を無効にし、VSync 変更時に第 2 カスケードのビュー生成直後と中間 RT の初回準備時に失敗を模擬した。画面世代の更新、同じデバイスでの 2 段描画の再開、10/10 件の回収を確認した。実際のメモリ枯渇、同寸法での画面色形式変更、Windows・Linux は未検証。
