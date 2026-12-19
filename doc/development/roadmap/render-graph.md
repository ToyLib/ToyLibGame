# Render Graph 導入計画

起点は main の `3cb3f56a`。作業ブランチは `codex/render-graph`。[Renderer の責務分離](renderer-responsibilities.md)と[パス別リソース管理](render-pass-resources.md)を引き継ぐ。計画書を先にコミットし、各 Phase を単独でビルド・検証できる状態でコミットする。

## 最初の到達点

GL と VK で共通のグラフを毎フレーム組み立て、パスが使う画像と実行順を宣言から検証し、既存の描画関数を呼び出す。最初の対象は画面、Capture、影、SceneRT、中間 RT とそれらの深度画像。実行順、読み書き、クリア位置、最終状態をテキストで追えるようにする。

- [IRenderer::Draw](../../../ToyLib/src/Render/IRenderer_DrawPass.cpp) がフレーム境界とグラフ実行を調整する。RenderQueue と FrameQueueBuilder は視点ごとの描画項目を引き続き管理する。既存の RenderPass 列挙は描画項目の分類に残す。
- 共通層の仮称は RenderGraph。ノードは種類、Capture 番号やポスト段番号、画像の用途、実行順の制約を持つ。実行時は種類と番号で既存処理に振り分け、ゲーム側 API とシェーダーを維持する。
- 実画像は既存の所有者から借りる。グラフの識別子はそのフレーム内だけ有効。同じ出力先を参照する複数の要求は同じ画像として扱う。VK の状態追跡には画像の再生成と取得画像番号を反映し、フレームスロット番号を画像番号に流用しない。
- VKFrameContext が取得・送信・提示、VKDeviceContext がデバイスと回収を担当する。[GPU 寿命管理](gpu-resource-lifetime.md)を維持する。GL の FBO と VK の画像レイアウトはバックエンド内に閉じる。

## 描画順と画像の使い方

| 処理 | 読み取り | 書き込み・制約 |
| --- | --- | --- |
| Capture ごと | 既存の影、参照する外部画像 | 要求先の色・深度。要求順を保ち、各回でカメラとキューを復元 |
| メイン用 BuildFrameQueue | 復元後のカメラ | Capture 終了後に一度実行。影行列・バケットと統計を更新 |
| Shadow | メインの描画キュー | 2 カスケードの深度。OFF 時もサンプル可能な状態を維持 |
| Background → Sky → World → OverlayScreen | 必要な影・Capture 出力 | ポスト有効なら SceneRT、無効なら画面。色・深度を次の描画へ引き継ぐ |
| PostEffect | SceneRT、2 段目は中間 RT | 1 段なら画面、2 段なら中間 RT → 画面。stage1 のみでも 1 段として扱う |
| UI → Fade → 外部 Overlay | 画面の既存内容 | 画面へ合成。外部 Overlay は記録中に一度だけ実行 |
| フレーム終了 | 最終画面 | 描画を閉じて提示可能にし、EndFrame が送信・提示する |

Capture は当該フレームの Shadow より先に走る。影参照はフレーム開始時の版として扱い、後続の書き込みで上書きするまで保持する。新しい影を Capture の入力に結び直すと順序が逆転する。毎フレームすべての材質やシェーダーから参照画像を推定することは避け、参照先が不明な範囲は順序を固定する。

## Phase 0　移行前の観測と失敗経路

- GL・VK で各パスの開始・終了、描画先、クリア、画面再作成、Overlay の位置を検証用に記録する。影 OFF、空シーン、複数 Capture、ポスト 0・1・2 段を含める。
- [GLRenderer::BeginFrame](../../../ToyLib/src/Render/GL/GLRenderer_DrawPass.cpp) は SceneRT 作成失敗で reset した後に Bind へ進む。失敗を模擬し、早期に false を返して Capture 要求を破棄できるよう修正する。通常描画と分けて検証する。
- Field 3 枚、First Light 7 枚、MaterialSmoke、描画回数と同期検証ログを採る。失敗やスキップ時も更新番号と描画番号を区別する。

完了条件は比較基準が揃い、開始失敗時に描画や提示を行わず、次フレームで復帰できること。

## Phase 1　バックエンド非依存のグラフと検証

- フレーム入力からノードと画像を登録し、読み取り、色・深度への書き込み、内容の維持、提示を表す。初期内容を持つ外部画像と初回クリアが必要な画像を区別する。
- 宣言順に画像の版を追い、直前の書き込みから読み取り、読み取りから次の上書き、連続した書き込みへの依存を作る。カメラ復元や外部コールバックなどの順序も明示する。独立ノードは登録順を優先して安定したトポロジカルソートを行う。
- 未定義の読み取り、同じ画像の非対応な同時読み書き、循環、提示後の書き込みをパス名と画像名付きで診断する。GPU を使わない RenderTests に正常系・異常系を追加する。
- この段階は既存の描画を実行し、グラフの予定順と実行ログを比較する。比較のために二重描画しない。

完了条件は条件分岐ごとに予定順が実測と一致し、グラフのダンプとエラーを単体テストで再現できること。

## Phase 2　共通の描画順をグラフへ移行

- 画像取得前に構造を検証する。BeginFrame 成功後に有効な出力先を対応付け、既存の描画関数を一度ずつ呼ぶ。初期段階は PostEffect を一つの処理として呼び、内部の段分割は Phase 3 で移す。
- Capture 要求と出力先の参照を実行完了まで保持し、SceneCaptureScope とメインのキュー再構築を維持する。無効な要求と VK の 8 枠超過を扱い、スキップした出力を生成済みとして参照しない。
- 影 OFF 時の RestoreAfterShadowPass、Sky の実行条件、描画統計、UI・Fade と外部 Overlay の順番を維持する。Compute の記録とバリアは従来の BeginFrame 内に残す。
- 取得後に途中で抜けてセマフォや記録を放置しない。開始失敗・終了・再初期化で要求や借用参照が次のフレームへ残らないことを検証する。

完了条件は GL・VK の通常描画がグラフ経由で動作し、順序、描画回数、基準画像が一致すること。

## Phase 3　描画先の切り替えと同期

- PostEffect を有効な段ごとに分ける。後段の入力を確定し、必要な RT と Pipeline を取得前に準備する。画面再作成時は形式・寸法・世代を再確認する。
- 論理パスと実際の描画開始・終了を区別する。同じ描画先を引き継ぐ連続パスは一つの描画区間にまとめ、最初だけクリアする。GL は FBO・Viewport の復元、VK は動的レンダリングの開始・終了と画像遷移を担当する。
- [VKUtil](../../../ToyLib/src/Render/VK/VKUtil.cpp) の BeginColorRendering は現在 CLEAR とレイアウト遷移を行う。SceneRT・中間 RT → 画面 → Capture → Shadow の順に移行し、各画像で新旧の遷移を二重発行しない。影はカスケードごとに状態を追い、初期遷移は資源作成側に残す。
- 画面は外部 Overlay の終了後だけ提示状態へ移す。再利用時の前フレームの読み書きも同期し、送信失敗で未実行の遷移を確定しない。通常フレームの全体待機を増やさない。

完了条件は各画像のクリアと遷移の担当が一つに定まり、ポスト切替・連続リサイズ・VSync 変更・Capture 併用で消失や同期エラーがないこと。

## Phase 4　統合・回帰確認

- 比較専用の旧実行経路と重複状態を削除する。グラフのダンプは開発時に必要な場合だけ出力する。新規パスの追加例、画像の宣言方法、外部資源の寿命と制約を文書化する。
- CMake Debug と Xcode Debug で GL・VK 両対応版と VK 専用版をビルドする。CTest は両構成、MaterialSmoke・PointComputeSmoke・OverlaySmoke・FirstLightSmoke は両対応版 GL・VK と専用版 VK で実行する。
- Release で GraphicsBaseline.py と PushBaseline.py を実行する。Field の描画回数 441・443・279、各 RTT 14、基準画像 10 枚、同期検証エラーなし、終了時の回収保留ゼロを確認する。差があれば基準を更新する前に原因を切り分ける。
- グラフ構築・実行の CPU 時間と一時確保を移行前後で比較する。実機と模擬テスト、未検証の OS・GPU を区別して記録する。

## 別計画とする範囲

パスの自動削除、独立パスの積極的な並べ替え、一時画像のメモリ共有、非同期 Compute、複数キュー、ゲーム向けの任意パス登録は後続候補とする。保留中のフレーム待ち調査と[ブレンド設定](material-shader-design.md#半透明合成の出力アルファ統一)は今回変更しない。

## 実施記録

### Phase 0

- GL は BeginFrame で画面または SceneRT をクリアし、Capture と Shadow は FBO と Viewport を復元する。VK は背景から同一の描画区間を使い、ポスト入力はサンプリングへ、画面は外部 Overlay 後に提示へ遷移する。RenderTests の模擬 Renderer に影、復元、画面効果、複数 Capture と開始失敗の順序検査を追加した。
- M4 Pro で Field 3 枚・First Light 7 枚、Field の描画回数と RTT が一致。MaterialSmoke は GL・VK で成功。検証用 GL コードで BeginFrame の SceneRT 作成失敗を模擬し、描画 0 件、次フレームの Capture 1 件と復帰を確認した。
- Debug の RenderTests で TOY_BENCH_DRAW=1 を指定。GPU 呼び出しのない模擬 Draw（Capture 2 件、影と Overlay あり）を 100 回ウォームアップし、1 万回ずつ 5 試行した平均時間の中央値は 1,115.9 ns/回。既存経路はパス計画の一時領域を確保しない。

### Phase 1

- RenderGraph に画像の版ごとの依存と安定した実行順、診断とダンプを追加。RenderTests で旧経路と同じイベント列、同一出力先の再利用、影の上書き、2 段の中間画像、逆順の依存とエラーを検査。GL・VK の MaterialSmoke も成功。

### Phase 2

- Draw が取得前に要求を選別してグラフを構築し、Capture、キュー構築、影、各描画パスと提示を実行する。開始失敗と 8 枠超過、無効要求を模擬し、次フレームへの持ち越しがないことを確認。
- RenderTests、GL・VK の MaterialSmoke、Release の基準画像 10 枚と Field の描画回数が一致。ポストだけはこの時点で先頭の有効ノードから全段をまとめて呼び出す。

### Phase 3

- 色の Clear で描画区間を開き、Preserve は同じ区間を継続。Scene と Mid は次段のサンプル用、画面は最後の合成後に提示用として閉じる。GL・VK で有効な段だけ実行し、入力画像から VK の上下反転を決める。
- Capture と影は独立したノード内で遷移を完結。影の重複した終了処理を削除。VK の画面は毎回取得した画像番号から解決し、グラフは物理画像やレイアウトをフレーム間で保持しない。
- MaterialSmoke に Capture とポスト 0・1・2 段、連続リサイズと VSync 切替の併用を追加。GL・VK、RenderTests、Release 画像と描画回数が合格。GL は既存の SceneRT を検証用ビルドで外し、再作成失敗と復帰を再確認。

### Phase 4

- GL のリサイズ時に無条件で SceneRT を再作成していた処理を削除。描画前に必要な画像だけを確認し、UnloadData では解放した描画先への参照も外す。ポスト段の設定値はグラフ作成時にコピーして実行中の入力を固定した。
- Vulkan の MaterialSmoke で実行ログを採取。stage1 単独の Scene → Screen、2 段の Scene → Mid → Screen、外部 Overlay がない場合の Fade 後の提示を確認。

### 最終検証とコスト

Apple M4 Pro、macOS で実施。Windows・Linux と他の GPU は未検証。

| 項目 | 結果 |
| --- | --- |
| CMake Debug / Xcode Debug | GL・VK 両対応と VK 専用の両方で成功 |
| CTest | 両対応 20/20、VK 専用 20/20 |
| MaterialSmoke、PointComputeSmoke、OverlaySmoke、FirstLightSmoke | 両対応 GL・VK と専用 VK で計 12/12。同期検証エラーなし。VK の終了時回収保留は全件 0 |
| Release Vulkan | GraphicsBaseline.py の Field 3 枚と PushBaseline.py の First Light 7 枚が完全一致。Field の描画回数は順に 441、443、279、RTT は各 14 |

- Debug の模擬 Draw は Phase 0 と同じ条件で中央値 5,843.7 ns/回。導入前から約 4.73 µs 増加した。GPU 描画や画面提示を含まない。
- ビルド先の計測用プログラムで同じ要求構成の Build 単体を 1 万回実行し、平均 Debug 4,394.5 ns、Release 178.9 ns。グラフのための operator new 呼び出しは初回 28 件、同じ構成での反復中は合計 0 件。要求数などが増えるとベクタが追加確保する場合がある。
- Debug の MaterialSmoke の計測用ビルドで Build 呼び出しの前後を計測。初回を除く 26 回の中央値は GL 9.90 µs、VK 8.83 µs。別のビルドも並行した参考値。体感速度や FPS の比較は行っていない。

## パスの追加と検証

[RenderGraph.h](../../../ToyLib/src/Render/RenderGraph.h) で `Pass` と表示名を追加し、`Build` で処理を宣言する。[Draw](../../../ToyLib/src/Render/IRenderer_DrawPass.cpp) の switch に処理を登録する。例えば UI の直後、Fade の直前に画面へ合成するガイドを追加するなら、画面を維持するループの列挙を次のように変更する。

```cpp
for (Pass pass : {Pass::UI, Pass::Guide, Pass::Fade, Pass::Overlay})
{
    if (pass == Pass::Overlay && !overlay) continue;
    Add(pass);
    UseImage(screen, Access::Preserve);
}
```

- 新規の画像は `Register` で一度だけ登録し、同じ実画像には同じ ID を使う。初期値が保証された入力に限って imported を指定する。`Clear` は内容を破棄して書き込み、`Sample` は直前の版を読み取る。`Preserve` は同じ描画区間の内容を引き継ぐ。提示後の利用と同じパス内の同一画像の重複利用はエラーになる。
- 画像の読み書きから導けない順番は `After(後続, 先行)` で指定する。既存の色描画区間で描くパスから FBO の再バインド、再クリアや VK の描画開始を行わない。新しい種類の描画先を追加するときは `PlanColorScopes` と両バックエンドで開始・終了、深度、読み取りへの遷移を定義する。Capture と Shadow は独自のカメラやカスケードを使い、ノード内で描画先を復元する。
- グラフが保持する画像 ID と要求番号は次の Build まで有効。Capture は要求側が出力先を所有し、キューも記録完了まで参照を持つ。GPU の実行完了までの寿命は既存のリソース管理に従う。材質が個別に参照する外部画像は自動検出しない。VK の画像取得、送信、提示と Compute 同期は従来の担当に残す。
- [RenderTests](../../../tests/ToyLib/RenderTests.cpp) に有効・無効両方の実行順と描画区間の検査を追加する。ビルド先で `TOY_DUMP_RENDER_GRAPH=1 ./MaterialSmoke VK` を実行すると、例えば次のログを確認できる。左からパスと段番号、描画開始、入力、出力、終了時の用途を表す。矢印の行は依存元と依存先、依存の原因を表す。

```text
Post[0] begin Scene[0]=sample Mid[0]=clear end:sample
Post[1] begin Mid[0]=sample Screen[0]=clear Depth[0]=clear
Post[0] -> Post[1] Mid[0]
```
