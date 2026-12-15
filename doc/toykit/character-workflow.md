# 新しいゲームで最初のシーンを作る

[制作ガイド](README.md) · [Character Designer の操作](../../tools/CharacterDesigner/README.md) · [フィールドの作り方](field.md)

草原を歩くゲーム **Meadow** を例に、案内役の Guide を 1 人、敵の Scout を 1 体配置します。Character Designer で登場人物を作り、ゲーム内の **F10 → Scene Editor** で朝の光、音楽、ネームボード、出現位置を調整します。ゲームを起動し直して、同じ草原から遊び始められたら完成です。

| 作業するタイミング | 作るもの | 担当する内容 |
|---|---|---|
| ゲームを立ち上げるとき | `Entry.h` | プレイヤーの選択、入力、NPC と敵の生成・更新 |
| 種類を増やすとき | Character Designer で `Studio/Characters/<ID>.json` | モデル、モーション、能力、Role、標準行動 |
| 景色と音を決めるとき | Environment で `Studio/Scenes/Meadow/Environment.json` | 時刻、天候、照明、霧、ネームボード、BGM |
| ステージを作るとき | Stage と Layout で `Studio/Scenes/Meadow/Layout.json` | 地形、出現位置、向き、数、再出現の間隔 |

**標準の NPC と Enemy は、初期実装の後は JSON の保存と配置だけで追加できます。** すでに対応済みのゲームで作業する場合は [環境の調整](#environment) または [配置の手順](#place) へ進んでください。

## 1. Studio を用意する

[環境構築](../setup/README.md) を済ませ、`Game/Meadow/Assets/Studio/` を作ります。ランチャーで **ツール → Character Designer** を開き、**Meadow** を選びます。候補が 1 件なら自動で開きます。空の Studio でも選択でき、初回に以下の 9 フォルダが作成されます。

| Assets/Studio 以下 | 置くもの | 使う場所 |
|---|---|---|
| `Characters/` | キャラクター定義 JSON | Designer の「編集中」、Layout の NPC と敵 |
| `Models/` | アニメーション付きモデルと関連ファイル | Designer → New |
| `Textures/` | PNG、JPEG、BMP | マーカー画像、パーティクル画像 |
| `Particles/` | [Particle Designer](../../tools/ParticleDesigner/README.md) の定義 JSON | Object Designer、Layout、Environment |
| `SE/` | WAV | Designer → Footstep WAV |
| `Terrain/` | 地形メッシュ | F10 → Stage → Ground |
| `Objects/` | 背景や小物のメッシュ、[Object Designer](../../tools/ObjectDesigner/README.md) の定義 JSON | F10 → Layout → + Static |
| `BGM/` | Ogg Vorbis | F10 → Environment → BGM |
| `Scenes/<シーンID>/` | Layout.json と Environment.json | F10 の保存先 |

この例では地面を `Studio/Terrain/ground.glb`、キャラクターのモデルを `Studio/Models/` に置きます。音楽を使う場合は `Studio/BGM/Meadow.ogg` を用意します。モデルが参照する画像や BIN はモデルとの相対位置を保ちます。素材はサブフォルダに分けられます。候補を開き直すか、Layout の **Refresh Assets** を押すと追加した素材を選べます。

**ゲーム側のアセットルートは `Game/Meadow/Assets/` のままです。** JSON やコードでは `Studio/` から始まる相対パスを使います。フォント、ゲーム専用の UI や Settings は従来どおり Assets 直下に置けます。Studio のないゲームでは従来の読み込み先を使います。既存ゲームに Studio を追加する場合は、定義とシーン設定もまとめて移し、参照パスを更新してください。

ここではゲーム名とシーン ID がどちらも `Meadow` です。前者は `Game/` 直下のフォルダー、後者は `Assets/Studio/Scenes/` 内の保存先を決めます。

この例では Hero の開始地点を読むため、最初の `Studio/Scenes/Meadow/Layout.json` に以下を保存します。`Environment.json` は後でエディタから作成します。地面が原点を含む想定です。地形に合わせて player の座標を変更してください。

```json
{
  "ground": { "model": "Studio/Terrain/ground.glb" },
  "player": { "position": [0, 2, 0], "yaw": 0 },
  "npcs": [],
  "spawners": []
}
```

**Designer とゲームは同じ作業ディレクトリから起動します。** 開発中はリポジトリ直下を使うと、双方が同じ `Game/Meadow/Assets/` を参照できます。ビルド先で起動するとコピー側を編集することがあります。再ビルド前に保存先を確認してください。

## 2. まず 3 種類を Designer で作る

ランチャーの **ツール → Character Designer** で **Meadow** を選びます。候補にない場合は `Assets/Studio/` を作成して **Refresh** を押します。**New** でモデルを開き、**Animation** でクリップを割り当て、**Test Character** で動作を確認して **Save** します。同じモデルを使う場合は **Save As** で複製できます。

| ID | Role | 最初に試す設定 | 使われる場所 |
|---|---|---|---|
| Hero | Player | 移動、ジャンプ、攻撃のモーション | ゲームが Hero.json を指定し、初期位置を player から取得 |
| Guide | NPC | Combat stats をオフ、Routine を Idle | **+ NPC** で 1 人ずつ配置 |
| Scout | Enemy | Combat stats をオン、Wander と OnSight | **+ Spawn** で出現地点を配置 |

ID はファイル名の拡張子を除いた部分と一致させます。表示名は日本語でも構いません。たとえば ID が `Guide`、Name が「案内人」なら、配置に保存されるのは `Guide` です。Role が None の定義は候補に出ません。

## 3. ゲームに生成と更新を組み込む

以下の **2 つのコードを順番に同じ `Game/Meadow/Entry.h` に書きます**。まず、`RegisterCharactersFromAssets` に種類ごとの登録処理を渡します。`DefineWorld()` が終わると ToyKit が自動で地形、当たり判定、配置をまとめて読み込みます。

```cpp
#pragma once
#include "ToyKit.h"
#include "Asset/AssetManager.h"
#include <iostream>

namespace meadow {
namespace ch = toy::kit::character;

class MeadowScene final : public toy::kit::IScene
{
    const char* GetSceneID() const override { return "Meadow"; }

    // NPC と敵が参照する Hero を最後に破棄する。
    std::unique_ptr<ch::Player> hero;
    std::vector<std::unique_ptr<ch::NPC>> npcs;
    toy::kit::SpawnGroup<ch::Enemy> enemies;
    std::vector<toy::kit::Spawner<ch::Enemy>> spawners;

    void DefineWorld() override
    {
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
    }

    void SpawnCharacters() override
    {
        const auto* scene = GetSceneDesc();
        auto c = ch::LoadCharacter(*GetApp(), "Studio/Characters/Hero.json");
        if (!scene || !scene->player || !c || c->role != ch::CharacterRole::Player)
        {
            std::cerr << "Check Layout.json player and Hero.json Role\n";
            return;
        }
        const auto& start = *scene->player;
        hero = ch::CreatePlayer(*c, GetApp(), start.position);
        ConstrainToPlayArea(hero->GetBody());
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

## 4. GameFlow で起動する

`Entry.h` に次を追記します。Scene Editor の F10 は `GameFlow` が処理するため、編集中も入力を渡します。

```cpp
namespace meadow {
class App final : public toy::Application
{
    std::unique_ptr<toy::kit::GameFlow> flow;

public:
    bool UsesEnvironmentShortcut() const override { return false; }
    App() { GetAssetManager()->SetAssetsPath("Game/Meadow/Assets/"); }
    const char* GetGameWindowTitle() const override { return "Meadow"; }

    void InitGame() override
    {
        flow = std::make_unique<toy::kit::GameFlow>(this);
        flow->SetInitialScene(std::make_unique<MeadowScene>());
    }

    void ProcessInput(const toy::InputState& input) override
    {
        flow->ProcessInput(input);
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

`Game/Settings/System/Application_Settings.json` の `debug.enabled` を有効にし、[ビルド手順](../setup/README.md) に沿って `PrepareRun` をビルドします。ランチャーで **Meadow** を選ぶか、実行ファイルに `--game Meadow` を渡します。最初は Hero だけが登場します。フェードが終わったら、移動できることと F10 で Scene Editor が開くことを確認します。

### 他のゲームに組み込むときの確認点

- `GameFlow::ProcessInput()` に編集中も入力を渡します。上の App は `UsesEnvironmentShortcut()` で単独エディタの F9 を無効にし、入口を F10 に揃えています。
- `GetSceneID()` には英字で始まる半角英数字とアンダースコアの ID を返します。起動時に `Environment.json` があれば `DefineEnvironment()` の前に読み込まれます。コードで初期値を用意する場合は、[地面と空の例](field.md) のように `if (GetEnvironment()) return;` を入れると保存値を優先できます。
- タイトルを含む全シーンで F10 を押すと Layout が開きます。地形は Stage、配置は Layout、天候や音楽は Environment で編集します。配置する種類が未登録の場合は対応する追加ボタンが無効になります。ボタンにカーソルを合わせると理由が分かります。

### F10 で地形を選ぶ

**F10 → Stage → Ground** を開き、**Mesh** に `Studio/Terrain/ground.glb` が表示されることを確認します。別の地形を試すには、ファイルを Assets に置き、Mesh の一覧を開き直して選択します。最初の JSON に `ground` がない場合もこの操作で追加できます。

まず **Collision** をオン、**Play Area** を **Auto** にします。変更したら **Save JSON + restart** で反映し、Hero が地面に立つことを確認します。変更前の地形で **Ground Snap** しないよう、NPC の配置は再起動後に行います。[複数の地形と移動範囲の設定](field.md#ground) も参照してください。

<a id="environment"></a>
## 5. 朝の草原を作って保存する

**F10 → Environment** を開きます。画面内表示では右上のパネルをドラッグして、地面や空が見える位置に移動できます。

1. **Time & weather** で **Running** をオフにし、**Start** を朝 8 時にします。保存される開始時刻は Start です。**Now** はプレイ中の時刻を示します。
2. **Dome** をオンにして晴天を選びます。霧の距離を **Manual lighting & fog** で変え、遠くの地面の見え方を確認します。光の色を手動で決めたい場合は Dome をオフにします。
3. **Name board** で **Max Distance** を 30、**Fade Distance** を 5 にします。カメラから離れると最後の 5 の範囲で名前が薄くなり、30 で消えます。常時表示は Max Distance を 0 にします。Designer で **Use Scene Settings** を外したキャラクターは個別設定を使います。
4. 音源を用意した場合は **BGM → Play** で `Studio/BGM/Meadow.ogg` を選び、**Fade In (sec)** を 1 にします。**Preview** で聴きながら **Volume** を調整します。実際の音量は F12 の BGM 音量との掛け算です。試聴の **Stop** は元の曲に戻す操作です。
5. **Environment → Save** を押し、`Game/Meadow/Assets/Studio/Scenes/Meadow/Environment.json` ができたことを確認します。選んだ BGM もここで適用されます。

**Environment の変更は先に保存します。** Stage と Layout は下書きを共有し、どちらから保存してもシーンが再起動し、未保存の環境調整が失われます。

<a id="place"></a>
## 6. NPC と敵を配置する

1. **Layout** タブに切り替えます。閉じている場合は **F10** で開きます。起動後にキャラクターを追加した場合は **Refresh Assets** を押します。編集中の配置は残ります。
2. **+ NPC → Guide** を選び、Hero から少し離れた場所に移動します。**Ground Snap** で地面に合わせます。
3. **+ Spawn → Scout** を選び、別の位置に移動します。新しい行は選択中の座標を引き継ぐので、Guide と重ならないようにします。
4. **Save JSON + restart** で保存します。再起動後、Guide がその場に立ち、Scout が徘徊することを確認します。
5. Designer で Scout を **Save As** して ID を `Guard` に変え、Routine を Idle にして保存します。ゲームで **F10 → Layout → Refresh Assets → + Spawn** を開き、Guard が追加されていれば、再ビルドなしで種類を増やせています。

保存後の `Studio/Scenes/Meadow/Layout.json` は次のようになります。座標は一例です。

```json
{
  "ground": { "model": "Studio/Terrain/ground.glb" },
  "player": { "position": [0, 2, 0], "yaw": 0 },
  "npcs": [{ "type": "Guide", "position": [3, 0, 0] }],
  "spawners": [
    { "type": "Scout", "points": [{ "position": [10, 0, 5] }], "respawnDelaySec": 10 }
  ]
}
```

同じ Scout をもう 1 体置くなら出現地点を追加します。すべての Scout の能力を調整するなら `Studio/Characters/Scout.json` を Designer で編集します。1 体だけ別の能力にするなら Guard のように別 ID を作ります。

## 7. ゲームを終了して保存結果を確かめる

ランチャーから Meadow をもう一度起動します。朝 8 時の光と選んだ曲で始まり、Hero、Guide、Scout が保存した地点に現れるか確かめます。Guide に近づいたり離れたりして、名前が表示される距離も確認します。

| 症状 | 確認する場所 |
|---|---|
| F10 が開かない | `debug.enabled` と App から GameFlow への入力。シーン遷移の終了を待ってから試す |
| 配置を追加できない | 対応する生成関数の登録、Designer の Role、Refresh Assets の実行を確認する |
| Stage と Layout の保存・再起動ができない | シーン ID、起動ログの JSON 読み込みエラー、[再起動方法の登録](field.md#シーン-id-と保存先)を確認する |
| 曲が一覧にない | ゲームの `Assets/Studio/BGM/` 以下に Ogg Vorbis の `.ogg` を置き、曲一覧を開き直す |
| 再ビルド後に設定が戻る | 実行先のコピーだけに保存していないか確認し、変更した JSON と素材をソース側にも反映する |

### 編集を続けるとき

Environment の **Reset** は最後に保存・読み込みした値（初回保存前なら初期値）に戻します。**Reload** はディスクの設定を読み直します。どちらも未保存の環境変更は破棄されます。以下は **Layout** タブの操作です。


| やりたいこと | 操作 |
|---|---|
| 新しい ID を候補に出す | **Refresh Assets**。生成済みの個体はそのまま残ります |
| 保存済みの能力やモーションを今いる個体に反映する | **Reload** でディスクから再起動します。未保存の配置があれば先に **Save JSON + restart** を使います |
| 配置を確定する | **Save JSON + restart**。F10 で閉じると未保存の配置は破棄されます |
| Role を NPC から Enemy に変える | 候補を更新し、元の NPC 配置を削除して **+ Spawn** で置き直します |

行に **!** が付いたら、配置の `type`、ファイル名、定義の `id` と Role を確認します。参照先が見つからない行は保存しても残ります。候補にあるのに生成されない場合は、Hero が動いているか、モデルのクリップ番号や JSON のエラーがログに出ていないかを確認します。定義を修正したら **Reload** します。

## 8. 同じ地形で夜のシーンを作る

1. Environment の **Save As...** に `MeadowNight` を入力します。Stage または Layout のどちらか一方でも同じ ID に **Save As...** します。これで環境と地形・配置の 2 ファイルができます。既存のファイルは上書きできません。
2. ゲーム側で `GetSceneID()` が `MeadowNight` を返すシーンを用意し、GameFlow から起動します。複製直後はまだ Meadow を編集中です。夜の設定を保存する前に、保存先が `Studio/Scenes/MeadowNight/` になっていることを確認します。
3. Start を夜に変更し、**Add point light** で Guide の近くに明かりを置いて保存します。固定光源は Layout の移動に追従しないので、Guide を移したら位置を調整します。

夜の草原でも同じ曲を流すなら **Play** で同じファイルを指定します。昼から移動したときは再生位置を保ち、夜から直接起動しても曲が流れます。会話シーンで直前の曲を引き継ぐなら **Continue**、タイトルで無音にするなら **Stop** を選びます。実例は OniTaiji の [Field](../../Game/OniTaiji/Assets/Studio/Scenes/Field/Environment.json)、[Story](../../Game/OniTaiji/Assets/Studio/Scenes/Story/Environment.json)、[Title](../../Game/OniTaiji/Assets/Studio/Scenes/Title/Environment.json) です。

## 9. ゲーム固有のルールを足す

ボスだけに専用 AI が必要なら、`DefineWorld` で自動登録より先に `RegisterEnemy("Boss", ...)` を呼びます。コールバックは `const toy::kit::SpawnerDesc&` を受け取ります。手動登録した ID は **Refresh Assets** の後も優先されます。プレイヤーを選択式にする場合は、`SpawnCharacters` で読み込む Hero のパスを選択結果に合わせます。

複数ステージで同じルールを使う場合は、生成・更新処理を共通のシーン基底クラスに移し、各ステージに地形と配置ファイルの選択を残します。[生成 API](../reference/toykit/05-kit-character.md) と [既存作品での実装例](../examples/onitaiji-character-loading.md) も参照してください。
