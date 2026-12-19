# ゲーム UI の設計整理

main fb7ca02f から codex/ui-system で進める。計画書と各段階を個別にコミットする。Actor・Component の所有関係と HUD JSON は維持し、旧 API の利用側を同時に移行する。

| 段階 | 実装と確認 |
|---|---|
| Phase 0 | UITests を追加し、スタック操作、フォーカス、入力占有、ポーズ、遷移、画面破棄、再配置を検証する |
| Phase 1 | ActorHandle で画面を参照し、入力やフォーカス通知中の変更、描画深度と破棄時の復帰を管理する |
| Phase 2 | Hidden、Opening、Visible、Closing に状態を統一。Show・Hide、開閉通知、即時完了、途中反転を共通化する |
| Phase 3 | UIInput で方向・リピート・決定・取消を解釈し、選択とレイアウト計算を共通化。メニュー、会話、HUD と利用側を移行する |
| Phase 4 | F7 UI タブにスタック、フォーカス、入力、停止、位置、遷移を表示。CMake、Xcode、CTest、GL・VK で確認する |

入力は UIStack → 通常 Actor → Application の順とし、閉じる操作を背後に流さない。入力占有とゲーム停止を独立させ、閉じる演出中の描画を維持する。階層 Widget、自動配置、汎用ポインター操作、テーマ、専用描画パイプライン、Studio エディタと ImGui 自体の刷新は別途検討する。

### Phase 0

UITests を新設し、ポーズから確認画面への遷移と復帰、入力中の追加・削除、破棄、開閉反転、配置を検査。RuntimeTests と InputTests を含め 3 件が通過。

### Phase 1

UIStack は ActorHandle と登録ごとの番号で配信対象を確認する。フォーカス通知中の変更を再評価し、同じ入力で新しく開いたモーダルの下へ配信しない。描画順の加算分を部品側に分離。関連 6 件が通過。

### Phase 2

Show と Hide でスタックと開閉状態を同期し、閉じ始めに入力を解放する。4 種の通知、途中反転、即時完了と二重終了を検証。入力専用の画面は即時遷移とし、Scene Viewer のセッションは HasSession で区別した。関連 6 件が通過。

### Phase 3

UIInput で方向リピート、決定・取消を共通化し、入力の割り当ては InputSystem に従う。HUD の既存 Resolve 処理を保ち、親座標変換と非対称余白を UILayout / UIRect に集約。Starter のボタン表記も Button に移行。StarterSmoke がビルドでき、CTest 26 件が通過。

### Phase 4

F7 UI は入力対象と退場演出中の画面を分け、配置と開閉進捗を値で取得する。配信中のモーダル切り替えと仮想パッドのリピートも検証。macOS で CMake・Xcode Debug、CTest 26 件、Game の 36 翻訳単位の構文検査が通過。GL・VK の別ウィンドウと画面内で検証用の確認画面を閉じ、退場中にポーズ画面がフォーカスを取り戻すことを確認。OverlaySmoke、MaterialSmoke、FirstLightSmoke は両バックエンド、GameplaySmoke、StarterSmoke、StarRelayRawSmoke は VK で通過。
