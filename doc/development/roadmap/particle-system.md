# Particle の責務分離

ゲームと Designer が同じ設定、再生状態、フレームパラメータを使用する。GL 4.1 の Transform Feedback と Vulkan の Compute・CPU 経路を維持する。
旧 API を残さず利用側と同時に移行する。保存形式を変更する場合は定義も移行する。

| Phase | 作業 | 確認 |
|---|---|---|
| 0 | 初期化・停止・リセット・寿命、設定経路を調査しテストを追加 | 4 モード、JSON、PointCompute との共存 |
| 1 | ParticleDesc 構造化、プリセット、検証、初期配置の共通化 | studio フラグを廃止し明示値を維持 |
| 2 | ParticleEmitter に再生と時間を集約し Play / Pause / Resume / Stop / Clear / Restart を提供 | 発生停止後に寿命まで描画、即時消去、座標変換 |
| 3 | バックエンドから再生判断を除去し、CPU 更新、GPU 更新予約、バッファ切替を整理 | 多重描画、非表示、破棄、PointCompute |
| 4 | ToyKit・Studio・ゲーム移行、F7 Particle タブ、利用ガイド | CMake、Xcode、CTest、GL・VK |

生存数の GPU 読み戻し、Burst、カーブ、衝突、複合エフェクトは対象外。

## Phase 0

旧 Stop は即時非表示、Reset は次の更新で再初期化し描画を数回スキップしていた。
GL はモードの既定値を暗黙適用し、VK は初期位置と速度の生成方法が異なっていた。
PointComputeSmoke で両バックエンドの共存と描画数を確認した。
既存の ToyKit.Particle.1 は必要な値を表現できるため維持する。配置固有の指定は ParticleRef が持つ。

## Phase 1〜4 の結果

- 設定と初期配置を共通化し、既存の呼び出し元を Configure と Play に移行した。JSON は ToyKit.Particle.1 を継続する。
- ParticleEmitter が一時停止、放出停止後の残存時間、再開を管理する。描画登録から更新予約を分離し、Vulkan の二重バッファを PointCompute と共有する設計にした。
- Designer のプレビュー操作と F7 の Particle タブを追加した。容量は設定上の上限で、生存数は計測しない。
- macOS で CMake、Xcode Debug、CTest 26 件、GL・VK の PointComputeSmoke、GameplaySmoke、OverlaySmoke が成功した。追加の一時テストで F7 の煙の更新方式とバッファ容量を確認した。
- VK の CPU フォールバックは更新ロジックを単体テストした。Compute 初期化失敗時の実機経路は未検証。CPU 転送時は使用中のバッファを保護するため WaitIdle を使う。
