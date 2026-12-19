# InputSystem 設計整理

main fc1188dd から codex/input-system で実施。旧 C++ API は廃止し、既存の InputConfig.json と開発ショートカットは維持する。各段階で検証してコミットする。

| 段階 | 実装と検証 |
|---|---|
| Phase 0 | 呼び出し元、配信順、複数割り当て、マウス、UI、終了キーを調査し、現状をテストに残す |
| Phase 1 | SDL デバイス取得とアナログフィルタを分離。パッド 1 台の接続、切断、再接続と初期化時の状態を検証 |
| Phase 2 | InputBindings と入力スナップショットを分離。論理入力を合成してから押下と解放を判定し、コピーの独立性を確認 |
| Phase 3 | 入力先を整理し、物理入力と論理入力を型で分ける。ゲーム、UI、Studio、テスト、生成ガイドを移行し、旧 API を削除 |
| Phase 4 | F7 Input タブに入力先、物理・論理状態、スティックとトリガーを表示。CMake、Xcode、CTest、GL・VK の実行を検証 |

複数人対応、リプレイ、専用設定画面、振動、タッチ、アクションマッピング、別バックエンドは今回の範囲外。

### Phase 0

Application が SDL イベントを集め、UIStack、開発 UI、ActorManager、ゲームに順に渡す。RuntimeTests が終了キー、ラベル、モーダル時の Actor を検査する。InputTests は SDL のダミー画面と仮想パッドでマウスの窓判定とフォーカス喪失、同じ論理ボタンへの二重割り当てを再現する。従来は二つ目の押下で再び Pressed、片方の解放で Down と Released が同時に成立する。Phase 2 で期待値を更新する。

### Phase 1

InputDevices が SDL の列挙・開閉・イベント受信・状態取得を担当し、InputFilter にスティックとトリガーの補正を分離した。仮想パッドで軸入力、切断、解放が 1 回だけ発生すること、再接続を確認した。InputTests と RuntimeTests が成功。

### Phase 2

InputState がキーボードを含むフレームの値を所有する。InputBindings で各入力元の押下を合成し、前回の論理状態との差で Pressed と Released を決める。右スティックは利用箇所のカメラに移し、メニューの WASD 操作にスティック入力が混ざらないようにした。二重押下、途中解放、コピー後の状態保持を検査する。

### Phase 3

Button、Key、MouseButton、PadButton と enum class ButtonState へ移行した。InputRouter は UI によるキーボード・マウスの取得、文字入力、別窓のフォーカスを判定する。モーダル表示中は ProcessCapturedInput に配信し、通常ゲーム処理への二重配信を避ける。GameFlow と StarRelayRaw はポーズの開閉を維持する。

既存設定の KeyW/A/S/D は方向入力に変換する。SDL キー配列の変化と別窓での開閉キー、パッド入力の抑止、軸・トリガーを検証した。macOS の CTest 23 件と Game 配下の登録コードを除く 36 ソースの構文検査が成功。Git 管理外の Sandbox 作品もビルド時に新 API へ移行する必要がある。

### Phase 4

[F7 の Input](../../reference/toylib/12-engine-developer.md) で入力先、UI と文字入力、マウス、キー、パッドのボタン・補正済みの軸とトリガー、論理ボタンとラベルを表示する。入力試験は仮想パッドの VID/PID に限定し、実機の接続順に依存しないようにした。

macOS / M4 Pro の Debug で CMake と Xcode、CTest 23 件、GameplaySmoke、StarRelayRawSmoke、GL・VK の OverlaySmoke と FirstLightSmoke が成功。ビルド先の検証用コピーで Input タブを選択し、GL・VK の別窓と画面内表示の両方で仮想パッドの接続、左スティック X と LT の最大値、South の押下、切断の反映を確認した。物理パッドの手動操作、Windows・Linux と Release は未検証。
