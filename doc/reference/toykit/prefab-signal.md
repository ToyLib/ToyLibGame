# KitPrefab / KitSignal クラスリファレンス（ToyKit）

`ToyKit/include/KitPrefab/` と `ToyKit/include/KitSignal/` に置かれている各クラスの役割一覧。
使い方の手順は [prefab.md](../../toykit/prefab.md) を参照。

---

## KitSignal — Prefab⇔Game Logic 間の通知の仕組み

Prefab は「起きた事実」だけを通知し、それをどう解釈するかは常に Game Logic 側が決める、という
設計方針を支える最小限の基盤。この2ファイルに実処理ロジックは一切なく、型と配線だけを提供する。

### [EventTriggerComponent](../../../ToyKit/include/KitSignal/EventTriggerComponent.h)

Actor には `CreateComponent<EventTriggerComponent>(desc)`、Prefab には `CreateEventTrigger(desc)` で追加する。発火条件はゲーム側で判定する。

```cpp
auto* trigger = player.CreateEventTrigger({.eventID = "PlayerDeath", .once = true});
trigger->OnTriggered().Connect([this](const toy::kit::EventTriggeredEvent&) {
    RequestChange("Title");
});
player.OnDamaged().Connect([trigger](const toy::kit::DamageEvent& e) {
    if (e.remainingHp == 0) trigger->Fire();
});
```

`Fire()` は発火時に true を返し、イベント ID と所有 Actor を同期通知する。無効時、`once` で発火済みのとき、または `cooldown`（秒）の間は false を返す。残り時間は Actor の更新時に進む。`Reset()` は発火履歴と残り時間を消し、`SetEnabled()` の設定を保つ。

### `Signal<TEvent>`（Signal.h）

`std::function` ベースの最小限の Observer 実装。

```cpp
template<typename TEvent>
class Signal
{
    void Connect(Handler handler);        // ハンドラを登録
    void Emit(const TEvent& e) const;      // 登録済み全ハンドラを呼ぶ
};
```

- `Prefab::OnCollision()` / `OnGrounded()` のように、Prefab→Game Logic の通知に使われる。
- `HeroControlBehavior::OnCastMagic()` のように、Game Logic→Scene の通知にも同じ型がそのまま使われる
  （方向を問わない汎用ユーティリティ）。
- 複数箇所から `Connect` されうる想定（`mHandlers` は `vector`）。`Disconnect` は無い＝一度つないだら
  そのオブジェクトの生存期間中はつなぎっぱなしになる設計。

### イベント一覧（Events.h）

Prefab が Emit する「事実」のペイロード構造体。

| 型 | フィールド | 意味 |
|---|---|---|
| `CollisionEvent` | `toy::ColliderComponent* other` | 何と接触したか（そのフラグを見て攻撃/障害物等を Game Logic 側が判断） |
| `GroundedEvent` | `bool grounded` | 接地状態が変化した（立ち上がり/立ち下がりの瞬間だけ発火） |
| `PlayModeEvent` | `bool locked` | `Character` のロックオン索敵がターゲットを Free⇔Locked（ロック中）へ切り替えた（立ち上がり/立ち下がりの瞬間だけ発火） |
| `AttackReceivedEvent` | `attacker`, `position`, `attackDamage` | 被弾側の `OnAttackReceived()`。敵の攻撃との接触開始時に HP 適用前の攻撃値を通知。HP 未設定でも発火する |
| `DamageEvent` | `amount`, `remainingHp`, `hitDirection`, `attacker` | 被弾側の `OnDamaged()`。HP の減少量、残り HP、攻撃者から被弾者への水平方向を通知。方向不明時はゼロベクトル。`attacker` は攻撃者の `TargetHandle`。飛び道具は `Projectile::SetShooter()` で登録した発射者を返し、直接の `TakeDamage` では空 |
| `AttackHitEvent` | `target`, `position`, `damage`, `remainingHp` | 攻撃側の `OnAttackHit()`。Character の攻撃コライダーで相手の HP を減らしたときに実ダメージと相手の残り HP を通知 |

`attacker` と `target` は通知中のみ参照する `toy::Actor*`。`position` は両コライダーのワールド AABB が重なる領域の中心を使った近似位置（`Vector3`）。
[OnitaijiPlayer 実践マニュアルの 3-4 節](../../examples/onitaiji-player.md#3-4-命中被弾の-signal-と-slot) に Slot の接続例と通知順を示す。

新しい Signal ペイロードが必要になったら、既存のイベントと同じ形（意味づけを含まないプレーンな事実データ）で
同じ `KitSignal/Events.h` に足すか、あるいは `CastMagicEvent`（`Hero.h`）のように
ゲーム側ヘッダにローカルに置く（Scene連携用の一回性イベントは ToyKit に昇格させない）。

`PlayModeEvent` は「事実データの設計自体が Prefab にどこまで知識を持たせるかの選択になる」という
好例：当初案は `CameraSwitchEvent{ toy::CameraComponent* camera }`（どのカメラに切り替えるべきかまで
Character が決めて渡す）だったが、それだと Character が「カメラ切換え」という概念自体を知ってしまう。
最終的に `bool locked` という純粋な事実のみに絞り、「ロックしたら Follow カメラ、していなければ Orbit
カメラ」という**対応付け自体を Game Logic 側（`PlayerControlBehavior`/`HeroControlBehavior`）に移した**
（詳細は Character の項を参照）。

---

## KitPrefab — 体（Prefab）と行動（Behavior）

### 基盤クラス

#### `Prefab`（Prefab.h / Prefab.cpp）— 全 Prefab の基底

- 内部に `toy::Actor` を1つ持つが、**外からは一切見せない**。
  `detail::PrefabActorAdapter`（Prefab.cpp 内に閉じた非公開クラス）が実体の `toy::Actor` で、
  `OnUpdate()` から `Prefab::TickFromActor()` を呼び返すだけの薄いブリッジ。
  - `Prefab` 破棄時に `ClearOwner()` で逆参照を断ってから `DestroyActor()` する
    （Dead マーク後も同フレーム内でもう一度 `OnUpdate()` が呼ばれうるため、
    先に参照を切らないと解放済みメモリへアクセスする）。
- 提供する共通 Interface: `SetPosition/GetPosition`, `SetRotation/GetRotation`, `SetScale/GetScale`,
  `GetWorldTransform`, `GetForward`。
- 派生クラスが実装する純粋仮想 Interface: `SetVisible`, `SetCollisionEnabled`,
  `PlayAnimation(int)`, `PlayAnimationBlend(int, float)`。
- 提供する Signal: `OnCollision()`, `OnGrounded()`（`TickFromActor` の中で毎フレーム自動検出・Emit）。
- `HasSensor()` はセンサーの有無、`CanSee(target)` は指定した Prefab の有効なコライダーが最新の検知結果に含まれるかを返す。
- 公開の視界クエリ: `HasSensorHit()` — `SetupSensor()` 済みなら、`ColliderFilter` に該当するコライダーが
  視野角/距離（+任意でLOS）内にあるかどうかを返す（無ければ常に false）。中身は Character の
  ロックオン索敵と同じ `toy::SensorComponent`。Behavior 側からは `Prefab&` 越しにこれを呼ぶだけでよい。
- 派生クラスが使う protected ヘルパー:
  - `TrackCollider` / `TrackGravity` — 登録すると毎フレームの Signal 自動検出対象になる。
  - `SetupTargetSprites` — ロックオン候補/ロック中の足元スプライト（`TrackCollider` 済み前提）。
  - `SetupSensor(fovDeg, maxDist, filter, requireLOS=false, nearDist=4.0f)` は `toy::ColliderFilter` で検知対象を指定する。`Character` では `enableVision` または `enableLockOnCombat` が有効なときに `visionFilter` を使ってセンサーを作る。AI の `CanSee` とロックオンの候補選択は同じ検知結果を使う。候補とロック状態は `LockOnController` が管理する。

### Agent と Behavior

`Agent<TPrefab>` は身体と任意の `IBehavior` を所有する。`IAgent` を通じて身体の型に依存せず更新できる。入力・更新・衝突の各フックは [KitBehavior](03-kit-behavior.md) を参照。

### 具体 Prefab

[Character の表示と音](../../../ToyKit/src/KitCharacter/CharacterPresentation.cpp) は、ネームボード、吹き出し、足音、環境音を扱う。ネームボードは本体のスケールに影響されないよう別の Actor に配置し、ActorHandle で追従と破棄を管理する。

`Character` は人間・動物・モンスターに共通の身体。`Projectile` は寿命付きの飛翔体、`StaticObject` は建物などの静止物に使う。[生成例とカメラの切り替え](../../toykit/prefab.md)を参照。

#### `StaticObjectPlacement`（StaticObjectPlacement.h/.cpp）— Scene構築のDesc化の単位

`StaticObjectDesc` + `position`/`rotation` をまとめただけの、これもプリミティブのみの構造体。
Scene 側は「procedural に1体ずつ`new`する」代わりに、この構造体を要素とする
`std::vector<StaticObjectPlacement>`（データ）を組み立てて、
`MakeStaticObjects(app, placements)` に渡すだけで良い（1件だけなら `MakeStaticObject`）。
キャラクターの配置は [Scene の初期化](../../toykit/architecture.md)を参照。

### 移動ユーティリティ

#### `MovementUtil`（MovementUtil.h/.cpp）— Behavior が共有する移動の数式

`Prefab&` を受け取る XZ 平面の移動関数。障害物回避は呼び出し側で判断する。

| 関数 | 用途 |
|---|---|
| `PickRandomDirectionXZ()` | ランダムな単位方向ベクトルを選ぶ（Random Walk/Run 用） |
| `DirectionAwayFromPointXZ(body, point)` | 対象点と反対方向への単位ベクトルを求める（Flee 用） |
| `FaceDirectionXZ(body, dir)` | 指定方向を向く |
| `MoveInDirectionXZ(body, dir, speed, dt)` | 指定方向へ一定速度で前進する（Yは重力任せ） |
| `GetDistanceXZ(body, point)` | 対象点とのXZ距離 |
| `FaceTowardPointXZ(body, point)` | 対象点の方を向く（ToTarget 用） |
| `MoveTowardPointXZ(body, point, speed, dt, stopRange)` | 対象点へ接近する。`stopRange`以内なら止まる |

モデルの正面と `GetForward()` が逆なら `yawOffsetDeg` を 180 度に設定する。視界と移動方向が一致するようにモデルごとに確認する。

### 汎用 Behavior

#### 追跡と逃走の Behavior

`ChaseBehavior` と `FleeBehavior` は `CompositeBehavior` に Action と遷移条件を登録する。
どちらも `SetTarget(Prefab*)` で対象を指定し、`TargetHandle` 経由で参照する。
待機中の検知には身体の視界センサーを使う。移動後に遷移条件を登録順で判定し、次の更新の先頭で状態を切り替える。

| Behavior | Action | 遷移条件 |
|---|---|---|
| [ChaseBehavior](../../../ToyKit/src/KitBehavior/ChaseBehavior.cpp) | Idle、Chase | 視界内で停止距離より遠い対象を追う。停止距離以内に達するか、距離が `loseDistance * loseRangeMultiplier` を超えると待機に戻る。 |
| [FleeBehavior](../../../ToyKit/src/KitBehavior/FleeBehavior.cpp) | Idle、Flee、Observe | 視界内の対象から逃げる。停止距離以内に入るか、距離が `loseDistance` を超えると待機に戻る。停止距離が 0 以下なら近距離での停止は無効。 |

単独の追跡では待機への遷移時に `IdleAction` がクリップを切り替える。戦闘 AI では追跡状態のまま間合いを保つため、`ChaseAction` に待機クリップも渡す。

逃走中は対象に背を向けるため、見失いを距離で判定する。`fleeDurationMax` が正なら、一定時間後に振り返って観察する。
観察時間が過ぎて対象が `resumeFleeDistance` 以内に入り、停止距離の外にいれば逃走を再開する。

[NPC の Behavior 実践ガイド](../../examples/onitaiji-npc.md)に Action と遷移の組み合わせ例がある。

## 関連モジュール

- [KitBehavior](03-kit-behavior.md) が Agent、行動、対象の参照を提供する。
- [KitCharacter](05-kit-character.md) がキャラクター定義から役割に応じた身体と行動を組み立てる。
- [KitObject](06-kit-object.md) が静止物の定義と生成を扱う。
