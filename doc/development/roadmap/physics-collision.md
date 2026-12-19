# 物理・衝突判定の設計整理

main 72d23bc7 から codex/physics-collision で実施。PhysWorld を窓口として残し、利用側も同時に移行する。各段階をテストして個別にコミットする。

| 段階 | 変更と確認項目 |
|---|---|
| Phase 0 | PhysicsTests を追加。登録、形状、壁、Trigger、検索、接地と既存 Sensor・Runtime テストで現状を固定する |
| Phase 1 | ColliderRegistry と ColliderHandle を導入。削除・再登録・Actor 破棄後の参照、境界ボリュームの寿命を整理する |
| Phase 2 | 候補抽出、形状判定、接触記録、押し戻しを分離。従来の組み合わせを差し替え可能な既定ルールに移す |
| Phase 3 | 検索条件を共通化し、地形グリッド、接地、重力の責務を分ける。旧 API と呼び出し側を整理する |
| Phase 4 | F7 Physics に統計、絞り込み、接触先を表示。CMake、Xcode、CTest、GL・VK の実行を検証する |

ゲーム更新 → 物理 → Actor 更新 → 回収の順、UI 停止、登録順、最大押し戻し、斜面と足元の判定基準を維持する。動的空間分割、固定刻み、CCD、接触イベント、剛体、GPU 化、外部エンジンは今回の対象外。

### Phase 0

PhysicsTests に壁、Trigger、無効化、登録解除、Ray、Sphere、地形を追加。Actor・Runtime・Sensor・LockOn を合わせた 5 件が通過。MoveComponent が移動後にも壁の押し戻しを実行する点を維持する。

### Phase 1

登録ごとに弱参照を発行。接触、視界、移動床、影のキャッシュから寿命切れの対象を参照しない。Collider が境界を所有し描画の参照経路も移行した。削除、再登録、Dead を含む関連 5 件が通過。

### Phase 2

既定ルールはチーム間の接触判定で攻撃・防御の組み合わせも網羅する。移動後の再判定対象をルールに指定。ColliderFilter で anyOf・allOf・noneOf を共通化。複合条件とカスタムルールを含む関連 5 件が通過。

### Phase 3

Terrain、Ground、Queries を用途別の入口にした。Ray・Sphere・View・床検索に ColliderFilter を使用し、接地確定と移動床追跡の重複を解消。球と OBB の境界、斜面の高さと法線、重層地形を含む CTest 25 件が通過。

### Phase 4

フレーム先頭で判定・検索カウンターを初期化し、F7 Physics 選択時に登録一覧と接触先をコピーする。別ワールドへの誤登録を防ぎ、Prefab とロックオンが登録解除を確認する経路を共通化した。macOS で CMake、Xcode Debug、CTest 25 件、Game の 36 翻訳単位の構文検査が通過。GL と VK で OverlaySmoke、MaterialSmoke、FirstLightSmoke が通過。検証用に Physics タブを選択して接触中の 2 個体を作り、別ウィンドウと画面内の双方で検索と展開を確認。GameplaySmoke と StarRelayRawSmoke も通過。
