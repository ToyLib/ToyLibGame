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

### Phase 0

RuntimeTests は ActorHandle の失効、入力中と更新中の生成、UI 占有を検査している。ActorTests で同順位の登録順、入力・更新・通知の順を固定し、自己破棄後も Component 更新が続くことと、姿勢だけを変えても描画行列に反映されないことを再現する。

ActorManager は UIStack が配信する UIScreen を入力から除外する。PrefabActorAdapter は Actor の更新から Prefab を駆動する。GravityComponent が描画用姿勢を更新し、BoundingVolumeComponent がワールド行列更新を受け取る。FollowMoveComponent の追従先は所有外の長期参照。StarRelayRaw と SceneEnvironment は Component を動的に外す。走査中の vector 書き換えは未定義動作になり得るため、安全対策後に回帰テストを追加する。

### Phase 1

Dead への遷移時にハンドルを失効させ、後続の入力・更新・通知を止める。追従先もハンドルで参照する。破棄は一覧から外してから行い、UI 固有の判断を UIScreen に移した。ActorTests と RuntimeTests が通過。

### Phase 2

ComponentCollection が更新順と所有権を管理する。走査中は削除を即時に検索・配信に反映し、最外の走査後に追加を公開して削除分を破棄する。SetTickEnabled(false) は入力と更新だけを止める。入れ子の通知中の自己削除、後続の削除、同順位の追加を含め ActorTests と RuntimeTests が通過。

### Phase 3

Transform は位置・回転・スケールと描画姿勢を別々に追跡する。姿勢だけの変更も描画に反映し、物理用行列の変更通知は出さない。SetForward の角度単位も修正。Actor と Component の入力・更新を OnInput / OnUpdate、Component の行列通知を OnTransformChanged に統一した。Scene 所有の背景と一時エフェクトは StandaloneActor::Tick で進める。CMake と CTest 24 件、Game 配下の登録用ファイル等を除く 36 翻訳単位の構文検査が通過。

### Phase 4

F7 の Actors タブを選択したときに ActorManager::Inspect から値のコピーを取得する。ID・型名・Component 名の検索、状態フィルター、姿勢と更新順の確認に対応。StandaloneActor は集計対象外。

macOS で CMake、Xcode Debug、CTest 24 件が通過。GL と VK で OverlaySmoke、MaterialSmoke、FirstLightSmoke が通過した。検証用に Actors タブを強制選択し、両バックエンドの別ウィンドウと画面内で検索と展開を確認。GameplaySmoke と StarRelayRawSmoke も通過。
