# 描画バックエンドの移行案

**検討中。移行時期と最低動作環境は未決定。** Vulkan を主軸に、macOS では描画経路を一本化し、Windows・Linux では OpenGL でも GPU 計算を使えるようにする。各段階の検証結果を見て採用を判断する。

| 対象 | 現在の選択肢 | 移行後の案 |
|---|---|---|
| macOS | OpenGL 4.1 / Vulkan | Vulkan 専用 |
| Windows・Linux | OpenGL 4.1 / Vulkan | OpenGL 4.5 Core 以上 / Vulkan |

現行の Vulkan は 1.4 以上、Dynamic Rendering、Synchronization2 が必要。Apple Silicon の arm64 ビルドは macOS 26 以降と Mesa の KosmicKrisp を使う。移行前の要件は [環境構築](../../setup/README.md) を参照。

## 1. 現行版で比較し、対応環境を決める

- Windows と Linux のそれぞれで、同じ GPU 上のネイティブ Vulkan と OpenGL 4.1 を [FirstLight の計測手順](firstlight-performance.md) で比較する。Release を主にし、Debug は開発時の参考値として分ける。
- macOS では現行の KosmicKrisp と GL を同じ条件で再測定する。[旧 MoltenVK との比較](firstlight-vulkan-migration.md) と [画像取得待ちの調査](firstlight-acquire.md) を踏まえ、画面の可視状態、リフレッシュレート、提示モードを記録する。平均 FPS、フレーム時間の中央値・P95、画像取得・提示の待ち時間を分けて残す。
- macOS で GL に依存する環境と、Windows・Linux で GL 4.5 を利用できない環境を洗い出す。特に旧 macOS、Intel Mac、旧 GPU の扱いと、必要なドライバーの導入・配布方法を決める。

**判断条件**　対象 OS ごとに維持する環境を明示し、代表作品と Studio ツールが移行先で起動できることを確認する。対応を続ける環境に起動経路が残らない場合は、その OS の切り替えを保留する。

## 2. macOS を Vulkan 専用にする

[切り替え用のビルド設定](../../setup/README.md#vulkan-専用ビルド) を導入済み。現在も全 OS で両対応を既定とし、macOS の既定値を切り替える時期は未定。

1. まずビルドで GL を無効にできるようにし、検証中は現行の両対応ビルドへ戻せるようにする。利用できる API を起動処理とランチャーで共有する。
2. macOS のゲーム一覧は VK のみ表示し、設定画面の「デフォルトバックエンド」から GL を外す。旧設定が GL でも、タイトル、Enter、ツール、`--game`、単独アプリの全経路で初期化前に VK を選ぶ。設定ファイルは自動で書き換えない。初期化失敗時は必要な環境と確認手順を示す。
3. CMake と Xcode の両方で GL レンダラー、GLAD、OpenGL.framework、GL 用シェーダーの依存を外す。Application、Texture、Material、Particle、SceneCapture、ImGui、FirstLight の GLStarlight とテストに残る GL 参照も確認する。OS 共通の作品に一律で `VulkanOnly` を付けない。
4. クリーンビルドと配布用バイナリで、起動、ゲームからの復帰、ウィンドウサイズ変更、Studio のプレビュー、FirstLight と Particle の描画を検証する。

**完了条件**　GL のビルド依存なしで対象の Mac 上のゲームとツールが動作し、Windows・Linux の両対応作品には GL・VK ボタンが残る。確認後に macOS の標準構成を切り替える。

## 3. Windows・Linux の OpenGL を 4.5 Core へ上げる

1. GLAD を 4.5 Core 向けに再生成し、SDL のコンテキスト要求、関数ロード、起動ログを更新する。実際のバージョンと機能を確認し、要件未達なら取得したバージョンと VK の利用条件を案内する。
2. 既存の描画と Particle の Transform Feedback を維持したまま、両 OS でモデル、透過、影、文字、オフスクリーン描画、Studio の動作を確認する。Direct State Access や Buffer Storage の導入は個別に効果を測る。
3. 4.5 の動作確認後、Compute Shader と SSBO を使う小さな点群テストで、計算結果と描画の同期を確認する。

**完了条件**　Windows・Linux の両方で、GL 4.5 と Vulkan の起動切り替え、旧設定からの起動、未対応環境のエラー表示を検証する。既存作品の表示や動作に重大な回帰がなければ GL の最低要件を更新する。

## 4. GPU 計算 API を両バックエンドで使えるようにする

- [既存の GPU 計算基盤](gpu-programming.md) に沿って、GL に PointCompute、次に ComputeProgram を実装する。バッファの配置、定数の受け渡し、計算間と描画前の同期、リソースの寿命を両 API で検証する。
- 作品側では計算式の共有を優先し、VK の push constants やバインド指定などの差を分離する。CMake・Xcode のシェーダー生成と配布も対応する API に合わせる。
- Particle の更新を GL Compute に移し、既存の Transform Feedback と同じ初期値で位置・寿命・発生数と処理時間を比較する。旧経路の削除は描画と性能の確認後に判断する。
- FirstLight で同一シードの粒子分布、可視数、CPU 参照画像との誤差を比較する。GL 版の重力計算と画像生成を移行できた段階で、専用の描画経路を残す必要性を再評価する。

**作品の宣言**　Windows・Linux で GL 経路が使える作品は、CPU フォールバックを含めて両対応とする。VK 固有機能が必須の作品だけ [Entry.h の VulkanOnly](../../reference/toylib/01-engine-core.md#ゲームごとの描画-api) を指定する。GL 4.5 の導入だけで既存の専用指定を解除しない。
