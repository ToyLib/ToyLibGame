# KitCharacter でゲームとCharacter Designerのキャラクター定義を共有する

[目次](README.md) ・ [Character Designerの使い方](../../../tools/CharacterDesigner/README.md)

`toy::kit::character` は、キャラクターJSONまたはコードで用意した `Character` から、敵の `Agent<Humanoid>` または非戦闘NPCの `Agent<Creature>` を作る。ゲームとCharacter Designerの **Test AI** は同じ生成処理を呼ぶ。

| 決める内容 | 場所 |
|---|---|
| モデル、大きさ、向き、見た目、コライダー、モーション、HP、攻撃力、視界、行動で使う数値 | キャラクターJSON（Character Designer で編集） |
| 敵か NPC か、普段の行動、戦闘に入るきっかけ、独自の行動 | ゲームのコード |
| 身体と行動を組み合わせて個体を生成する処理 | ToyKit の `CreateEnemy` / `CreateNPC` |
| 配置する種類、座標、敵の再出現までの時間 | シーン JSON（Scene Viewer で編集） |

| 役割 | 参照先 |
|---|---|
| `Character` と JSON 入出力 | [CharacterFile.h](../../../ToyKit/include/KitCharacter/CharacterFile.h) |
| JSONの検証、旧形式の移行、バックアップ | [CharacterFile.cpp](../../../ToyKit/src/KitCharacter/CharacterFile.cpp) |
| 定義の読み込み、敵・NPCの生成 | [CharacterFactory.cpp](../../../ToyKit/src/KitCharacter/CharacterFactory.cpp) |
| 行動パラメーターとモーションの対応 | [CharacterBehavior.h](../../../ToyKit/include/KitCharacter/CharacterBehavior.h)、[CharacterMotions.h](../../../ToyKit/include/KitCharacter/CharacterMotions.h) |
| 本体の生成、部品の組み立て、被弾・死亡 | [Skirmisher.cpp](../../../ToyKit/src/KitCharacter/Skirmisher.cpp) |
| 普段の行動（待機・徘徊・逃走） | [Routines.cpp](../../../ToyKit/src/KitCharacter/Routines.cpp) |
| 発見、戦闘中の遷移（追跡と攻撃・離脱・横移動） | [CombatBehavior.cpp](../../../ToyKit/src/KitCharacter/CombatBehavior.cpp) |

## 1. ゲームとCharacter Designerの関係

両者が共有するのはキャラクターJSONの形式だけで、ゲームと Character Designer は互いのコードを参照しない。JSON（version 5）は表示設定も含めて1ファイルで完結するので、ゲーム側にモデルの登録は要らない。

`appearance` の `font` と `nameHeight` はネームボードのフォントと表示高さ、`candidateTexture` と `lockedTexture` はロックオン候補と確定時の画像を指定する。素材のパスを空文字にすると該当する表示を無効にできる。次の項目は既存の version 5 の JSON でも省略できる。

| 項目 | 値 | 省略時 |
|---|---|---|
| `fontSize` | 1〜256 の整数 | 40 |
| `nameColor` | RGB の配列。各成分は 0〜1 | `[1, 0, 0]` |
| `showHpOnNameBoard` | 敵の名前に HP を併記するか | `true` |

`vision` はプレイヤーのロックオンと敵・NPC の索敵に共通の設定。視野角 `fov` と最大距離 `distance` に加え、`nearDistance`（全方向の検知半径、0〜50、省略時 4）と `requireLOS`（壁や地面による遮蔽判定、省略時 `false`）を指定できる。検知対象のマスクはゲーム側で決める。

<a id="from-json"></a>
## 2. JSON から敵・NPC を組み立てて配置する

OniTaiji の忍者を例に、**定義を読む → 行動を決める → 身体と行動を組み立てる → シーンに配置する** という順で見ていく。実行時はシーンが先に生成関数を登録し、配置や再出現が必要になった時点でその関数を呼ぶ。

### ① キャラクターの定義を読む

Character Designer の **Save JSON** で保存した [Ninja.json](../../../Game/OniTaiji/Assets/Characters/Ninja.json) を `Game/OniTaiji/Assets/Characters/` に置く。生成関数の中で、ゲームの `Assets` からの相対パスを指定する。

```cpp
auto c = toy::kit::character::LoadCharacter(*app, "Characters/Ninja.json");
if (!c) return nullptr;
```

成功すると `*c` から `Character` を取り出せる。この時点ではまだ個体は生成されていない。

| 読み込んだ値 | 用途 |
|---|---|
| `c->id`、`c->name`、`c->model`、`c->appearance` | 識別、表示名、モデル、ネームボードやロックオン画像 |
| `c->body`、`c->fov`、`c->sight`、`c->nearDistance`、`c->requireLOS` | 体の当たり判定、視野角、索敵距離、全方向検知、遮蔽判定 |
| `c->motions` | 各動作で再生するクリップ |
| `c->hp`、`c->damage`、`c->attack` | HP、攻撃力、攻撃判定 |
| `c->behavior` | 標準行動が使う徘徊半径、逃走速度、戦闘中の確率など |

ファイル名と ID の不一致やモデルの欠落、無効なクリップ番号などは `LoadCharacter` がログに残し、`std::nullopt` を返す。OniTaiji はその個体の生成を見送り、敵の場合は該当するスポーナーでの生成をシーン再読込まで停止する。

### ② ゲーム側で行動を決める

`Routine` は普段の行動を指定する。敵には `Idle`（待機）、`Wander`（徘徊）、`Flee`（逃走）を、標準の NPC には `Idle` と `Flee` を使える。敵にはさらに `CombatTrigger` で戦闘開始条件を指定する。

| OniTaiji の例 | 生成関数 | 普段の行動 | 戦闘開始条件 |
|---|---|---|---|
| Ninja | `MakeNinja` | `Wander` | `OnSight`（発見時） |
| Bunny | `MakeBunny` | `Flee` | `OnDamage`（被弾時） |
| Dino | `MakeDino` | `Idle` | `OnSight` |
| Orc | `MakeOrc` | `Idle` | `OnSight` |
| Noriko | `MakeNoriko` | `Flee` | NPC のため指定なし |

戦闘に入らない敵には `CombatTrigger::None` を使う。`combat` がない定義に戦闘開始条件を指定すると、ToyKit は警告を出して戦闘を無効にする。行動の調整値は選んだ行動で使うものだけが効く。例えば、逃走速度を設定しても、それだけで逃走は始まらない。

### ③ 身体と行動を組み立てる

身体（Body）と行動（Behavior）をまとめた個体が `Agent`。生成関数にはアプリケーション `app`、出現位置 `pos`、追跡や逃走の対象 `target` を渡す。OniTaiji ではプレイヤーの身体が `target` になる。

**敵の例** — [FieldEnemies.cpp](../../../Game/OniTaiji/Actors/FieldEnemies.cpp) の忍者は、徘徊中に相手を発見すると戦闘に入る。

```cpp
std::unique_ptr<toy::kit::character::Skirmisher> MakeNinja(
    toy::Application* app, const Vector3& pos, toy::kit::Prefab* target)
{
    using namespace toy::kit::character;
    auto c = LoadCharacter(*app, "Characters/Ninja.json");
    if (!c) return nullptr;

    return CreateEnemy(*c, {Routine::Wander, CombatTrigger::OnSight}, app, pos, target);
}
```

同じ `Ninja.json` を使い、`Routine::Wander` を `Routine::Idle` に替えると、持ち場で待機する見張り役になる。[雪原の Dino と Orc](../../../Game/OniTaiji/Actors/SnowEnemies.cpp) もこの組み合わせを使う。

**NPC の例** — [FieldNPCs.cpp](../../../Game/OniTaiji/Actors/FieldNPCs.cpp) の Noriko は、相手を検知すると逃げる。

```cpp
std::unique_ptr<toy::kit::character::NPC> MakeNoriko(
    toy::Application* app, const Vector3& pos, toy::kit::Prefab* target)
{
    using namespace toy::kit::character;
    auto c = LoadCharacter(*app, "Characters/Noriko.json");
    if (!c) return nullptr;

    return CreateNPC(*c, Routine::Flee, app, pos, target);
}
```

[CharacterFactory.cpp](../../../ToyKit/src/KitCharacter/CharacterFactory.cpp) は次のように定義と行動指定を組み合わせる。

| 呼び出し | 身体の設定 | 行動の設定 | 生成される個体 |
|---|---|---|---|
| `CreateEnemy` | `HumanoidDesc` | `SkirmisherBehaviorDesc` に平常時の行動、戦闘開始条件、モーション、性格を反映 | `MakeSkirmisher` → `Agent<Humanoid>` |
| `CreateNPC` | `CreatureDesc` | 逃走する場合は `FleeBehavior` に逃走パラメーターと対象を設定 | `MakeAgent` → `Agent<Creature>` |

### ④ 生成関数を登録し、シーンに配置する

[FieldScene.cpp](../../../Game/OniTaiji/Scenes/FieldScene.cpp) の `DefineWorld()` で、`LoadLayout` より前に種類名と生成関数を対応付ける。

```cpp
RegisterNPC("Noriko", MakeNoriko);
RegisterEnemy("Ninja", MakeNinja);
RegisterEnemy("Bunny", MakeBunny);

LoadLayout<FieldScene>("Field/FieldScene.json");
```

[FieldScene.json](../../../Game/OniTaiji/Assets/Field/FieldScene.json) の `spawners` にある `"type": "Ninja"` が `MakeNinja` に、`npcs` の `"type": "Noriko"` が `MakeNoriko` に対応する。配置は **F10** の Scene Viewer で編集する。

例えば忍者をもう1体出すなら、シーン側に出現地点を追加する。すべての忍者の索敵距離を調整するなら、Character Designer で `Ninja.json` を編集する。新しい種類を追加する手順は [OniTaiji の実践ガイド](../../examples/onitaiji-npc.md) を参照。

### プレイヤーに同じ定義形式を使う場合

[OniTaiji のプレイヤー](../../examples/onitaiji-player.md) は `LoadCharacter` で `Characters/Toby.json` を読み、`MakeHumanoidDesc(*loaded)` で身体の設定を作る。ゲーム側でプレイヤーチームとロックオン機能を設定し、`PlayerControlBehavior` と組み合わせる。入力やカメラ制御はゲーム側が担当する。

## 3. コードだけで作る

JSONを使わない場合は `Character` を直接組み立てる。OniTaiji では各生成関数の JSON 読み込み行の下に手動設定例をコメントで記載している。

```cpp
toy::kit::character::Character c;
c.id = "Dino";
c.name = "ディノ";
c.model = "Monsters/Big/Dino.gltf";
c.hp = 30;
return CreateEnemy(c, {Routine::Idle, CombatTrigger::OnSight}, app, pos, target);
```

## 4. 別のゲームをCharacter Designerで編集する

Character Designer は起動時に `Game/*/Assets/studio.json` を探す（例: [Onitaiji の studio.json](../../../Game/OniTaiji/Assets/studio.json)）。別のゲームはこのファイルを置くだけで追加でき、再ビルドは要らない。複数見つかった場合は起動後の **Open project** で選ぶ。切り替えるには起動し直す。ファイル内のパスは、そのファイルがある `Assets` フォルダが基準。

| キー | 内容 |
|---|---|
| `name` | パネルの表示名 |
| `initialModel`、`panelFont` | 起動時に選ぶモデルと、操作パネルのフォント |
| `enemyModelDirectory` | この中の `.gltf` を敵のモデルとして一覧に出す |
| `enemy` | 敵のモデルに共通の初期値 |
| `models` | モデルごとの初期値。戦闘の数値を持たないNPC用モデルは `"type": "npc"` を指定する |
| `testTarget` | **Test AI** で追いかけられる側のモデル、大きさ、待機クリップ（`idle`） |

`enemy` と `models` は、キャラクターJSONと同じキーで、標準値と違う項目だけを書く。ただし `motions` と `testTarget.idle` は番号の代わりにクリップ名でも指定できる。

```json
"motions": { "idle": "Idle", "chase": "Run", "attack": "Punch" }
```

大文字小文字は区別せず、`Armature|run` のような `|` より前の部分は省ける。見つからない名前は0番になり、パネルに警告が出る。保存するキャラクターJSONには番号が入る。
