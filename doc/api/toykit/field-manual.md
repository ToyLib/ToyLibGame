# ToyKitでフィールドを作り、ステージを進める

[ToyKit API リファレンス](README.md)

`ToyKit.h` をインクルードし、`toy::kit::IScene` を継承します。シーンを `GameFlow` に渡すと、環境、地形、キャラクター、UIの順に構築されます。ゲームへの組み込み方は [KitCoreの使用例](01-kit-core.md#使用例) を参照してください。

| シーンの関数 | ここで設定するもの |
|---|---|
| `DefineEnvironment()` | 空、初期天候、時刻、BGMなど |
| `DefineWorld()` | 地面、移動範囲、静的オブジェクト、エフェクト |
| `SpawnCharacters()` | プレイヤーとNPCの生成、移動範囲の適用 |
| `DefineUI()` | HUD、操作説明、目標などの画面表示 |
| `ProcessInput()` / `Update()` | 入力、Agentの更新、クリア・敗北の判定 |

まず空と地面を置き、次に移動範囲とオブジェクトを設定します。キャラクターを配置したら、操作とAIをつなぎ、ステージの終了条件から次のシーンを選びます。

## 1. 空と地面を置く

下の例はOnitaijiの実在する地面メッシュを使います。自分のゲームでは、`model` にゲームのアセット名を指定します。

```cpp
#include "ToyKit.h"

class MeadowScene final : public toy::kit::IScene
{
protected:
    void DefineEnvironment() override
    {
        auto* time = GetApp()->GetTimeOfDaySystem();
        time->SetTime(10.0f, 0.0f);
        time->SetTimeScale(0.0f);
        SetSkyWeather(toy::WeatherType::CLEAR);
    }

    void DefineWorld() override
    {
        SetPlayArea(PlaceGround({.model = "Field/ground.glb"}));
        CreatePlayAreaBoundary(Vector3(1.0f, 0.84f, 0.46f));
    }
};
```

`SetSkyWeather()` は空と天候演出を生成し、以後の更新と終了時の破棄も管理します。雪なら `toy::WeatherType::SNOW` を指定します。プレイ中に同じ関数を呼ぶと、既存の空の天候が切り替わります。時刻と時間の進み方は `TimeOfDaySystem` で個別に設定します。

`PlaceGround()` は地面メッシュを表示し、そのポリゴンを物理ワールドの地形として登録します。`GroundDesc` の `position`、`rotation`、`scale` も指定できます。変換後のポリゴンのXZ外接矩形が戻り値です。メッシュを読み込めない場合やポリゴンが空の場合は `std::nullopt` を返します。登録した地形はシーン終了時に解除されます。

## 2. 移動範囲と境界表示を設定する

地面と同じ範囲でよければ、上の例のように `PlaceGround()` の戻り値を `SetPlayArea()` に渡します。地面を遠景まで描きたい場合は、地面を配置してから遊べる範囲を手動で指定します。

```cpp
PlaceGround({.model = "Field/ground.glb"});
SetPlayArea(toy::kit::PlayArea{
    .min = Vector3(-80.0f, 0.0f, -60.0f),
    .max = Vector3( 80.0f, 0.0f,  60.0f),
});
CreatePlayAreaBoundary(Vector3(1.0f, 0.84f, 0.46f));
```

- `SpawnCharacters()` で、制限するキャラクターのPrefabに `ConstrainToPlayArea(body)` を呼びます。Agentを使っている場合は `GetBody()` でPrefabを渡します。制限は呼び出し時の範囲を使い、キャラクターの中心をワールド座標のXZ矩形内に収めます。高さ方向はジャンプや地形に従います。
- 点線を出す場合は、地面と範囲を設定した後に `CreatePlayAreaBoundary(color)` を呼びます。`Update()` で `UpdatePlayAreaBoundary(body.GetPosition())` を呼ぶと、プレイヤーに近い区間がフェードインします。点線のジオメトリは地形に沿って生成されます。

## 3. 静的オブジェクトとエフェクトを置く

### 静的オブジェクト

岩や建物などは、`StaticObjectPlacement` にモデルと座標を指定して `MakeStaticObject()` で生成します。必要に応じて `rotation`、`actorScale`、`colliderFlags` などを指定します。複数をまとめて作る場合は、配置データのリストを `MakeStaticObjects()` に渡します。

```cpp
// シーンのメンバー
std::vector<std::unique_ptr<toy::kit::StaticObject>> mStaticObjects;

// DefineWorld() の中
mStaticObjects.push_back(toy::kit::MakeStaticObject(GetApp(), {
    .desc = {
        .model = "Field/brick.glb",
        .actorScale = 4.0f,
        .colliderFlags = toy::C_GROUND | toy::C_WALL,
    },
    .position = Vector3(10.0f, 0.0f, 20.0f),
}));
```

生成したPrefabはシーンのメンバーなどで所有します。`unique_ptr` を破棄すると、対応するActorの破棄が予約されます。

### エフェクト

`EffectObjectDesc` に `particles` と `pointLight` を必要な分だけ設定します。次の例では、焚き火の炎と暖色のライトを定義します。

```cpp
const toy::kit::EffectObjectDesc flame{
    .particles = toy::kit::EffectObjectDesc::Particles{
        .texture = "Field/fire.png",
        .desc = {
            .mode = toy::ParticleMode::Smoke,
            .maxParticles = 10,
            .size = 5.5f,
            .spawnRatePerSec = 30.0f,
            .lift = 2.0f,
        },
    },
    .pointLight = toy::kit::EffectObjectDesc::PointLight{
        .color = Vector3(1.0f, 0.5f, 0.0f),
    },
};
```

`DefineWorld()` では、用途に合わせて配置方法を選びます。

```cpp
// 単独配置。第2引数はワールド座標。
CreateActor<toy::kit::EffectObject>(flame, Vector3(-8.0f, 0.0f, -30.0f));

// 静的オブジェクトに取り付ける。base は所有している StaticObject の参照。
CreateActor<toy::kit::EffectObject>(flame, base, Vector3::Zero);
```

取り付け時の第3引数は親のローカル座標です。`Vector3::Zero` なら親の原点に配置され、親が重力で落ち着くとエフェクトも追従します。親が破棄されると取り付けたエフェクトも終了します。`CreateActor()` で生成したエフェクトはシーン終了時にも破棄されます。

Onitaijiでは、通常フィールドの `PlaceCampfire()` が台の `StaticObject`、炎とライトの `EffectObject`、ループする環境音を組み立てます。水の演出は通常フィールドと雪原で共通の定義を使い、単独で配置しています。[通常フィールド](../../../Game/OniTaiji/Scenes/FieldScene.cpp) · [雪原](../../../Game/OniTaiji/Scenes/SnowScene.cpp)

## 4. キャラクターを配置して操作とAIをつなぐ

`SpawnCharacters()` でキャラクターを生成し、シーンのメンバーで所有します。`Humanoid` や `Creature` は、モデル・アニメーション・当たり判定などを持つPrefabです。入力やAIの行動を組み合わせる場合は `Agent<TPrefab>` を使います。移動範囲を適用するときは、Prefabそのものか、Agentが持つ `GetBody()` を `ConstrainToPlayArea()` に渡します。

シーンの `ProcessInput()` から操作キャラクターのAgentに入力を渡し、`Update()` から操作キャラクターとNPCのAgentを更新します。`DefineUI()` はステージの目標やHUDを初期化する場所です。表示値をプレイ中に変える場合は、たとえば `Update()` でキャラクターの状態を読み取ります。[KitPrefab](02-kit-prefab.md) · [KitBehavior](03-kit-behavior.md)

## 5. クリア・敗北を判定して次のシーンへ進む

次の例は、Onitaijiのキャラクター生成関数を使って、ステージの開始から終了までをつなげたサンプルです。敵を倒すと雪原へ進み、プレイヤーが倒れるとタイトルへ戻ります。この条件はサンプル用で、現行のOnitaijiではポーズメニューから雪原へ移動します。[現行の通常フィールド](../../../Game/OniTaiji/Scenes/FieldScene.cpp)

```cpp
#include "ToyKit.h"
#include "OniTaiji/Actors/FieldEnemies.h"
#include "OniTaiji/Actors/OnitaijiPlayer.h"
#include "OniTaiji/Scenes/SnowScene.h"
#include "OniTaiji/Scenes/TitleScene.h"

class BattleFieldScene final : public toy::kit::IScene
{
    void DefineEnvironment() override
    {
        GetApp()->GetTimeOfDaySystem()->SetTime(10.0f, 0.0f);
        SetSkyWeather(toy::WeatherType::CLEAR);
    }

    void DefineWorld() override
    {
        SetPlayArea(PlaceGround({.model = "Field/ground.glb"}));
        CreatePlayAreaBoundary(Vector3(1.0f, 0.84f, 0.46f));
    }

    void SpawnCharacters() override
    {
        mPlayer = onitaiji::MakeOnitaijiPlayer(GetApp());
        mEnemy = onitaiji::MakeNinja(GetApp(), Vector3(0.0f, 3.0f, 20.0f),
                                      &mPlayer->GetBody());
        ConstrainToPlayArea(mPlayer->GetBody());
        ConstrainToPlayArea(mEnemy->GetBody());
    }

    void ProcessInput(const toy::InputState& input) override
    {
        mPlayer->ProcessInput(input);
    }

    void Update(float deltaTime) override
    {
        mPlayer->Update(deltaTime);
        auto& player = mPlayer->GetBody();
        auto& enemy = mEnemy->GetBody();

        if (enemy.IsMovable() && !enemy.IsPlayingAnimationOnce())
        {
            mEnemy->Update(deltaTime);
        }
        UpdatePlayAreaBoundary(player.GetPosition());

        if (player.IsDefeated())
        {
            RequestChange(std::make_unique<onitaiji::TitleScene>());
        }
        else if (enemy.IsDefeated())
        {
            RequestChange(std::make_unique<onitaiji::SnowScene>());
        }
    }

    std::unique_ptr<onitaiji::OnitaijiPlayer> mPlayer;
    std::unique_ptr<onitaiji::Skirmisher> mEnemy;
};
```

このシーンを起動時に表示するには、`GameFlow::SetInitialScene(std::make_unique<BattleFieldScene>())` を呼びます。既存シーンから入る場合は、そのシーンで `RequestChange(std::make_unique<BattleFieldScene>())` を呼びます。

`RequestChange()` は遷移を予約し、フェードとシーンの切り替えは `GameFlow` が進めます。この例では、両方が同じ更新で倒れた場合は敗北を優先します。複数の敵の全滅、ゴール到達、制限時間などを使う場合は、`Update()` の判定と遷移先をゲームに合わせて変更します。[GameFlowの使い方](01-kit-core.md#シーンの構築と遷移)

## F10 でシーンの配置を編集する

OniTaiji の F10 は F3・F9 と同じく、Debug / Release ともに `Application_Settings.json` の `debug.enabled` が true のときに有効です。`LoadLayout` に成功したシーンだけで Viewer が開きます。F9 の `LoadEnvironment` とは独立しています。ゲーム側はキー入力を `GameFlow::ToggleSceneEditor()` に渡します。Viewer は初回に生成されます。

[FieldScene](../../../Game/OniTaiji/Scenes/FieldScene.cpp) の例を抜粋します。地形の設定後、配置ファイルを読む前に、そのシーンで使う種類をすべて登録します。

```cpp
RegisterStaticObject("Brick", &FieldScene::PlaceBrick);
RegisterNPC("Noriko", MakeNoriko);
RegisterEnemy("Ninja", MakeNinja);
LoadLayout<FieldScene>("Field/FieldScene.json");
```

- `IScene` は静的オブジェクトと NPC に `const ScenePlacement&`、敵に `const SpawnerDesc&` を渡します。`FieldSceneBase` が上記の生成関数をこの形式に変換します。名前は配置 JSON の `type` と一致させます。未登録の種類はログを出して生成をスキップします。
- 静的オブジェクトは読み込み時に生成します。`SpawnCharacters()` で Player を作った後に NPC、敵の順で生成します。既存の個体をその場でプレビューするには、生成時に `BindPreview(item.position, object)` を呼びます。参照先はシーン終了まで保持します。
- `LoadLayout<Scene>` の型は保存後に再生成するシーンです。引数なしで構築できる具体的な型を指定します。パスはゲームの Assets からの相対指定です。

### 配置と保存

1. F10 でゲームを止めます。行を選ぶとカメラが配置座標を向きます。Orbit と Distance で見やすい角度にします。
2. **+ Static**、**+ NPC**、**+ Spawn** で種類を選びます。選択中の座標、未選択なら原点に追加します。**Duplicate** は X を 1 ずらして複製します。Player は追加・複製・削除できません。
3. XYZ をドラッグするか、左右のボタンで 0.1 ずつ動かします。**Ground Snap** は原点の Y を地形の高さに合わせます。モデルの中心と足元が異なる場合は Y を微調整します。Yaw は度数法です。
4. 敵は難易度補正前の出現地点を編集します。Radius は複数体の配置半径、Max alive は同時出現数です。**Use group delay** で地点固有の待ち時間を解除します。新しい種類の初期再出現時間は 10 秒です。
5. **Save JSON + restart** で配置を保存し、ステージを再起動します。追加・削除や出現設定は再起動後に反映します。外部変更があると上書きを中止します。ボタンにカーソルを置くと保存パスが分かります。実行用コピーに保存した場合は再ビルド前にソース側にも反映してください。

**Reset** は選択行、**Reset All** は全配置を編集前に戻します。F10 で閉じると未保存の変更を破棄してゲームを再開します。**Reload** はディスクの設定でステージを再起動します。旧形式の `repeat` は読み込めますが、保存時は個別の配置に展開されます。
