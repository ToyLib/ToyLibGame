# KitCharacter でゲームとStudioのキャラクター定義を共有する

[目次](README.md) ・ [Studioの使い方](../../../Game/ToyKitStudio/README.md)

`toy::kit::character` は、登録したモデルの初期値と編集済みJSONから、敵の `Agent<Humanoid>` または非戦闘NPCの `Agent<Creature>` を作る。ゲームとStudioの **Test AI** は同じ生成処理を呼ぶ。

| 役割 | 参照先 |
|---|---|
| モデル別の初期値、表示、JSON 入出力 | [CharacterProject と Character](../../../ToyKit/include/KitCharacter/CharacterFile.h) |
| JSONの検証、旧形式の移行、バックアップ | [CharacterFile.cpp](../../../ToyKit/src/KitCharacter/CharacterFile.cpp) |
| 定義の一覧読み込み、敵・NPCの生成 | [CharacterFactory.cpp](../../../ToyKit/src/KitCharacter/CharacterFactory.cpp) |
| 行動パラメーターとモーションの対応 | [CharacterBehavior.h](../../../ToyKit/include/KitCharacter/CharacterBehavior.h)、[CharacterMotions.h](../../../ToyKit/include/KitCharacter/CharacterMotions.h) |
| 通常行動・被弾・死亡、戦闘中の遷移 | [Skirmisher.cpp](../../../ToyKit/src/KitCharacter/Skirmisher.cpp)、[CombatBehavior.cpp](../../../ToyKit/src/KitCharacter/CombatBehavior.cpp) |

## 1. ゲーム側でプロジェクトを定義する

次は待機と逃走を持つNPCを1種類登録する例。モデル、クリップ番号、スケールは使う素材に合わせる。

```cpp
#include "ToyKit.h"

namespace demo {
const toy::kit::character::CharacterProject& Characters()
{
    using namespace toy::kit::character;
    static const auto project = [] {
        CharacterProject p;
        p.name = "Demo";
        p.cppNamespace = "demo";
        p.assets = "Game/Demo/Assets/";
        Character guide;
        guide.id = "Guide";
        guide.name = "Guide";
        guide.model = "People/Guide.glb";
        guide.npc = true;
        guide.motions.idle = 0;
        guide.motions.flee = 1;
        guide.behavior.routine = Routine::Flee;
        guide.behavior.trigger = CombatTrigger::None;
        p.models.emplace(guide.model, guide);
        p.initialModel = guide.model;

        p.target.model = "People/Player.glb";
        p.target.colliderFlags = toy::C_BODY | toy::C_PLAYER_TEAM | toy::C_FOOT;
        p.target.maxHp = 100;
        p.targetIdle = 0;
        return p;
    }();
    return project;
}
} // namespace demo
```

- `assets` は末尾にスラッシュを付ける。ゲームの初期化時に `GetAssetManager()->SetAssetsPath(demo::Characters().assets);` を呼ぶ。
- `models` のキーと `Character::model` には同じ相対パスを指定する。モデルごとに敵・NPCの種別を決める。敵は13項目、NPCは2項目のクリップ番号が有効か確認する。同じ番号を複数の行動に使える。
- 名前表示用のフォントは `appearance.font`、ルート移動補正のボーンは `appearance.rootBone`、操作パネル用のフォントは `panelFont` に指定する。表示設定はプロジェクトから取得するため、既存のJSONにも適用される。
- Studio の **Save JSON** で作業フォルダを選び、採用する `<ID>.json` をゲームの `Assets/Characters/` 直下へ手動でコピーする。
- `target` はテスト用のHumanoid。プレイヤーのモデル、スケール、当たり判定を合わせる。未指定の場合は **Test AI** を開始できない。

## 2. Studioを接続する

[Game/StudioProject.cpp](../../../Game/StudioProject.cpp) で接続先のヘッダーをインクルードし、`studio::Project()` から `demo::Characters()` を返す。ビルド時に接続先を1つ選ぶ。モデルを相対パスでキャッシュするため、起動中はアセットルートを変更しない。

[Onitaijiのプロジェクト定義](../../../Game/OniTaiji/Actors/CharacterProject.cpp) では、モデルの列挙、種類別の初期値、既存IDの種別保護、テスト用プレイヤーをまとめている。

## 3. シーンで登録する

単一の定義には `LoadCharacter` を使う。パスはゲームの Assets からの相対指定。ファイル名と ID の不一致、未登録モデル、範囲外のクリップ番号などはログに残し、`std::nullopt` を返す。

```cpp
auto c = toy::kit::character::LoadCharacter(*GetApp(), demo::Characters(), "Characters/Scout.json");
```

[FieldSceneBase::RegisterCharacterFile](../../../Game/OniTaiji/Scenes/FieldSceneBase.cpp) では、読み込んだ定義を値で保持し、種別に応じて `CreateEnemy` または `CreateNPC` を呼ぶ生成関数を登録する。配置、再出現、難易度、個体の所有と更新はゲーム側で管理する。

```cpp
// OniTaiji の DefineWorld() で配置ファイルより先に登録する
RegisterCharacterFile("Characters/Noriko.json");
RegisterCharacterFile("Characters/Ninja.json");
RegisterCharacterFile("Characters/Bunny.json");
LoadLayout<FieldScene>("Field/FieldScene.json");
```

JSONを経由しない場合は `project.Defaults(model)` のコピーを編集して直接生成関数に渡せる。Studioの **Export** が出力するC++もこの生成関数を利用する。
