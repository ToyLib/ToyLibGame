# スケルタルアニメーションの設計整理

モデルが共有する骨格・クリップと、個体別の時間・姿勢・描画パレットを分離する。
公開 API は利用側と一緒に移行する。既存モデルと数値 ID の設定は読み込みを維持する。

| Phase | 実装と確認 |
|---|---|
| 0 | 単発再生、停止、終端、速度、ブレンド、装備と残像の現状をテストで記録 |
| 1 | Skeleton、LocalPose、SkinningPalette を区別し、サンプルと階層評価を Mesh から分離。バインド姿勢と装備を維持 |
| 2 | AnimationPlayer の時間管理と再生 API を更新。CrossFade はローカル TRS と回転の球面補間を使い、割り込み時には表示姿勢を引き継ぐ |
| 3 | 名前からのクリップ解決、MotionController、ボーン参照と残像の責務を整理。ToyKit、Studio、ゲームを移行 |
| 4 | F7 で対象、時間、遷移、正面・側面の骨格を確認。リファレンス更新、CTest、CMake、Xcode、GL・VK で検証 |

攻撃判定の正規化時間、死亡時の姿勢、STEP 補間、キーフレーム欠損、複数個体を回帰確認する。
ステートマシン、レイヤー、イベント、Root Motion、IK、GPU 評価、リターゲットは対象外。

## 実装結果

- Phase 0 で同じモデルの独立再生、速度、停止、単発から復帰した後の残像フラグを検証した。
- Phase 1 で共有骨格を Skeleton に集約した。アニメーション対象外のノードは初期行列を維持し、固定パーツには逆バインドを適用しない。
- Phase 2 で再生速度を時刻の増分に適用し、回転を球面補間するようにした。遷移中の再指定には直前の混合姿勢を使う。
- Phase 3 でルート移動の固定を個体別に変更した。MotionController が会話中の待機や単発の復帰先を決め、TrailHistory が残像を記録する。
- Phase 4 で F7 の Animation タブと[再生 API の説明](../../reference/toylib/02-engine-runtime.md)を追加した。最後の混合姿勢を表示するフレームでも遷移情報を保持する。

macOS で CMake と Xcode Debug をビルドし、CTest 26 件を実行した。OniTaijiTests と CharacterDesignerTests を含む。
GameplaySmoke と OverlaySmoke は GL・VK、StarRelayRawSmoke は VK で確認した。
検証用の OverlaySmoke では Wizard を読み込み、クリップ 1 から 9 への遷移中に F7 の正面図と側面図を描画した。
実際のゲーム操作での攻撃タイミングと、Character Designer の見た目の比較は手動確認項目として残る。
