# KitPrefab / KitSignal クラスリファレンス（ToyKit）

`ToyKit/include/KitPrefab/` と `ToyKit/include/KitSignal/` に置かれている各クラスの役割一覧。
使い方の手順は [prefab.md](../../toykit/prefab.md) を参照。

---

## KitSignal — Prefab⇔Game Logic 間の通知の仕組み

Prefab は「起きた事実」だけを通知し、それをどう解釈するかは常に Game Logic 側が決める、という
設計方針を支える最小限の基盤。この2ファイルに実処理ロジックは一切なく、型と配線だけを提供する。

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
| `PlayModeEvent` | `bool locked` | `Humanoid` のロックオン索敵がターゲットを Free⇔Locked（ロック中）へ切り替えた（立ち上がり/立ち下がりの瞬間だけ発火） |
| `AttackReceivedEvent` | `attacker`, `position`, `attackDamage` | 被弾側の `OnAttackReceived()`。敵の攻撃との接触開始時に HP 適用前の攻撃値を通知。HP 未設定でも発火する |
| `DamageEvent` | `amount`, `remainingHp`, `hitDirection`, `attacker` | 被弾側の `OnDamaged()`。HP の減少量、残り HP、攻撃者から被弾者への水平方向を通知。方向不明時はゼロベクトル。`attacker` は攻撃者の `TargetHandle`。飛び道具は `Projectile::SetShooter()` で登録した発射者を返し、直接の `TakeDamage` では空 |
| `AttackHitEvent` | `target`, `position`, `damage`, `remainingHp` | 攻撃側の `OnAttackHit()`。Humanoid の攻撃コライダーで相手の HP を減らしたときに実ダメージと相手の残り HP を通知 |

`attacker` と `target` は通知中のみ参照する `toy::Actor*`。`position` は両コライダーのワールド AABB が重なる領域の中心を使った近似位置（`Vector3`）。
[OnitaijiPlayer 実践マニュアルの 3-4 節](../../examples/onitaiji-player.md#3-4-命中被弾の-signal-と-slot) に Slot の接続例と通知順を示す。

新しい Signal ペイロードが必要になったら、既存のイベントと同じ形（意味づけを含まないプレーンな事実データ）で
同じ `KitSignal/Events.h` に足すか、あるいは `CastMagicEvent`（`Hero.h`）のように
ゲーム側ヘッダにローカルに置く（Scene連携用の一回性イベントは ToyKit に昇格させない）。

`PlayModeEvent` は「事実データの設計自体が Prefab にどこまで知識を持たせるかの選択になる」という
好例：当初案は `CameraSwitchEvent{ toy::CameraComponent* camera }`（どのカメラに切り替えるべきかまで
Humanoid が決めて渡す）だったが、それだと Humanoid が「カメラ切換え」という概念自体を知ってしまう。
最終的に `bool locked` という純粋な事実のみに絞り、「ロックしたら Follow カメラ、していなければ Orbit
カメラ」という**対応付け自体を Game Logic 側（`PlayerControlBehavior`/`HeroControlBehavior`）に移した**
（詳細は Humanoid の項を参照）。

---

## KitPrefab — 体（Prefab）と行動（Behavior）

### 基盤クラス

#### `Prefab`（Prefab.h / Prefab.cpp）— 全 Prefab の基底

- 内部に `toy::Actor` を1つ持つが、**外からは一切見せない**。
  `detail::PrefabActorAdapter`（Prefab.cpp 内に閉じた非公開クラス）が実体の `toy::Actor` で、
  `UpdateActor()` から `Prefab::TickFromActor()` を呼び返すだけの薄いブリッジ。
  - `Prefab` 破棄時に `ClearOwner()` で逆参照を断ってから `DestroyActor()` する
    （Dead マーク後も同フレーム内でもう一度 `UpdateActor()` が呼ばれうるため、
    先に参照を切らないと解放済みメモリへアクセスする）。
- 提供する共通 Interface: `SetPosition/GetPosition`, `SetRotation/GetRotation`, `SetScale/GetScale`,
  `GetWorldTransform`, `GetForward`。
- 派生クラスが実装する純粋仮想 Interface: `SetVisible`, `SetCollisionEnabled`,
  `PlayAnimation(int)`, `PlayAnimationBlend(int, float)`。
- 提供する Signal: `OnCollision()`, `OnGrounded()`（`TickFromActor` の中で毎フレーム自動検出・Emit）。
- `HasSensor()` はセンサーの有無、`CanSee(target)` は指定した Prefab の有効なコライダーが最新の検知結果に含まれるかを返す。
- 公開の視界クエリ: `HasSensorHit()` — `SetupSensor()` 済みなら、`targetMask` に該当するコライダーが
  視野角/距離（+任意でLOS）内にあるかどうかを返す（無ければ常に false）。中身は Humanoid の
  ロックオン索敵と同じ `toy::SensorComponent`。Behavior 側からは `Prefab&` 越しにこれを呼ぶだけでよい。
- 派生クラスが使う protected ヘルパー:
  - `TrackCollider` / `TrackGravity` — 登録すると毎フレームの Signal 自動検出対象になる。
  - `SetupNameBoard` — 頭上の名前ビルボード（追従する別Actorを内部生成）。
  - `SetupTargetSprites` — ロックオン候補/ロック中の足元スプライト（`TrackCollider` 済み前提）。
  - `SetupAmbientSound` — 常時ループする3Dサウンド（唸り声等）。
  - `SetupSpeechText` — 本体に直接つく常時表示テキート（吹き出し等）。
  - `SetupSensor(fovDeg, maxDist, targetMask, requireLOS=false, nearDist=4, updateTargetState=false)` — 視界センサーを1個だけ作る。
    `Creature` は `enableVision`、`Humanoid` は `enableVision` または `enableLockOnCombat` が有効なら呼び出す。
    両方を有効にしても検知範囲と対象マスクは共通。AI は `CanSee(*target)`、ロックオン候補の選択は
    `GetSensorHits()` で同じ検知結果を使う。退場完了後は空の結果を返す。
    `enableLockOnCombat` が有効な Humanoid のみ標準で `updateTargetState` を有効にする。
    AI の視界に入ったり視界から外れたりしても、プレイヤーの候補・ロック表示は変化しない。
    候補の並べ替えとロック解除は `Humanoid` が担当する。
    設定は `visionFovDeg`、`visionMaxDist`、`visionNearDist`、`visionTargetMask`、`visionRequireLOS` に統一した。
    旧ロックオン用の `sensorFovDeg`、`sensorMaxDist`、`sensorNearOverrideDist` は順に先頭3項目に移し、
    ロックオン対象には `visionTargetMask = toy::C_ENEMY_TEAM | toy::C_HURTBOX` を指定する。
  - `OnUpdate(float)` — 派生 Prefab 固有の毎フレーム処理（仮想、既定は何もしない）。
- ゲーム的な意味（HP・AI等）は一切持たない。装飾ヘルパーは呼ばなければ生成コストゼロ。

#### `IBehavior`（IBehavior.h）— Prefab に後付けできる行動インターフェース

```cpp
class IBehavior
{
    virtual void OnStart(Prefab& body);
    virtual void OnUpdate(Prefab& body, float deltaTime);
    virtual void OnInput(Prefab& body, const toy::InputState& state);
    virtual void OnCollision(Prefab& body, const CollisionEvent& event);
};
```

- 全フック既定は空実装。使うものだけ override すればよい。
- Prefab の型を新設せずに、同じ体（Humanoid等）を使う複数キャラの「行動だけ」を差し替えるための仕組み。
- 1体しかいない・複雑な一回性の処理は無理に `IBehavior` 化せず専用 Game Logic クラスでもよい
  （`Hero`/`OnitaijiPlayer` はこの形で `IBehavior` を使っている＝両立する）。

#### `Agent<TPrefab>`（Agent.h）— Prefab + IBehavior を束ねる汎用ラッパー

```cpp
template<class TPrefab>
class Agent
{
    Agent(Application* app, unique_ptr<IBehavior> behavior, Args&&... args); // TPrefab(app, args...) を構築
    void Update(float deltaTime);              // → mBehavior->OnUpdate
    void ProcessInput(const InputState& state); // → mBehavior->OnInput
    TPrefab& GetBody();
    IBehavior* GetBehavior();                   // Signal購読等で具体的なBehavior型に触りたい場合のみ使う
};
```

- コンストラクタで `mBody.OnCollision()` を自動的に `mBehavior->OnCollision` へ配線し、`OnStart` を1回呼ぶ。
- OniTaiji の Noriko は `NPC`（`Agent<Creature>`）、戦闘する敵は `Skirmisher`（`Agent<Humanoid>`）の型エイリアスを使う。
- `GetBehavior()` は普段は不要。`Hero` のように Behavior の Signal を外部（Scene）から購読する必要があるときだけ、
  派生クラス側に `GetControlBehavior()` のような型付きアクセサを追加して使う。

### 具体 Prefab（体の種類）

| クラス | Desc | 特徴 |
|---|---|---|
| `Creature`（Creature.h/.cpp） | `CreatureDesc` | 4足・簡易骨格アニメ動体。`SkeletalMeshComponent`+`ColliderComponent`+重力。`PlayAnimation`/`PlayAnimationBlend` 実装あり。 |
| `Humanoid`（Humanoid.h/.cpp） | `HumanoidDesc` | 二足歩行キャラ。Player/NPC を型で分けない共通クラス。`enableLockOnCombat` で以下を丸ごとON/OFF：Free/Locked切換え、索敵（`SensorComponent`）、ロックオン選択/解除、足音自動再生。ジャンプ・移動判定・`PlayAnimationOnce`（1回再生して指定クリップへ戻る）・`SetMovable`（攻撃中などの移動ロック）を提供。 |
| `Projectile`（Projectile.h/.cpp） | `ProjectileDesc` | パーティクル+ポイントライトのみの一時エフェクト。コライダー・アニメーションは持たない（no-op実装）。`IsExpired()`で寿命切れを外部に伝えるだけで、破棄判断はGame Logic/Scene側。 |
| `StaticObject`（StaticObject.h/.cpp） | `StaticObjectDesc` | メッシュ+コライダー（+任意で重力）のみ。行動ロジックなし。建物・岩・家具・障害物用。 |

各 Desc（`CreatureDesc`/`HumanoidDesc`/`ProjectileDesc`/`StaticObjectDesc`）はプリミティブ型のみで構成される
「構築情報」構造体（JSON化を見据えた形、実行時参照は持たない）。

#### `Humanoid` のカメラ切換え —「事実の通知」と「実行」の分離

`Humanoid` は `enableLockOnCombat` 時、`OrbitCameraComponent`（Free時）と `FollowCameraComponent`
（Locked時）の2つを自前で生成・保有する（`Actor::CreateComponent` を呼べるのは Prefab 側だけなので、
Component の所有自体は Humanoid から動かせない）。しかし、**どちらを `CameraManager::SetActiveCamera()`
で実際にアクティブにするかは Humanoid 自身では判断・実行しない**——Player/NPC 共通の Prefab に
「カメラ切換え」という概念そのものを持たせないため。

- `Humanoid::OnPlayModeChanged()` — `Signal<PlayModeEvent>`。Free⇔Locked が切り替わった事実のみを通知。
- `Humanoid::GetOrbitCamera()` / `GetFollowCamera()` — Game Logic がカメラ切換えを判断する際に使う、
  Humanoid が所有する Component への読み取り専用アクセス。

Game Logic（`PlayerControlBehavior`/`HeroControlBehavior`）側が `OnStart` で `OnPlayModeChanged()` を
`Connect` し、`e.locked ? GetFollowCamera() : GetOrbitCamera()` を選んで `SetActiveCamera()` を呼ぶ、
という形で実際の切換えを行う（`OnitaijiPlayer.cpp`/`Hero.cpp` 参照）。この形にしたことで、例えば「戦闘用の
ロックはカメラそのまま・会話用のロックは Follow に切り替える」のような、Humanoid が関知しない文脈での
カメラ制御も Game Logic 側だけの変更で実現できる。

#### `StaticObjectPlacement`（StaticObjectPlacement.h/.cpp）— Scene構築のDesc化の単位

`StaticObjectDesc` + `position`/`rotation` をまとめただけの、これもプリミティブのみの構造体。
Scene 側は「procedural に1体ずつ`new`する」代わりに、この構造体を要素とする
`std::vector<StaticObjectPlacement>`（データ）を組み立てて、
`MakeStaticObjects(app, placements)` に渡すだけで良い（1件だけなら `MakeStaticObject`）。
`FieldScene`/`OutdoorScene` のレンガ・島・家の配置がこの形になっている
（[prefab.md](../../toykit/prefab.md) 参照）。Creature/Humanoid の配置はまだこの形に
なっていない——`target`（追跡/逃走対象への実行時ポインタ）を伴うため、名前解決の仕組みを
先に設計する必要があり、意図的に後回しにしている。

### 移動ユーティリティ

#### `MovementUtil`（MovementUtil.h/.cpp）— Behavior が共有する移動の数式

`IBehavior` ではなく、`Prefab&` を受け取るだけの素の free function 群。Walk/Run は速度（+アニメ）の
パラメータ違い、Random/ToTarget は「向かう先の点」の決め方の違いでしかないという整理のもとに、
`ChaseBehavior`/`FollowBehavior`（Stan）/`IdleWalkBehavior`（Noriko）で3重に重複していた移動の数式を
1箇所へ集約したもの。壁避け等は行わない（呼び出し側の Behavior が必要なら判断する）。

| 関数 | 用途 |
|---|---|
| `PickRandomDirectionXZ()` | ランダムな単位方向ベクトルを選ぶ（Random Walk/Run 用） |
| `DirectionAwayFromPointXZ(body, point)` | 対象点と反対方向への単位ベクトルを求める（Flee 用） |
| `FaceDirectionXZ(body, dir)` | 指定方向を向く |
| `MoveInDirectionXZ(body, dir, speed, dt)` | 指定方向へ一定速度で前進する（Yは重力任せ） |
| `GetDistanceXZ(body, point)` | 対象点とのXZ距離 |
| `FaceTowardPointXZ(body, point)` | 対象点の方を向く（ToTarget 用） |
| `MoveTowardPointXZ(body, point, speed, dt, stopRange)` | 対象点へ接近する。`stopRange`以内なら止まる |

**モデルの前方向の規約:** キャラクターモデルは Blender で正面を向けてモデリング・エクスポート
したものをそのまま使っている。この前方向は `toy::Actor::GetForward()`
（`Vector3::Transform(Vector3::UnitZ, mRotation)`、ローカル+Z）とは逆向き（ローカル-Z）になる。
`SensorComponent` の視界コーン（`q.forward = GetOwner()->GetForward()`）や `MovementUtil` の
`Face*`系関数はすべて「`GetForward()` = 見た目の正面」を前提に書かれているため、**新しい
Creature/Humanoid の Desc には必ず `yawOffsetDeg = 180.0f` を設定し、見た目をエンジン側の
前方向規約に合わせること**（`Noriko`/`Wolf`/`Shiro`/`Ninja` はすべてこの規約で統一済み）。

以前は `FaceDirectionXZ`（Flee系）と `FaceTowardPointXZ`（Chase系）とで回転角の符号を逆に
実装し、Behavior側で見た目のズレを吸収していた時期があったが、これは「センサーの向きだけ
GetForward()のまま＝見た目と食い違う」というバグの温床だった。現在は `yawOffsetDeg=180` を
モデル側の標準補正とし、`FaceDirectionXZ`/`FaceTowardPointXZ` はどちらも同じ規約
（引数の方向がそのまま `GetForward()` になる）で統一されている。**見た目の向きがおかしいときは
Behavior側の符号をいじって帳尻を合わせるのではなく、まず Desc の `yawOffsetDeg` を疑うこと。**

### 汎用 Behavior

#### `ChaseBehavior`（ChaseBehavior.h/.cpp） + `ChaseBehaviorDesc`

- 索敵→追跡の汎用AI。`IBehavior` 実装。内部の移動計算は `MovementUtil` に委譲している。
- `SetTarget(Prefab*)` でターゲットを設定（位置だけを `Prefab` Interface 越しに参照、型を問わない）。
- `KitStateMachine<State>`（`Idle`/`Chase`）で状態管理。
  - Idle→Chase: body の `CanSee(*target)`（視界。body 側で `enableVision` が必要）が true、かつ
    `stopRange` より離れている場合。`stopRange` のガードが無いと、Chase→Idle
    （下記）で近づきすぎて Idle に戻った直後、まだ視界に入ったままなので即座に
    Chase に戻ってしまい、Idle⇔Chase を毎フレーム往復する。
  - Chase→Idle: `stopRange` 以内に近づいた（＝とりあえず待機。Attack相当は未実装）か、
    `loseDistance * loseRangeMultiplier` より離れて見失った場合（こちらは既存のまま距離判定。
    Chase中はターゲットの方を向き続けるので視界で見失うことはほぼ無いが、あえて
    センサー化はしていない＝要求されていない変更はしない、という方針）。検知（Idle→Chase）は
    body側の視界センサーが担当するため、`loseDistance` は検知距離ではなく見失い判定専用
    （検知距離を変えたいときは `HumanoidDesc`/`CreatureDesc` の `visionMaxDist` を変える）。
- 状態遷移の入口でのみ `PlayAnimationBlend(idleAnim/chaseAnim, animBlendSec)` を呼ぶ。
- `Wolf`/`Shiro`/`Ninja`（Chase選択時）はこの1つの `ChaseBehavior` を Desc の値違いだけで
  共有している（挙動を変えるときは全員に影響する）。

`toy::kit::FleeBehavior`（元は Noriko 専用のローカル実装だったが、Ninja が2人目の利用者に
なった時点で ToyKit 側へ昇格。`CanSee(*target)` で検知・距離で見失う。ChaseBehaviorの「逆」）や
`FollowBehavior`（Stan、ToTarget のみ・索敵/見失いなし）も同じ `MovementUtil` を使っている
（[prefab.md](../../toykit/prefab.md) 参照）。

Onitaiji の Cactoro と Bunny は `CompositeBehavior` で複数の `IAction` を組み合わせる。
`AddTransition`、`AddChoice`、`RequestState` の使い方と、ゲーム固有の `AttackAction` を組み込む例は
[NPC の Behavior 実践ガイド](../../examples/onitaiji-npc.md) を参照。


---

## 依存関係の向き

```
KitSignal（Signal / Events）
      ↑
KitPrefab/Prefab ← Creature / Humanoid / Projectile / StaticObject
      ↑
KitPrefab/IBehavior ← ChaseBehavior（ToyKit汎用） / ゲーム側ローカルBehavior（PlayerControlBehavior等）
      ↑
KitPrefab/Agent<TPrefab>  ← ゲーム側 Game Logic クラス（Wolf/Noriko/OnitaijiPlayer/Hero等）
```

`KitSignal` は他の何にも依存しない最下層。`Prefab` は `KitSignal` にのみ依存し `IBehavior`/`Agent` を知らない。
`IBehavior`/`Agent` は `Prefab` を介してのみ体を操作し、具体 Prefab 型（`Humanoid`等）には依存しない
（必要なら呼び出し側で `static_cast` する）。
