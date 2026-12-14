# ToyLib の視界判定と ToyKit のロックオンの整理計画

起点は Companion 統合後の main（`f9e6da9d`）。この文書は実装前の計画。

## 目的

ToyLib は視界に入った対象と距離を返す。ToyKit は観測者ごとに候補と選択中の相手を管理し、表示に反映する。OniTaiji と Character Designer を主な動作確認先とする。TestRPG 固有の挙動を維持するための互換分岐は増やさない。

現在は [SensorComponent](../../../ToyLib/src/Physics/SensorComponent.cpp) が検知の出入りに応じて Collider の Candidate / None を更新し、[Humanoid](../../../ToyKit/src/KitPrefab/Humanoid.cpp) が Locked を書き込む。AI の書き込みは updateTargetState で抑えている。観測者が複数になると Collider 上の状態は共有されるため、書き込み元を一つずつ移行する。

## 実施順と完了条件

### 1. TestRPG の役割を移す

- Hero の左右切り替え、Wolf / Shiro の候補・ロック表示、Stan の追従を棚卸しする。OniTaiji の Toby、Cactoro、Ninja で再現できる項目と、単独の確認が必要な項目に分ける。特に候補画像のみの相手、対象消滅、シーン終了時の参照を確認する。
- 一時テストで確認してきた視界・対象選択・寿命のケースをリポジトリに残し、再実行手順を記載する。TestRPG 固有のシーン・素材を維持する必要性は別途判断する。
- 引退する場合は独立したコミットで扱う。[ランチャー一覧](../../../cmake/GenerateGameFactories.cmake) は Entry.h、[CMake](../../../CMakeLists.txt) は Game 以下の cpp と各 Assets を別々に検出する。Entry.h だけを外してもビルドと配布は続く。Xcode の同期対象、資料の参照先、クリーンビルド後の配布物も確認する。

### 2. ToyLib の視界フィルターを明確にする

- [PhysWorld::QueryView](../../../ToyLib/src/Physics/PhysWorld_Utility.cpp) に anyOf、allOf、noneOf の条件を用意する。指定した条件はすべて満たすものとし、各ゼロ値は制限なし。従来の flagMask は anyOf 相当として呼び出し元を移す。
- 敵の本体は ENEMY_TEAM と HURTBOX、味方の本体は PLAYER_TEAM と BODY を同一 Collider に要求する。攻撃判定と FireBall を候補から除く。複数 Collider の個体は表示・選択時に一個体として扱う。
- 視野角、近距離の全方向検知、遮蔽物、自己除外、無効 Collider、ゼロマスクの回帰を確認する。衝突応答や RayCast の仕様変更は含めない。

### 3. ToyKit にロックオンを集約する

- Humanoid から候補の画面順、最寄り選択、左右切り替え、解除距離、見失い猶予、撃破後の再選択を LockOnController に移す。Humanoid の入力用 API は委譲に切り替える。AI の TargetSelector は画面座標を使わず独立させる。
- 継続参照は TargetHandle で保持する。命中位置や追尾位置が必要なときだけ有効な本体 Collider を解決し、OniTaiji の魔法が別個体へ乗り移らないことを確認する。
- 候補・ロック表示は操作中の観測者の選択結果から描画する。AI の出入り、観測者の破棄、対象の死亡・退場で他者の表示を変更しない。複数視点の描画そのものは今回の対象外。

### 4. ToyLib からターゲット状態を除く

- 表示の移行後、SensorComponent の updateTargetState、表示用の前回・今回リスト、ColliderComponent の TargetState とアクセサーを削除する。GetNearestActor / GetBestTarget は利用箇所と定義を再確認して整理する。
- 検知結果の有効期間を明示し、回収済み Collider を参照しない。ToyLib 内にロックオン表示の書き込みが残っていないことを確認する。

## 統合確認

| 確認先 | 合格条件 |
|---|---|
| 通常フィールド | Toby がロック中に Ninja が同じ敵を検知・見失っても表示が維持される。左右切り替え、解除、撃破後の再選択が動く。 |
| 戦闘と再出現 | 近接・FireBall の反撃先、同士討ち防止、Ninja 撃破後の再索敵、同じ出現地点での別個体の識別が維持される。 |
| 雪原・シーン切り替え | 追跡・ロック中にシーンを切り替えても参照や表示が残らない。 |
| Character Designer / Scene Viewer | Nearest と LowestHp、追従・帰還、JSON v8 の保存と再配置、旧形式の読み込みが動く。 |

ActorHandle の導入、物理衝突のカテゴリとマスク、陣営間の敵対関係は、それぞれ影響範囲が異なるため後続の設計課題とする。
