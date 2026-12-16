# ToyLib Renderer リファクタリング記録（R1〜R7）

[開発者向け資料](../README.md) · [Render API リファレンス](../../reference/toylib/06-render.md)

2026-12-15 に `codex/renderer-refactor` の7コミットを `main` に反映した。変更範囲は `65053fa0..b00d0eb1`。

## 設計方針

描画順と各バックエンドの描画結果を維持しながら、OpenGL と Vulkan で共通の計算や状態管理を切り出した。[IRenderer::Draw](../../../ToyLib/src/Render/IRenderer_DrawPass.cpp) がパスの実行順を決め、各バックエンドが描画先、GPU リソース、コマンドを管理する。

1. フレーム開始後、予約されたキャプチャを順に描画する。キャプチャごとにカメラとキューを切り替え、終了時に復元する。
2. メイン視点のライト行列を更新し、描画キューを構築する。画面外の物体も影を落とすため、通常描画のカリングより先にシャドウ用の項目を収集する。
3. シャドウ、空、ワールド、画面オーバーレイ、ポスト処理、UI、フェード、任意の追加描画（ToyKit では ImGui）の順に進む。シャドウとポスト処理は設定に応じて実行する。

## 変更履歴

| Phase | コミット | 変更内容 |
|---|---|---|
| R1 | `74d8a418` | [RenderStats](../../../ToyLib/include/Render/RenderStats.h) でメインとキャプチャの描画回数、キュー項目数を分けて集計。シャドウ描画回数はメインの内数。GL のフェード・ポスト処理の集計漏れと VK のキャプチャ中断後の誤集計を修正。 |
| R2 | `367231bc` | [FrameQueue](../../../ToyLib/include/Render/FrameQueue.h) に1視点分の項目とバケットを集約。キャプチャ時には両方をまとめてムーブし、項目とインデックスの対応を保つ。 |
| R3 | `867db9f4` | [FrameQueueBuilder](../../../ToyLib/src/Render/FrameQueueBuilder.cpp) に収集、カリング、分類、ソートを移した。項目の登録順は維持し、バケット内のインデックスを並べ替える。 |
| R4 | `08aaea60` | [SceneCaptureScope](../../../ToyLib/src/Render/IRenderer_DrawPass.cpp) でカメラ、キュー、キャプチャ中フラグを復元。GL の FBO 操作と VK の描画パス・同期処理は各実装に残した。 |
| R5 | `a79becb9` | [ShadowCamera](../../../ToyLib/src/Render/ShadowCamera.h) でライトのビュー行列と2カスケードの平行投影を共通化。 |
| R6 | `2549cc22` | [VKPipelineResolver](../../../ToyLib/src/Render/VK/Pipeline/VKPipelineResolver.cpp) に描画用パイプラインの選択、有効性確認、スキンメッシュの代替処理を集約。生成と所有は VKPipelineLibrary が担当。 |
| R7 | `b00d0eb1` | [PolylineBufferPool](../../../ToyLib/src/Render/PolylineBufferPool.cpp) に折れ線バッファの再利用を移し、[SceneCaptureRequest](../../../ToyLib/include/Render/SceneCaptureRequest.h) を独立。IRenderer の設定 API とキュー構築名を整理。 |

### 維持したシャドウ設定の差

両バックエンドともカメラ前方30の位置を中心とし、遠方カスケードの投影幅と高さを近距離の4倍にする。GL はライト距離を50に固定し、近距離カスケードのテクセル単位でビューの原点を揃える。VK は投影幅と高さの大きい方の2倍をライト距離に使い、原点を丸めない。

## 既存コードの移行

旧名の互換関数は残していない。対象は `IRenderer` で、個々の描画対象に対する `VisualComponent::GetEnableShadow()` と `SetEnableShadow()` は変更していない。

| 旧 API | 移行先 |
|---|---|
| `IsVSyncEnavle()` | `IsVSyncEnabled()` |
| `float GetEnableShadow()` | `bool IsShadowEnabled()` |
| `SetEnableShadow(bool)` | `SetShadowEnabled(bool)` |
| `BuildFrameQueues()`（派生クラス用） | `BuildFrameQueue()` |

VKRenderer の型別 `DrawItem_*` は非公開にした。独自バックエンドで旧メンバーを直接参照していた場合は、`mRenderQueue` と `mBuckets` をそれぞれ `mFrameQueue.queue` と `mFrameQueue.buckets` に置き換える。

## 検証結果と範囲

各フェーズで macOS の Debug ビルドと CTest 全7件が成功した。[RenderTests](../../../tests/ToyLib/RenderTests.cpp) に統計、キュー復元、分類・安定ソート、連続キャプチャ、シャドウ行列、パイプライン選択、設定 API の回帰テストを追加した。

以下は一時的な確認用ビルドでの結果。通常の CTest には含まれない。

- OniTaiji で同一フレームに2回キャプチャした際、GL・VK ともにメイン描画6回、キュー3項目、シャドウ描画2回、RTT 描画4回。翌フレームのキャプチャ数と RTT 描画回数はともに0。
- R5 では各バックエンドで新旧の計算を61回比較し、両カスケードの行列がバイト単位で一致した。
- R6 では描画種別、パス、ブレンド、カリング、面の向き、深度書き込みの組み合わせ1,440通りで新旧の選択名が一致した。
- R7 では3点の折れ線を開いた場合と閉じた場合で別のバッファを使用し、インデックス数がそれぞれ4と6になることを確認した。

## 次回の確認事項

- キャプチャ中の `GetViewProjMatrix()` は従来どおりメインカメラのキャッシュを返す。変更する場合は、別視点のミラーや水面でこの値を参照する描画項目を確認する。
- VK のスキンメッシュ用派生パイプラインが欠落した場合に、基本パイプラインで描画を継続できるか実機で確認する。
- Release ビルド、画像のピクセル比較、性能の定量評価は今回の検証範囲外。描画回数の一致だけでは画質や速度の変化は判断できない。
