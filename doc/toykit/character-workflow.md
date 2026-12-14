# 新しいゲームでキャラクターを作り、フィールドに配置する

[制作ガイド](README.md) · [Character Designer の操作](../../tools/CharacterDesigner/README.md) · [フィールドの作り方](field.md)

草原を歩くゲーム **Meadow** を例に、案内役の Guide を 1 人、敵の Scout を 1 体配置します。最後に Scout を複製し、C++ を変更せずに別の敵を追加できることを確かめます。

| 作業するタイミング | 作るもの | 担当する内容 |
|---|---|---|
| ゲームを立ち上げるとき | `Entry.h` | プレイヤーの選択、入力、NPC と敵の生成・更新、F10 の接続 |
| 種類を増やすとき | Character Designer で `Characters/<ID>.json` | モデル、モーション、能力、Role、標準行動 |
| ステージを作るとき | Scene Viewer で `Field/Meadow.json` | 出現位置、向き、数、再出現の間隔 |

**標準の NPC と Enemy は、初期実装の後は JSON の保存と配置だけで追加できます。** すでに対応済みのゲームで作業する場合は [配置の手順](#place) へ進んでください。

## 1. 素材と空のステージを用意する

[環境構築](../setup/README.md) を済ませ、リポジトリ直下の `Game` に次の構成を作ります。Meadow は説明用のゲーム名です。地面とアニメーション付きモデルは手元の素材を使ってください。

```text
Game/Meadow/
├── Entry.h
└── Assets/
    ├── Characters/       ← 空でも Designer で選択できる
    ├── Models/           ← キャラクターのモデルと関連素材
    └── Field/
        ├── ground.glb
        └── Meadow.json
```

最初の `Field/Meadow.json` に以下を保存します。地面が原点を含む想定です。地形に合わせて player の座標を変更してください。

```json
{
  "player": { "position": [0, 2, 0], "yaw": 0 },
  "npcs": [],
  "spawners": []
}
```

**Designer とゲームは同じ作業ディレクトリから起動します。** 開発中はリポジトリ直下を使うと、双方が同じ `Game/Meadow/Assets/` を参照できます。ビルド先で起動するとコピー側を編集することがあります。再ビルド前に保存先を確認してください。

## 2. まず 3 種類を Designer で作る

ランチャーの **ツール → Character Designer** で **Meadow** を選びます。候補にない場合は `Assets/Characters/` を作成して **Refresh** を押します。**New** でモデルを開き、**Animation** でクリップを割り当て、**Test Character** で動作を確認して **Save** します。同じモデルを使う場合は **Save As** で複製できます。

| ID | Role | 最初に試す設定 | 使われる場所 |
|---|---|---|---|
| Hero | Player | 移動、ジャンプ、攻撃のモーション | ゲームが Hero.json を指定し、初期位置を player から取得 |
| Guide | NPC | Combat stats をオフ、Routine を Idle | **+ NPC** で 1 人ずつ配置 |
| Scout | Enemy | Combat stats をオン、Wander と OnSight | **+ Spawn** で出現地点を配置 |

ID はファイル名の拡張子を除いた部分と一致させます。表示名は日本語でも構いません。たとえば ID が `Guide`、Name が「案内人」なら、配置に保存されるのは `Guide` です。Role が None の定義は候補に出ません。

## 3. ゲームに生成と更新を組み込む

以下の **2 つのコードを順番に同じ `Game/Meadow/Entry.h` に書きます**。まず、シーン開始時に地面を置き、`RegisterCharactersFromAssets` に種類ごとの登録処理を渡します。続いて `LoadLayout` でステージを読み込みます。

```cpp
#pragma once
#include "ToyKit.h"
#include "Asset/AssetManager.h"
#include <iostream>

namespace meadow {
namespace ch = toy::kit::character;

class MeadowScene final : public toy::kit::IScene
{
    // NPC と敵が参照する Hero を最後に破棄する。
    std::unique_ptr<ch::Player> hero;
    std::vector<std::unique_ptr<ch::NPC>> npcs;
    toy::kit::SpawnGroup<ch::Enemy> enemies;
    std::vector<toy::kit::Spawner<ch::Enemy>> spawners;

    void DefineWorld() override
    {
        SetPlayArea(PlaceGround({.model = "Field/ground.glb"}));
        RegisterCharactersFromAssets([this](const std::string& id,
                                             const ch::CharacterEntry& entry) {
            if (entry.role == ch::CharacterRole::NPC)
            {
                RegisterNPC(id, [this, make = ch::MakeNPCFactory(entry.path)]
                            (const toy::kit::ScenePlacement& item) {
                    if (!hero) return;
                    auto npc = make(GetApp(), item.position, &hero->GetBody());
                    if (!npc) return;
                    auto& body = npc->GetBody();
                    body.SetRotation(item.rotation);
                    if (item.scale) body.SetScale(*item.scale);
                    BindPreview(item.position, &body);
                    npcs.push_back(std::move(npc));
                });
            }
            else if (entry.role == ch::CharacterRole::Enemy)
            {
                RegisterEnemy(id, [this, make = ch::MakeEnemyFactory(entry.path)]
                              (const toy::kit::SpawnerDesc& group) {
                    if (!hero) return;
                    auto& spawner = spawners.emplace_back(group.respawnDelaySec,
                        [this, make](const Vector3& pos) mutable {
                            if (!make) return std::unique_ptr<ch::Enemy>{};
                            auto enemy = make(GetApp(), pos, &hero->GetBody());
                            if (!enemy) make = nullptr; // 読み込み失敗時の毎フレーム再試行を防ぐ
                            return enemy;
                        });
                    for (const auto& point : group.points) spawner.AddPoint(point);
                });
            }
        });
        LoadLayout<MeadowScene>("Field/Meadow.json");
    }

    void SpawnCharacters() override
    {
        const auto* scene = GetSceneDesc();
        auto c = ch::LoadCharacter(*GetApp(), "Characters/Hero.json");
        if (!scene || !scene->player || !c || c->role != ch::CharacterRole::Player)
        {
            std::cerr << "Check Meadow.json player and Hero.json Role\n";
            return;
        }
        const auto& start = *scene->player;
        hero = ch::CreatePlayer(*c, GetApp(), start.position);
        hero->GetBody().SetRotation(start.rotation);
        if (start.scale) hero->GetBody().SetScale(*start.scale);
        BindPreview(start.position, &hero->GetBody());
    }

    void ProcessInput(const toy::InputState& input) override
    {
        if (hero) hero->ProcessInput(input);
    }

    void Update(float dt) override
    {
        if (hero) hero->Update(dt);
        for (auto& npc : npcs) npc->Update(dt);
        for (auto& spawner : spawners) spawner.Update(dt, enemies);
        enemies.Update(dt, [](const toy::kit::Humanoid& body) {
            return body.IsMovable() && !body.IsPlayingAnimationOnce();
        });
    }
};
} // namespace meadow
```

**登録と生成には時間差があります。** `DefineWorld` で候補と生成関数が揃い、`SpawnCharacters` で Hero が生まれます。その後、`IScene` が配置 JSON の `npcs`、`spawners` の順で登録関数を呼びます。敵は `Spawner::Update` で初めて出現し、退場後も同じ生成関数を使います。

この例は配置した座標をそのまま使います。斜面や高低差のある地形では **Ground Snap** で高さを調整してください。複数体を半径内に広げる場合は、各出現位置の高さをゲーム側で求めると地形に合わせられます。

## 4. F10 を接続して起動する

`Entry.h` に次を追記します。編集画面が開いている間はゲーム側の操作を止めます。

```cpp
namespace meadow {
class App final : public toy::Application
{
    std::unique_ptr<toy::kit::GameFlow> flow;

public:
    App() { GetAssetManager()->SetAssetsPath("Game/Meadow/Assets/"); }
    const char* GetGameWindowTitle() const override { return "Meadow"; }

    void InitGame() override
    {
        flow = std::make_unique<toy::kit::GameFlow>(this);
        flow->SetInitialScene(std::make_unique<MeadowScene>());
    }

    void ProcessInput(const toy::InputState& input) override
    {
        if (GetEnableDebug() &&
            input.Keyboard.GetKeyState(SDL_SCANCODE_F10) == toy::EPressed)
        {
            flow->ToggleSceneEditor();
            return;
        }
        if (!flow->IsSceneEditorOpen()) flow->ProcessInput(input);
    }

    void UpdateGame(float dt) override { flow->Update(dt); }
    void ShutdownGame() override { if (flow) flow->Shutdown(); }
};
} // namespace meadow

namespace game_entry::Meadow {
using Application = meadow::App;
inline constexpr char DisplayName[] = "Meadow";
}
```

`Game/Settings/System/Application_Settings.json` の `debug.enabled` を有効にし、[ビルド手順](../setup/README.md) に沿って `PrepareRun` をビルドします。ランチャーで **Meadow** を選ぶか、実行ファイルに `--game Meadow` を渡します。最初は Hero だけが登場します。フェードが終わったら、移動できることと F10 で Scene Viewer が開くことを確認します。

<a id="place"></a>
## 5. NPC と敵を配置する

1. **F10** を押します。起動後にキャラクターを追加した場合は **Refresh Characters** を押します。編集中の配置は残ります。
2. **+ NPC → Guide** を選び、Hero から少し離れた場所に移動します。**Ground Snap** で地面に合わせます。
3. **+ Spawn → Scout** を選び、別の位置に移動します。新しい行は選択中の座標を引き継ぐので、Guide と重ならないようにします。
4. **Save JSON + restart** で保存します。再起動後、Guide がその場に立ち、Scout が徘徊することを確認します。
5. Designer で Scout を **Save As** して ID を `Guard` に変え、Routine を Idle にして保存します。ゲームで **F10 → Refresh Characters → + Spawn** を開き、Guard が追加されていれば、再ビルドなしで種類を増やせています。

保存後の `Field/Meadow.json` は次のようになります。座標は一例です。

```json
{
  "player": { "position": [0, 2, 0], "yaw": 0 },
  "npcs": [{ "type": "Guide", "position": [3, 0, 0] }],
  "spawners": [
    { "type": "Scout", "points": [{ "position": [10, 0, 5] }], "respawnDelaySec": 10 }
  ]
}
```

同じ Scout をもう 1 体置くなら出現地点を追加します。すべての Scout の能力を調整するなら `Characters/Scout.json` を Designer で編集します。1 体だけ別の能力にするなら Guard のように別 ID を作ります。

## 6. 変更を反映する

| やりたいこと | 操作 |
|---|---|
| 新しい ID を候補に出す | **Refresh Characters**。生成済みの個体はそのまま残ります |
| 保存済みの能力やモーションを今いる個体に反映する | **Reload** でディスクから再起動します。未保存の配置があれば先に **Save JSON + restart** を使います |
| 配置を確定する | **Save JSON + restart**。F10 で閉じると未保存の配置は破棄されます |
| Role を NPC から Enemy に変える | 候補を更新し、元の NPC 配置を削除して **+ Spawn** で置き直します |

行に **!** が付いたら、配置の `type`、ファイル名、定義の `id` と Role を確認します。参照先が見つからない行は保存しても残ります。候補にあるのに生成されない場合は、Hero が動いているか、モデルのクリップ番号や JSON のエラーがログに出ていないかを確認します。定義を修正したら **Reload** します。

## 7. ゲーム固有のルールを足す

ボスだけに専用 AI が必要なら、`DefineWorld` で自動登録より先に `RegisterEnemy("Boss", ...)` を呼びます。コールバックは `const toy::kit::SpawnerDesc&` を受け取ります。手動登録した ID は **Refresh Characters** の後も優先されます。プレイヤーを選択式にする場合は、`SpawnCharacters` で読み込む Hero のパスを選択結果に合わせます。

複数ステージで同じルールを使う場合は、生成・更新処理を共通のシーン基底クラスに移し、各ステージに地形と配置ファイルの選択を残します。[生成 API](../reference/toykit/05-kit-character.md) と [既存作品での実装例](../examples/onitaiji-character-loading.md) も参照してください。
