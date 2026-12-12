# Onitaiji の NPC を作る — Ninja と Bunny の Behavior 実践ガイド

Ninja と Bunny はどちらも `Skirmisher`（`Agent<Humanoid>`）。見た目や当たり判定は
`HumanoidDesc`、行動の順序と判断条件は Behavior、配置と毎フレームの更新は Scene が担当する。

| 作りたいもの | 最初に見る場所 |
|---|---|
| 既存の敵を追加したい | [FieldScene.cpp](../../Game/OniTaiji/Scenes/FieldScene.cpp) の `SpawnCharacters` |
| 見つけたら攻撃する敵 | [Ninja.cpp](../../Game/OniTaiji/Actors/Ninja.cpp) の `MakeNinja` |
| 普段は逃げ、被弾したら反撃する敵 | [Bunny.cpp](../../Game/OniTaiji/Actors/Bunny.cpp) の `MakeBunny` |
| 行動の順番や確率を変えたい | [Skirmisher.cpp](../../Game/OniTaiji/Actors/Skirmisher.cpp) の `AddRoamingPattern` と [CombatBehavior.cpp](../../Game/OniTaiji/Actors/CombatBehavior.cpp) の `CombatBehavior` |
| 新しい動きを作りたい | [IAction.h](../../ToyKit/include/KitBehavior/IAction.h) と [CompositeBehavior.h](../../ToyKit/include/KitBehavior/CompositeBehavior.h) |

## 1. まず既存の NPC を配置する

[FieldScene.h](../../Game/OniTaiji/Scenes/FieldScene.h) の `mNinjas` と `mBunnies` は
`std::unique_ptr<Skirmisher>` を保持する。プレイヤーを生成した後、`SpawnCharacters()` で次のように追加する。
座標は配置例。既存のループに追加すれば、そのリストの更新処理も適用される。

```cpp
mNinjas.push_back(MakeNinja(GetApp(), Vector3(8.0f, 3.0f, 18.0f), &mPlayer->GetBody()));
mBunnies.push_back(MakeBunny(GetApp(), Vector3(-8.0f, 3.0f, 28.0f), &mPlayer->GetBody()));
```

第3引数は行動対象への非所有ポインタ。NPC の更新中は対象の寿命を保証する。
`HasSensorHit()` は視界に対象マスクと一致するものがあるかを判定し、実際に追う相手は `SetTarget()` で指定する。
複数のプレイヤーから攻撃者を選び直す処理は現在の構成にはない。

| Factory の第4引数 | 実際の動き |
|---|---|
| `NinjaBehaviorType::ChaseAttack`（既定） | 発見から戦闘を開始。見失うと待機 |
| `NinjaBehaviorType::Flee` | 徘徊・逃走・観察・帰還。反撃設定なし |
| `BunnyBehaviorType::Flee`（既定） | 徘徊・逃走に被弾後の反撃を追加 |
| 各型の `Chase` | 接近して間合いで止まる。攻撃なし |

## 2. 既存の行動で新しい敵を作る

例として、普段は逃げるが、被弾すると反撃し、傷つくと離脱しやすい「斥候」を作る。
モデルとクリップ番号は Bunny のものを使う。以下は `Game/OniTaiji/Actors/Scout.cpp` に置ける Factory の例。

```cpp
#include "Skirmisher.h"
#include "SkirmisherBehaviorPresets.h"

namespace onitaiji {

std::unique_ptr<Skirmisher> MakeScout(toy::Application* app, const Vector3& position,
                                     toy::kit::Prefab* target)
{
    toy::kit::HumanoidDesc body;
    body.model = "Monsters/Big/Bunny.gltf";
    body.scale = 1.0f;
    body.yawOffsetDeg = 180.0f;
    body.colliderFlags = toy::C_GROUND | toy::C_WALL | toy::C_FOOT
                       | toy::C_HURTBOX | toy::C_ENEMY_TEAM;
    body.maxHp = 30;
    body.candidateTexture = "UI/candidate.png";
    body.lockedTexture = "UI/lockon.png";

    body.enableVision = true;
    body.visionFovDeg = 60.0f;
    body.visionMaxDist = 15.0f;
    body.visionTargetMask = toy::C_PLAYER_TEAM;

    EnableSkirmisherPunch(body);
    SkirmisherBehaviorDesc behavior;
    behavior.roaming = MakeSkirmisherFleeDesc();
    behavior.roaming->moveSpeed = 7.0f;
    behavior.roaming->fleeDurationMax = 1.8f;
    behavior.combat.trigger = CombatTrigger::OnDamage;
    behavior.combat.disengageDistance = 25.0f;
    auto& style = behavior.combat.personality;
    style.retreatChance = 0.65f;
    style.lowHpRetreatChance = 0.95f;
    return MakeSkirmisher(app, position, target, body, behavior);
}

} // namespace onitaiji
```

1. `Scout.h` で `Skirmisher.h` を読み込み、同じ名前空間で `MakeScout` を宣言する。
2. `FieldScene.cpp` で `Scout.h` を読み込む。試すだけなら、上の配置例の `MakeBunny` を `MakeScout` に置き換える。
3. 専用のコンテナに分ける場合は、後述の `updateSkirmisher` をそのリストにも適用する。

[SkirmisherBehaviorDesc](../../Game/OniTaiji/Actors/Skirmisher.h) で次の3点を指定する。

| 設定 | 選び方 | Ninja | Bunny |
|---|---|---|---|
| `roaming` | 省略で待機、`MakeSkirmisherFleeDesc()` で徘徊・逃走 | 待機 | 徘徊・逃走 |
| `combat.trigger` | `None`（既定）、`OnSight`（発見）、`OnDamage`（被弾） | OnSight | OnDamage |
| `combat.personality` | 間合い、速度、各行動の時間、HPによる確率 | 共通の既定値 | 共通の既定値 |

例えば斥候の `trigger` を `OnSight` にすると、徘徊中に相手を発見した時点で追跡を優先する。
`None` なら戦闘用の行動を登録せず、`EnableSkirmisherPunch` も省略できる。
戦闘終了後は `roaming` があれば帰還、なければ待機に戻る。
攻撃クリップは `combat.attackAnim`、判定の大きさやダメージは `HumanoidDesc` で設定する。

**モデルを替えるとき**は、Ninja と Bunny が共有する Death=0、HitReact=2、Idle=3、Punch=8、Run=9、Walk=10 を照合する。
特に `CreateSkirmisher` の被弾・死亡と `AddRoamingPattern` の歩行は番号が固定されている。
異なるクリップ順のモデルを混在させる場合は、この3つも個体の設定として渡せるようにする。
向きは Actor の +Z が前方。見た目が逆向きなら `yawOffsetDeg` を確認する。

## 3. 行動と遷移を組み立てる

`Agent` が Behavior の `OnStart` を呼ぶ時点で初期位置が決まり、`CompositeBehavior` はそこを
`homePosition` として記録する。行動は生成前にすべて登録しておく。
次の例は待機と観察を交互に行う、独立した最小構成。攻撃や被弾の共通処理が必要なら、
この組み立て方を `Skirmisher.cpp` 内で使い、`CreateSkirmisher` に渡す。

```cpp
#include "ToyKit.h"

namespace onitaiji {

std::unique_ptr<toy::kit::IBehavior> MakeLookout(toy::kit::Prefab* target)
{
    using namespace toy::kit;
    enum class State { Wait, Watch };
    auto ai = std::make_unique<CompositeBehavior<State>>(State::Wait);
    ai->SetTarget(target);
    ai->AddAction(State::Wait, std::make_unique<IdleAction>(3, 0.3f));
    ai->AddAction(State::Watch, std::make_unique<ObserveAction>(3, 0.3f, 15.0f), 1.0f, 2.0f);
    ai->AddTransition(State::Wait, State::Watch, [](const ActionContext& ctx)
    {
        return ctx.target && ctx.body.HasSensorHit();
    });
    ai->AddTransition(State::Watch, State::Wait, [](const ActionContext& ctx)
    {
        return !ctx.target || ctx.TargetDistance() > 15.0f || ctx.elapsedTime >= ctx.duration;
    });
    return ai;
}

} // namespace onitaiji
```

- **行動** — `IAction::OnEnter` でモーションや目的地を決め、`OnUpdate` で毎フレーム移動し、`OnExit` で攻撃判定などを後始末する。新しい動きはこの3つのうち必要なものを実装する。
- **時間** — `AddAction` の末尾2引数は秒単位の最小・最大時間。入場ごとに抽選し、`ctx.duration` に入る。時間切れの遷移は明示する。最大時間が0以下なら `duration` は0になる。
- **優先順位** — 行動更新後に登録順で判定し、最初に成立した遷移を次のAI更新の先頭で実行する。対象消失や接近への反応を、通常の時間切れより先に登録する。
- **確率** — `AddChoice(from, first, second, ready, firstChance)` は `ready` が成立したときに一度抽選する。確率は0〜1で指定し、外れたら `second` に移る。
- **割り込み** — `RequestState` は次の更新で入る状態を予約する。同じ状態への予約ではタイマーはリセットされない。通常更新より後の予約が優先される。
- **参照の寿命** — `ActionContext` はコールバック内で使う。Factory のローカル設定値をラムダから使う場合は値でキャプチャする。

| 部品 | 主な役割 |
|---|---|
| [IdleAction・ObserveAction・FleeAction](../../ToyKit/include/KitBehavior/Actions/FleeActions.h) | 入場時に対象を向く、継続して対象を向く、背を向けて逃げる |
| [ChaseAction](../../ToyKit/include/KitBehavior/Actions/ChaseAction.h) | 距離を詰め、間合いでは待機モーションに切り替える |
| [WanderAction・ReturnAction・StrafeAction](../../ToyKit/include/KitBehavior/Actions/MovementActions.h) | 出現位置周辺を歩く、帰還する、相手を中心に回り込む |
| [AttackAction](../../Game/OniTaiji/Actors/CombatBehavior.cpp) | Humanoid の攻撃モーション、移動制限、攻撃コライダーを制御する |

## 4. Ninja と Bunny の判断を追う

### Ninja の戦闘

視界で発見すると追跡を開始する。追跡開始から1秒以上経ち、距離が4m以内なら攻撃を予約する。
次の更新で間合いから外れていた場合は追い直す。攻撃終了時に相手が8mより遠ければ追跡を優先する。

```mermaid
flowchart LR
    A[追跡] -->|間合い内| B[攻撃]
    B -->|相手が遠い| A
    B -->|離脱を選択| C[1.5秒離脱]
    B -->|横移動を選択| D[0.8秒横移動]
    C --> E[1秒観察]
    E -->|60%| D
    E -->|40%| A
    D --> A
```

離脱確率は通常55%、HPが40%以下なら90%。戦闘終了距離 `combat.disengageDistance` は Ninja が 37.5m、Bunny が 30m。
[戦闘設定の既定値](../../Game/OniTaiji/Actors/CombatBehaviorDesc.h) と [Ninja の上書き値](../../Game/OniTaiji/Actors/Ninja.cpp) を合わせて確認する。

### Bunny の逃走と反撃

| 場面 | 判断 |
|---|---|
| 平常時 | 1〜2秒待機し、出現位置から半径3mの円周上に目的地を選び、2〜3秒かけて歩く |
| 待機・徘徊中に発見 | 4m以内なら停止。4m超〜10mなら逃走。10m超では即逃走が通常70%、負傷時95%。残りは0.5〜1秒警戒 |
| 逃走後 | 1〜2.5秒走って振り返る。0.5〜2秒の観察後、4m超〜10mなら再逃走、15m超なら帰還。帰路で15m以内になると再び観察 |
| HPが減って生存 | その個体だけが `RequestState(Chase)` を予約。被弾から復帰した後、視界判定を待たず戦闘に入る |
| 戦闘中に30m以上離れる | `Return` を経由して元の場所へ戻る。次に発見したときは再び逃走型として判断する |

逃走速度や停止距離は [SkirmisherBehaviorPresets.h](../../Game/OniTaiji/Actors/SkirmisherBehaviorPresets.h)、
警戒確率や帰還の距離は `AddRoamingPattern`、反撃開始時の装備・戦闘設定は `MakeBunny` で調整する。
Noriko は [FleeBehavior](../../ToyKit/src/KitBehavior/FleeBehavior.cpp) を直接使用している。

## 5. 被弾時の更新と動作確認

`CreateSkirmisher` は `OnDamaged()` を購読し、攻撃判定を閉じて HitReact または Death を再生する。
続いて0.08秒のヒットストップ、0.15秒で1.2mのノックバックを設定する。
`maxHp = 0` のキャラクターでは HP が減らず、この通知も発生しない。

[FieldScene.cpp](../../Game/OniTaiji/Scenes/FieldScene.cpp) の `updateSkirmisher` では次の条件で AI を進める。

```cpp
const auto& body = agent.GetBody();
if (!body.IsDefeated() && body.IsMovable() && !body.IsPlayingAnimationOnce())
{
    agent.Update(deltaTime);
}
```

AI の更新を止めている間も Actor 側でモーションとノックバックが進む。
死亡時は `PlayAnimationOnce(0, -1)` で最終姿勢を保つため、`IsDefeated()` の判定も必要になる。

| 確認する操作 | 期待する結果・見直す箇所 |
|---|---|
| 正面から近づく | 発見後に動く。反応しなければ `enableVision`、チームマスク、向き、対象の生存期間を確認 |
| Bunny を1体だけ攻撃する | 被弾した個体だけが追跡を始める。反撃しなければ `maxHp`、`C_HURTBOX`、`combat.trigger` の指定を確認 |
| 攻撃の直前に離れる | 間合い外なら追い直す。近づいても攻撃できなければ本体同士が押し合う距離と `attackRange` を比較 |
| HPを0にする | 死亡モーション後に移動を再開しない。上書きされる場合は Scene の更新条件を確認 |

関連資料は [プレイヤーの作り方](ToyKit_OnitaijiPlayer_Character_Manual.md) と [Signal のイベント一覧](ToyKit_KitPrefab_KitSignal_Reference.md)。
