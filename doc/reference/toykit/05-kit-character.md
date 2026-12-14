# KitCharacter でゲームとCharacter Designerのキャラクター定義を共有する

[目次](README.md) ・ [Character Designerの使い方](../../../tools/CharacterDesigner/README.md)

`toy::kit::character` は、キャラクターJSONまたはコードで用意した `Character` から、敵の `Agent<Humanoid>` または非戦闘NPCの `Agent<Creature>` を作る。ゲームとCharacter Designerの **Test AI** は同じ生成処理を呼ぶ。

| 決める内容 | 場所 |
|---|---|
| モデル、大きさ、向き、見た目、コライダー、モーション、HP、攻撃力、視界、行動で使う数値 | キャラクターJSON（Character Designer で編集） |
| 敵か NPC か、普段の行動、戦闘に入るきっかけ、独自の行動 | ゲームのコード |

| 役割 | 参照先 |
|---|---|
| `Character` と JSON 入出力 | [CharacterFile.h](../../../ToyKit/include/KitCharacter/CharacterFile.h) |
| JSONの検証、旧形式の移行、バックアップ | [CharacterFile.cpp](../../../ToyKit/src/KitCharacter/CharacterFile.cpp) |
| 定義の一覧読み込み、敵・NPCの生成 | [CharacterFactory.cpp](../../../ToyKit/src/KitCharacter/CharacterFactory.cpp) |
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

## 2. ゲームで読み込む

`LoadCharacter` に Assets からの相対パスを指定する。ファイル名と ID の不一致、存在しないモデル、範囲外のクリップ番号、Assets の外を指すパスなどはログに残し、`std::nullopt` を返す。

```cpp
auto c = toy::kit::character::LoadCharacter(*GetApp(), "Characters/Scout.json");
```

読み込んだ定義と動き方を、生成関数の中で組み合わせる。[FieldEnemies.cpp](../../../Game/OniTaiji/Actors/FieldEnemies.cpp) と [FieldNPCs.cpp](../../../Game/OniTaiji/Actors/FieldNPCs.cpp) はこの形で、読み込みに失敗した場合は生成を見送る。敵は該当するスポーナーでの生成をシーン再読込まで停止する。ファイルは生成のたびに読む。

```cpp
const auto c = toy::kit::character::LoadCharacter(*app, "Characters/Bunny.json");
if (!c) return nullptr;
// 普段は逃げ、攻撃されると反撃する。
return CreateEnemy(*c, {Routine::Flee, CombatTrigger::OnDamage}, app, pos, target);
```

NPC は `CreateNPC(c, Routine::Flee, app, pos, target)` のように普段の行動だけを指定する。戦闘の数値（`combat`）を持たないキャラクターを `CreateEnemy` に渡した場合は、ログを出して戦闘に入らない敵にする。配置、再出現、難易度、個体の所有と更新はゲーム側で管理する。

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
