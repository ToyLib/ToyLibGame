# カメラの責務分離

操作感と視点切替の連続性を維持し、メイン視点の決定を CameraManager に集約する。
各段階で利用側とテストを同時に移行し、互換 API は残さない。

| Phase | 作業 | 確認点 |
|---|---|---|
| 0 | 更新順と直接設定経路の調査、回帰テスト追加 | 有効状態、切替、破棄、演出の復帰 |
| 1 | CameraRegistry と CameraHandle を導入 | 登録解除後に古い参照が解決されない |
| 2 | CameraPose と手動視点を導入し、通常・会話の出力を統一 | 同一フレームの描画と音声、演出中の通常更新停止 |
| 3 | 旋回入力、補間、壁判定、上下追従の責務を整理 | 入力閾値、補正順、追従の初期化 |
| 4 | F7 Camera タブ、利用ガイド、統合検証 | CMake、Xcode、GL・VK、ゲームとエディタ |

SceneCapture の独立視点、投影行列、分割画面、シェイクなどの追加演出は対象外。

## Phase 0 の確認

Actor 更新中に通常カメラが視点を反映し、音声は Renderer の逆ビューからリスナーを更新する。
DialogueShot は UI 更新から演出を進める。SceneViewer と LayoutMarkers は編集時に行列を直接指定する。
同フレーム内の読み取りを維持するため、視点の反映は遅延させない。

## 実装と検証

- Phase 1 で選択と復元を CameraHandle に移行した。Phase 4 で IScene の定点カメラの保存にも適用した。
- Phase 2 で通常視点、手動行列、会話の出力先を CameraManager に集約した。描画側の逆ビューを音声でも引き続き使う。
- Phase 3 で TrackingCameraComponent と CameraOrbitInput に設定・入力を集約した。壁からの復帰には Follow のばねと Orbit の距離補間を維持した。
- Phase 4 で F7 に Camera タブを追加した。[カメラの利用ガイド](../../reference/toylib/04-camera.md)を参照。

macOS で CMake、Xcode Debug、CTest 26 件を確認した。GameplaySmoke と OverlaySmoke は GL・VK、StarRelayRawSmoke は VK で実行した。
Camera タブは検証用に選択を固定した OverlaySmoke で両バックエンドの描画経路を確認した。
操作感とエディタの目視比較は手動確認項目として残る。
