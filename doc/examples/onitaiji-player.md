# OnitaijiPlayer を題材にした Prefab / IBehavior キャラ作り実践マニュアル

パターン別のカタログは [prefab.md](../toykit/prefab.md) にまとまっている。
本ドキュメントはそれを前提に、実際にリポジトリに存在する **`OnitaijiPlayer`（`Game/OniTaiji/Actors/OnitaijiPlayer.h/.cpp`）
1体だけ**を題材にして、Prefab と IBehavior がどう組み合わさって1体のキャラになっているかを
最初から最後まで通しで読めるようにしたもの。「自分でキャラを1体作る」実習を想定した構成。

対象読者: ToyKit を初めて触る／Prefab と IBehavior の役割分担がまだ曖昧な人。

---

## 1. OnitaijiPlayer は何でできているか（全体図）

```
OnitaijiPlayer（型は toy::kit::Agent<toy::kit::Character>）
  ├─ Character … 身体、移動、判定、ロックオン候補の管理
  └─ PlayerControlBehavior … 入力、技、死亡演出、MP、HUD
```

専用のプレイヤー型は作らず、ToyKit の Player をそのまま使う。生成は [CreatePlayer](../../ToyKit/src/KitCharacter/Player.cpp) を通し、ゲーム専用の `PlayerControlBehavior` は、クラス宣言を同じヘッダに、実装を [OnitaijiPlayer.cpp](../../Game/OniTaiji/Actors/OnitaijiPlayer.cpp) に置く。

移動入力は Character の MoveComponent が受け取る。PlayerControlBehavior はボタン入力に合わせてモーションを再生し、ロックオンや対象切り替えを Character に依頼する。

---

## 2. Toby の JSON から身体を作る

[Character Designer](../../tools/CharacterDesigner/README.md) の一覧で [Toby](../../Game/OniTaiji/Assets/Studio/Characters/Toby.json) を開く。変更後は **Save** で `Assets/Studio/Characters/Toby.json` に保存する。ファイル名と ID は `Toby` にそろえる。

| 設定場所 | 項目 |
|---|---|
| Character / Appearance | モデル、スケール、向き、名前、フォント、名前の高さ・色・HP 表示 |
| Collider | 本体と近接攻撃の判定位置・大きさ |
| Sensor | ロックオンの視野角、最大距離、全方向の検知半径、遮蔽判定 |
| Parameters | 最大 HP と近接攻撃のダメージ |
| Animation | Player 用の待機、移動、ジャンプ、ロック中の移動、攻撃、被弾、死亡 |
| Parameters / Player | ロックオンの有効化、解除距離、見失い猶予 |

`MakePlayerDesc` が `MakeCharacterDesc` にプレイヤーチーム、移動、カメラ、対象の絞り込みを加える。Toby は視野角60度、最大距離40、近距離20、解除距離35、見失い猶予0.7秒。足音は Toby.json の `footstepSound` で指定する。

`player.motions` の基本クリップをゲームでも利用する。被弾後の処理はゲーム側で決め、回復と火球には Toby 専用の Spin と Stab を使う。Designer では標準操作をテストできる。

---

## 3. 「行動」を作る：`IBehavior`

`IBehavior` は4つのフックだけを持つ最小のインターフェース（[IBehavior.h:24-40](../../ToyKit/include/KitBehavior/IBehavior.h)）。
OnitaijiPlayer は `OnStart`、`OnInput`、`OnUpdate` を使う。

| フック | 呼ばれるタイミング | OnitaijiPlayerでの使い道 |
|---|---|---|
| `OnStart(Prefab&)` | Agent生成直後に1回 | 初期姿勢とHUDを設定し、命中・被弾のSignalを購読する |
| `OnUpdate(Prefab&, dt)` | 毎フレーム | 魔法・回復、MP 管理、HUD 更新 |
| `OnInput(Prefab&, InputState&)` | 入力がある時 | ボタン入力→アニメーション選択・ロックオン操作・攻撃 |
| `OnCollision(Prefab&, CollisionEvent&)` | 衝突検知時 | **使わない**（攻撃判定はCharacter内部の共通コードが処理） |

### 3-1. 初期化とカメラ切り替え

`PlayerControlBehavior::OnStart` は待機モーションと HUD を初期化し、命中、被弾、HP 減少、攻撃判定開始の通知を購読する。カメラの切り替えは標準プレイヤーと共通。`CreatePlayer` が `OnPlayModeChanged` を購読し、ロック時は Follow、解除時は Orbit を有効にする。

### 3-2. `OnInput`：ボタン入力をアニメーション・アクションに変換する

[OnitaijiPlayer.cpp](../../Game/OniTaiji/Actors/OnitaijiPlayer.cpp)
```cpp
void OnInput(toy::kit::Prefab& /*body*/, const toy::InputState& state) override
{
    const int moveMotion = mBody->IsTargetLocked() ? mMotions.lockOnMove : mMotions.run;
    UpdateMovementAnimation(state, moveMotion);

    SelectTarget(state);

    if (state.IsButtonDown(toy::GameButton::L2))
    {
        InputAttack(state);
    }

    if (state.IsButtonPressed(toy::GameButton::B) && !state.IsButtonDown(toy::GameButton::L2))
    {
        mBody->ReleaseTarget();
    }
}
```

ここで呼んでいる `mBody->IsTargetLocked()` / `SelectPrevTarget()` / `SelectNextTarget()` /
`ReleaseTarget()` はすべて **Character が既に持っている機能**（[Character.h:62-68](../../ToyKit/include/KitPrefab/Character.h)）。
IBehavior はこれらを「いつ呼ぶか」（＝どのボタンに割り当てるか）を決めるだけで、
ロックオン選択のアルゴリズム自体は書かない。

入力割り当ての一覧（[OnitaijiPlayer.cpp](../../Game/OniTaiji/Actors/OnitaijiPlayer.cpp) 全体から抽出）:

| 入力 | 処理 |
|---|---|
| スティック移動 | Character内部のMoveComponentが自動処理（IBehaviorは関与しない） |
| `L1` / `R1` | `SelectPrevTarget()` / `SelectNextTarget()`（ロックオン対象の切換え） |
| `B`（`L2`を押していない時） | `ReleaseTarget()`（ロックオン解除） |
| `A` | `Jump()` + ジャンプアニメーション |
| `L2` を押しながら `B`/`X`/`Y` | 近接攻撃 / 回復 / 火球 |

### 3-3. 攻撃処理の内訳

[PlayerControlBehavior::InputAttack](../../Game/OniTaiji/Actors/OnitaijiPlayer.cpp) は、ロックオン中かつ移動可能なときに、技ごとの判定区間を `PlayAttack` に渡す。

```cpp
// B ボタンで Slash を再生する場合
mBody->PlayAttack(mMotions.attack, mMotions.idle, { 0.30f, 0.55f, 3.0f, 2.5f });
```

Slash の攻撃判定は再生進捗が 30% 以上、55% 未満の間だけ有効になる。
入力時の相手の位置を基準に、判定開始までに最大 2.5m 踏み込む。目標の間合いは 3m で、相手の当たり判定に応じて短くなる。判定終了後は元の位置へ戻る。壁に当たると移動を打ち切る。

### 3-4. 命中・被弾の Signal と Slot

`Character` が発行する通知が **Signal**、`Connect` で登録する受け取り関数が **Slot**。
プレイヤーは [PlayerControlBehavior::OnStart](../../Game/OniTaiji/Actors/OnitaijiPlayer.cpp) で、自分の体に対して次の2つを一度だけ接続する。

```cpp
mBody->OnAttackHit().Connect([this](const toy::kit::AttackHitEvent& hit)
{
    HandleAttackHit(hit);
});
mBody->OnAttackReceived().Connect(HandleAttackReceived);
```

| 拾いたい瞬間 | Signal | Slot と受け取る情報 |
|---|---|---|
| 自分の攻撃で相手の HP が減った | `OnAttackHit()` | `HandleAttackHit` が相手、命中位置、実ダメージ、相手の残り HP を受け取る |
| 相手の攻撃が自分に触れた | `OnAttackReceived()` | `HandleAttackReceived` が攻撃者、命中位置、HP 適用前の攻撃値を受け取る |
| 自分の HP が減った | `OnDamaged()` | 残り HP が 0 になると `PlayerControlBehavior` が死亡モーションを開始し、`FieldSceneBase` が `PlayerDeath` を発火する |

**プレイヤーが Cactoro に攻撃した場合**、[Character::HandleCollision](../../ToyKit/src/KitPrefab/Character.cpp) は Cactoro の `OnAttackReceived()`、HP 減少時に Cactoro の `OnDamaged()`、続いてプレイヤーの `OnAttackHit()` の順で通知する。
同じ攻撃コライダーが接触し続ける間は初回だけ処理し、離れて再接触すると再び処理する。

**Cactoro がプレイヤーに攻撃した場合**、プレイヤーの `OnAttackReceived()` に続いて、HP が減ると `OnDamaged()` が発火する。
[FieldSceneBase](../../Game/OniTaiji/Scenes/FieldSceneBase.cpp) は Field と Snow の主人公に一度だけ発火するトリガーを付ける。死亡時は自動復活せず、死亡モーションの開始とともに `RequestChange("Title")` で遷移を予約する。
`HandleAttackHit` は命中時に `Hero/Attack.wav` を再生する。被弾演出は `HandleAttackReceived` に追加できる。両 Slot はデバッグビルドでログを出力する。

各イベントのフィールドは [KitSignal リファレンス](../reference/toykit/prefab-signal.md) を参照。

---

## 4. 組み立てる：Factory 関数

[OnitaijiPlayer.cpp](../../Game/OniTaiji/Actors/OnitaijiPlayer.cpp)
```cpp
std::unique_ptr<toy::kit::Agent<toy::kit::Character>> MakeOnitaijiPlayer(toy::Application* app, toy::kit::HudBindings& hud)
{
    const auto loaded = toy::kit::character::LoadCharacter(*app, "Studio/Characters/Toby.json");
    if (!loaded || !loaded->hasCombat) return nullptr;

    auto player = CreatePlayer(*loaded, app, Vector3(0, 30, 0),
        [app, &hud](const toy::kit::character::PlayerControlDesc& control, toy::kit::CharacterDesc&)
        {
            return std::make_unique<PlayerControlBehavior>(app, control.motions, hud);
        });
    player->GetBody().SetRotation(Quaternion(Vector3::UnitY, Math::ToRadians(180.0f)));
    return player;
}
```

生成関数が返す Behavior を `MakeAgent` に渡す。初期位置を設定した後で `OnStart` が呼ばれる。シーン側に配置情報があれば、生成後に位置と向きを上書きする。

---

## 5. Scene に登録する

OnitaijiPlayer はどこかに置いておくだけでは動かない。Scene が毎フレーム明示的に
`ProcessInput()` / `Update()` を呼ぶ必要がある。

草原と雪原では [FieldSceneBase.h](../../Game/OniTaiji/Scenes/FieldSceneBase.h) が Player を所有する。
各シーンの `DefineWorld()` の後、ToyKit が地形と配置を自動で読み込む。

- 草原は [Field/Layout.json](../../Game/OniTaiji/Assets/Studio/Scenes/Field/Layout.json)
- 雪原は [Snow/Layout.json](../../Game/OniTaiji/Assets/Studio/Scenes/Snow/Layout.json)

`player.position` はワールド座標、`player.yaw` は度数法で指定する。

```json
{ "player": { "position": [0, 30, 0], "yaw": 180 } }
```

[FieldSceneBase.cpp](../../Game/OniTaiji/Scenes/FieldSceneBase.cpp) の `SpawnCharacters()` は
`MakeOnitaijiPlayer(GetApp(), Hud())` で Player を生成し、配置と移動範囲を適用する。
読み込みに失敗した場合や `combat` がない場合は、ログを出して NPC と敵の生成を見送り、タイトルへ戻る。
生成に成功したら Noriko と敵に `&mPlayer->GetBody()` を渡す。追跡・逃走の対象が先に破棄されないよう、
Player を NPC と敵より先にメンバー宣言している。

入力は `FieldSceneBase::ProcessInput()` から Player に渡す。
各シーンの `Update()` が Player を更新し、その後に ToyKit が NPC、仲間、敵を更新する。

---

## 6. OnitaijiPlayer を題材にした演習：自分でキャラを1体作ってみる

ここまでの構造を理解したら、同じ形をなぞって新しいキャラを作ってみるのが最短の習熟ルート。
以下は「OnitaijiPlayerとよく似た、操作可能な2人目のキャラ」を作る想定の手順
（[標準プレイヤーの生成例](../toykit/prefab.md#6-パターンd-プレイヤーを操作する)も参照）。

1. 人間も動物も身体には `Character` を使う。
2. Character Designer で定義を保存し、`LoadCharacter` と `CreatePlayer` で標準操作を試す。
3. **`IBehavior` を作る**: `PlayerControlBehavior` をコピーして、
   - `OnStart` で待機モーションや命中通知を初期化
   - `OnInput` でボタン割り当てを決める（アニメーションIDだけ、そのキャラのモデルに合わせて変更）
   を書く。`OnitaijiPlayer` は宣言を `.h`、実装を `.cpp` に分けている。
   Scene側からこのBehaviorの中身に触る必要がなければ、`.cpp` の無名namespace内にまとめてもよい。
4. **Factory関数を書く**: `MakeXxx(app)` で `Agent<Character>` を組み立て、初期位置/向きを設定する。
5. **Scene に登録する**: `unique_ptr` メンバを追加し、`SpawnCharacters()`で生成、
   `ProcessInput()`/`Update()` で呼び出す。
6. **ビルドして警告ゼロを確認する。**

**確認ポイント（詰まりやすい箇所）:**
- Character を直接作る場合は、移動とカメラに `enablePlayerControl` か `enableLockOnCombat` が必要。`CreatePlayer` はロックオン無効時にも移動とカメラを有効にする。
- `PlayAttack` は攻撃中の移動制限と判定の開閉を行う。
- 移動アニメーションが再生されない場合は `IsMovable()` が false のまま返り続けていないか
  （`UpdateMovableRecovery()` に任せていて、自分で `SetMovable(true)` に戻す処理を書いていないか）を疑う。

---

## 7. 敵との対比で理解を固める

OnitaijiPlayer の理解を、同じ `Character` を使う 敵（`CombatBehavior` 適用のCactoro）と対比すると
「Prefab（体）は共有し、IBehavior（行動）だけが違う」という設計方針がより明確になる。

| 観点 | OnitaijiPlayer（`PlayerControlBehavior`） | 敵（`CombatBehavior`、[CombatBehavior.h](../../ToyKit/include/KitCharacter/CombatBehavior.h)） |
|---|---|---|
| 体 | `Character`（`enableLockOnCombat=true`） | `Character`（`enableLockOnCombat=false`、`enableVision=true`） |
| 攻撃の起点 | ボタン入力（`OnInput`） | センサーが対象を検知＋距離条件（`OnUpdate`内の状態機械） |
| 状態管理 | 状態機械なし。`IsMovable()`等をその場でチェック | `CompositeBehavior` で追跡・攻撃・離脱・観察・横移動を管理 |
| 攻撃の実行方法 | `PlayAttack` で判定区間・踏み込みを指定 | `AttackAction` で単発再生、移動制限、攻撃判定を制御 |
| ダメージ判定 | `Character::HandleCollision`（共通コード） | 同上（**OnitaijiPlayer/敵で分岐なし**） |

Cactoro と Bunny の行動の組み立て方、被弾による反撃、Scene での更新条件は
[NPC の Behavior 実践ガイド](onitaiji-npc.md) を参照。

---

## 関連ドキュメント

- [prefab.md](../toykit/prefab.md) — パターン別カタログ（StaticObject/汎用Behavior/専用Behavior/入力操作の4パターンと判断基準）
- [prefab-signal.md](../reference/toykit/prefab-signal.md) — `Prefab`/`Character`等のAPIリファレンス
- [architecture.md](../toykit/architecture.md) — Sceneの4フェーズ等、全体アーキテクチャ
- [combat-draft.md](../development/design/combat-draft.md) — 攻撃/被弾/カメラ分離の設計検討過程（ドラフトメモ）
- [actor-lifecycle.md](../toykit/actor-lifecycle.md) — Actor/Prefabのライフサイクル規約
