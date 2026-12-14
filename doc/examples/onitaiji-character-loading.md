# OniTaiji でキャラクター JSON を読み込み、シーンに配置する

[作品別の資料](README.md) · [Character Designer の操作](../../tools/CharacterDesigner/README.md) · [KitCharacter リファレンス](../reference/toykit/05-kit-character.md)

Character Designer で忍者の行動を変えると、ゲームのどこに反映されるのか。通常フィールドの Ninja を例に、配置データから生成関数をたどる。次に、同じ仕組みを使う NPC の Noriko と、専用の操作を持つプレイヤーの Toby を見ていく。

## 変更したい内容からファイルを探す

| 変更したいこと | 編集する場所 | 反映のタイミング |
|---|---|---|
| Ninja を徘徊から待機に変える | [Ninja.json](../../Game/OniTaiji/Assets/Characters/Ninja.json) の `behavior.routine` | 次にその個体を生成するとき |
| Ninja の出現位置や再出現までの時間を変える | [FieldScene.json](../../Game/OniTaiji/Assets/Field/FieldScene.json) の `spawners` | シーンを読み直すとき |
| Noriko をもう1人配置する | 同じシーンの `npcs` | シーンを読み直すとき |
| Toby のジャンプモーションを変える | [Toby.json](../../Game/OniTaiji/Assets/Characters/Toby.json) の `player.motions.jump` | プレイヤーを生成するとき |
| Toby の魔法や入力の組み合わせを変える | [OnitaijiPlayer.cpp](../../Game/OniTaiji/Actors/OnitaijiPlayer.cpp) の `PlayerControlBehavior` | 再ビルド後 |

**すでに生成された個体は、JSON を保存してもその場では変わらない。** 確実に確認するには、保存後に対象のシーンを読み直す。開発中は Designer とゲームの両方をリポジトリのルートから起動すると、同じファイルを参照できる。ビルド先から起動する場合は [PrepareRun](../setup/README.md) でアセットを反映する。

## 1. 配置の type、定義の id、役割の role を区別する

[GameApp のコンストラクタ](../../Game/OniTaiji/GameApp.cpp) がアセットの基準ディレクトリを設定する。

```cpp
GetAssetManager()->SetAssetsPath("Game/OniTaiji/Assets/");
```

以下は [FieldScene.json](../../Game/OniTaiji/Assets/Field/FieldScene.json) から、プレイヤー、NPC 1人、敵の出現地点1か所を抜き出した例。座標や向きはシーンが持つ。

```json
{
  "player": { "position": [0, 30, 0], "yaw": 180 },
  "npcs": [
    { "type": "Noriko", "position": [-30, 3, 10] }
  ],
  "spawners": [
    {
      "type": "Ninja",
      "points": [{ "position": [-14, 0, -8] }],
      "respawnDelaySec": 15
    }
  ]
}
```

同じ Ninja について、[Characters/Ninja.json](../../Game/OniTaiji/Assets/Characters/Ninja.json) は次の情報を持つ。ここでは身体や外見などを省略した。

```json
{
  "id": "Ninja",
  "role": "Enemy",
  "behavior": { "routine": "Wander", "trigger": "OnSight" }
}
```

| 項目 | 誰が使うか | Ninja の例 |
|---|---|---|
| シーンの `type` | シーンが登録済みの生成関数を探す | `"Ninja"` から `MakeNinja` を選ぶ |
| 定義の `id` | `LoadCharacter` がファイル名と照合する | `Ninja.json` の ID は `"Ninja"` |
| 定義の `role` | Designer が編集欄とテスト方法を選ぶ。ゲームからも参照できる | `"Enemy"` なら標準の敵 AI を試せる |

**OniTaiji で実際に呼ぶ Create 関数はゲーム側の生成関数が決める。** `type` と `id` はこの例では同じ文字列だが、両者を結ぶのは `MakeNinja` 内のファイル指定。たとえば Ninja の Role だけを NPC に変えても、既存のスポーナーは引き続き `MakeNinja` から `CreateEnemy` を呼ぶ。NPC として登場させるには、NPC の生成関数を登録して `npcs` に配置する。

## 2. シーンの初期化順を追う

[IScene::InitScene](../../ToyKit/src/KitCore/IScene.cpp) は次の順で処理する。

1. `DefineEnvironment()` で環境を設定する。
2. `DefineWorld()` で種類名と生成関数を登録し、`LoadLayout` で配置データを読み込む。この段階で地形上の静的オブジェクトを配置する。
3. `SpawnCharacters()` でプレイヤーを生成し、シーンの初期位置と向きを適用する。
4. 読み込んだ配置の `npcs`、`spawners` の順に、種類名に対応する登録関数を呼ぶ。
5. `DefineUI()` でシーンの UI を作る。

プレイヤーを先に作る理由は、NPC と敵に追跡・逃走の対象として `&mPlayer->GetBody()` を渡すため。[FieldSceneBase.cpp](../../Game/OniTaiji/Scenes/FieldSceneBase.cpp) がこの受け渡しを担当する。

[FieldScene::DefineWorld](../../Game/OniTaiji/Scenes/FieldScene.cpp) の登録部分は次のとおり。

```cpp
RegisterNPC("Noriko", MakeNoriko);
RegisterEnemy("Ninja", MakeNinja);
RegisterEnemy("Bunny", MakeBunny);

LoadLayout<FieldScene>("Field/FieldScene.json");
```

ここで登録しているのは関数。登録の時点ではまだ Ninja.json を読んでいない。[雪原の SnowScene](../../Game/OniTaiji/Scenes/SnowScene.cpp) では Noriko、Dino、Orc を登録し、[Field_snow/SnowScene.json](../../Game/OniTaiji/Assets/Field_snow/SnowScene.json) を使う。新しい種類を両方のシーンに出すなら、それぞれで登録する。

## 3. Ninja が1体出現するまで

```text
FieldScene.json の spawners[].type = "Ninja"
  → FieldSceneBase::RegisterEnemy で登録した処理
  → EnemyPopulation::Spawn
  → 出現地点の地面の高さを取得
  → MakeNinja(app, pos, player)
      → LoadCharacter(*app, "Characters/Ninja.json")
      → CreateEnemy(c, app, pos, player)
  → 敵のグループに追加
```

### JSON から Character を取得する

[FieldEnemies.cpp](../../Game/OniTaiji/Actors/FieldEnemies.cpp) の `MakeNinja` を簡略化すると、次の処理になる。

```cpp
using namespace toy::kit::character;

std::unique_ptr<Enemy> MakeNinja(
    toy::Application* app, const Vector3& pos, toy::kit::Prefab* target)
{
    const auto loaded = LoadCharacter(*app, "Characters/Ninja.json");
    if (!loaded) return nullptr;
    return CreateEnemy(*loaded, app, pos, target);
}
```

[LoadCharacter](../../ToyKit/src/KitCharacter/CharacterFactory.cpp) の戻り値は `std::optional<Character>`。次の確認を通ると `*loaded` から定義を取得できる。

- 引数が Assets からの相対パスで、拡張子が `.json` である。
- [ReadCharacter](../../ToyKit/src/KitCharacter/CharacterFile.cpp) がバージョンに応じて定義を読み、必須項目や数値の範囲を検証できる。
- ファイル名から拡張子を除いた文字列が `id` と一致し、モデルが存在する。
- AssetManager でモデルを取得でき、必要なモーション番号がクリップ数の範囲内にある。

失敗時はパスと理由を標準エラーに出し、`std::nullopt` を返す。生成関数はその場合に `nullptr` を返す。

### 標準の行動を組み立てる

`CreateEnemy` は `c.behavior.standard` から通常行動と戦闘開始条件を取り出す。身体に敵チームと被弾判定を設定し、標準では [MakeSkirmisher](../../ToyKit/src/KitCharacter/Skirmisher.cpp) が AI に対象を渡す。

| 定義 | 通常行動 | 戦闘開始条件 |
|---|---|---|
| [Ninja](../../Game/OniTaiji/Assets/Characters/Ninja.json) | Wander（徘徊） | OnSight（発見時） |
| [Bunny](../../Game/OniTaiji/Assets/Characters/Bunny.json) | Flee（逃走） | OnDamage（被弾時） |
| [Dino](../../Game/OniTaiji/Assets/Characters/Dino.json)・[Orc](../../Game/OniTaiji/Assets/Characters/Orc.json) | Idle（待機） | OnSight（発見時） |

たとえば Ninja を見張り役にするには、Designer の **Parameters → Standard Behavior** で Routine を Idle にし、Start combat は OnSight のまま保存する。出現時は待機し、プレイヤーを発見すると戦闘に入る。特定の個体だけ設定を上書きする場合や独自 AI を使う場合は [KitCharacter の生成 API](../reference/toykit/05-kit-character.md) を参照。

### 出現と再出現を管理する

[EnemyPopulation::Spawn](../../Game/OniTaiji/Scenes/EnemyPopulation.cpp) はスポーナー設定のコピーに難易度設定を適用する。出現地点ごとに地面の高さを調べ、Y 座標を地面の高さ + 0.2 に合わせてから生成関数を呼ぶ。再出現時も同じ関数を通るため、再びキャラクター JSON を読み込む。

地面を取得できない場合は生成を見送り、後の更新で再試行する。生成関数が `nullptr` を返した場合は、そのスポーナーでの生成関数の呼び出しをシーン再読み込みまで止める。定義を修正したらシーンを読み直す。

## 4. Noriko は配置1件につき1人生成する

[MakeNoriko](../../Game/OniTaiji/Actors/FieldNPCs.cpp) も読み込み手順は同じ。最後に `CreateNPC` を呼ぶ。

```cpp
const auto loaded = toy::kit::character::LoadCharacter(*app, "Characters/Noriko.json");
if (!loaded) return nullptr;
return toy::kit::character::CreateNPC(*loaded, app, pos, target);
```

[Noriko.json](../../Game/OniTaiji/Assets/Characters/Noriko.json) の Routine は Flee。`CreateNPC` は `Creature` に逃走用の `FleeBehavior` を組み合わせ、プレイヤーを対象に設定する。Idle を選ぶと待機する。

通常フィールドには `type: Noriko` の配置が2件あるため、同じ定義から2人生成される。それぞれに `PlaceCharacter` で位置、回転、指定があればスケールを適用し、`mNPCs` に保持する。片方の位置だけを変えたい場合はシーンの該当する配置を編集する。

## 5. Toby は専用の操作を渡して生成する

[FieldSceneBase::SpawnCharacters](../../Game/OniTaiji/Scenes/FieldSceneBase.cpp) は `MakeOnitaijiPlayer(GetApp())` を直接呼ぶ。シーンの `player` 欄は初期配置を指定し、使用するファイルは [MakeOnitaijiPlayer](../../Game/OniTaiji/Actors/OnitaijiPlayer.cpp) が決める。

```cpp
const auto loaded = toy::kit::character::LoadCharacter(*app, "Characters/Toby.json");
if (!loaded || !loaded->hasCombat) return nullptr;

auto player = CreatePlayer(*loaded, app, Vector3(0, 30, 0),
    [app](const toy::kit::character::PlayerControlDesc& control,
          toy::kit::HumanoidDesc& body)
    {
        body.footstepSound = "SE/Walk.wav";
        return std::make_unique<PlayerControlBehavior>(app, control.motions);
    });
```

[CreatePlayer](../../ToyKit/src/KitCharacter/Player.cpp) の第4引数を省略すると Designer と同じ標準操作になる。OniTaiji はこの引数にラムダを渡し、身体を作る前に足音を設定する。さらに `player.motions` をゲーム専用の Behavior に渡す。

| 機能 | Designer の Player テスト | OniTaiji |
|---|---|---|
| 身体・基本モーションの定義 | 編集中の Character | Toby.json |
| 移動・ロックオン・カメラ切り替え | ToyKit | ToyKit |
| ボタン入力の解釈 | StandardPlayerBehavior | PlayerControlBehavior |
| 通常攻撃 | X | L2 を押しながら B |
| 魔法・MP・HUD・復活 | 対象外 | ゲーム側で実装 |

生成後、ゲーム側で初期の向きを設定し、シーンに `player` があればその配置を適用する。Toby の読み込みに失敗した場合や、OniTaiji が必要とする `combat` がない場合はタイトル画面への遷移を要求する。

## 6. 生成した後の入力と更新

[FieldSceneBase](../../Game/OniTaiji/Scenes/FieldSceneBase.cpp) が毎フレームの呼び出しをまとめている。

- `ProcessInput(input)` は `mPlayer->ProcessInput(input)` に入力を渡す。移動やカメラのコンポーネントはエンジンからも入力を受ける。
- `UpdateCharacters(dt)` はプレイヤー、各 NPC、敵グループの順で更新する。
- 敵の更新ではスポーナーも進める。移動できない間や単発モーションの再生中は AI の判断を止め、被弾や攻撃のモーションを維持する。

## 7. Designer で作ったキャラクターを追加する

同じ種類をもう1体置く場合は、登録済みの種類を Scene Viewer で選べばよい。別の ID として追加する場合は次の手順を使う。

1. **Character Designer** で既存の定義を **Save As** し、新しい ID と Role、標準行動を設定して保存する。**Test Character** で動作を確認する。
2. ゲーム側で新しい JSON を読む生成関数を作る。敵なら `MakeNinja`、NPC なら `MakeNoriko` が参考になる。
3. 対象シーンの `DefineWorld` で `LoadLayout` より前に `RegisterEnemy` または `RegisterNPC` を呼び、種類名と生成関数を登録する。
4. 再ビルドしてデバッグ有効の状態で対象シーンを開く。**F10** の Scene Viewer で敵は **+ Spawn**、NPC は **+ NPC** から配置し、**Save JSON + restart** で保存する。
5. **F5** で索敵範囲を確認する。行動が想定と違う場合は、読み込む JSON、生成関数、テスト対象との距離を順に照合する。

`Unregistered layout type` が出たときは、配置の `type` とそのシーンの登録名を確認する。ファイル名やモーションに関するエラーは、ログに出た JSON のパスから調べる。

詳しい追加例は [新しい敵・NPC の登録](onitaiji-npc.md)、専用操作の実装は [OnitaijiPlayer の構成](onitaiji-player.md) を参照。
