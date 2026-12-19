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
