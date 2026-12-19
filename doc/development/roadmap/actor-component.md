# Actor・Component 設計整理

main efc7f589 から codex/actor-component で実施する。ActorManager と Actor による一意所有を維持し、入力は Component → Actor、更新は Actor → Component の順を守る。各段階で検証し、個別にコミットする。

| 段階 | 実装と検証 |
|---|---|
| Phase 0 | 派生クラス、外部参照、UI・Prefab・物理との接点を調査。順序、ハンドル、破棄、描画用姿勢の現状をテストに残す |
| Phase 1 | Dead を終端にし、その場でハンドルを失効させる。後続処理の抑止、管理中の生成・削除、UI 固有の判定を整理する |
| Phase 2 | ComponentCollection で一意所有、順序、型別取得、走査時の追加・削除を管理する。自己削除、相互削除、入れ子の通知を検査し、有効設定の範囲を決める |
| Phase 3 | 値型の Transform を抽出し、描画用姿勢だけの変更を検証する。OnInput、OnUpdate、OnTransformChanged に統一し、内部配信を限定して利用側を移行する。旧フックは廃止する |
| Phase 4 | F7 に検索・絞り込み可能な読み取り専用 Actors タブを追加する。選択時だけ集計し、CMake、Xcode、CTest、GL・VK の実行を確認する |

ECS、階層 Transform、プール化、並列更新、編集・永続化、新しい開始・終了フックは別途検討する。
