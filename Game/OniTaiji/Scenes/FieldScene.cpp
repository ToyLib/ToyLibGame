#include "FieldScene.h"
#include <array>
#include "SnowScene.h"
#include "ToyLib.h"
#include "KitBehavior/MovementUtil.h"
#include "../Actors/FieldEffects.h"
#include "../Actors/OnitaijiPlayer.h"
#include "../Actors/Noriko.h"
#include "../Actors/Ninja.h"
#include "../Actors/Bunny.h"

namespace onitaiji {

FieldScene::FieldScene()
{
    
}

FieldScene::~FieldScene() = default;

//-----------------------------------------------------------------------------
// DefineEnvironment — ポストエフェクト / 時間帯 / BGM
//-----------------------------------------------------------------------------
void FieldScene::DefineEnvironment()
{
    toy::PostEffectDesc effectDesc;
    effectDesc.stage0.type = toy::PostEffectType::Sepia;
    effectDesc.stage0.intensity = 0.3f;
    effectDesc.stage1.type = toy::PostEffectType::None;
    effectDesc.stage1.intensity = 1.0f;
    GetApp()->GetRenderer()->SetPostEffect(effectDesc);

    GetApp()->GetTimeOfDaySystem()->SetTimeScale(6000.0f);
    GetApp()->GetTimeOfDaySystem()->SetTime(10.0f, 0.0f);

    GetApp()->GetSoundMixer()->LoadBGM("BGM/MusMus-BGM-112.ogg");
    GetApp()->GetSoundMixer()->PlayBGM();
    GetApp()->GetSoundMixer()->SetBgmVolume(0.5f);

    SetSkyWeather(toy::WeatherType::CLEAR);
}

//-----------------------------------------------------------------------------
// DefineWorld — 地形/プロップ（InitField）
//-----------------------------------------------------------------------------
void FieldScene::DefineWorld()
{
    InitField();
}

//-----------------------------------------------------------------------------
// SpawnCharacters — プレイヤー + エネミー
//-----------------------------------------------------------------------------
void FieldScene::SpawnCharacters()
{
    mPlayer = MakeOnitaijiPlayer(GetApp());
    ConstrainToPlayArea(mPlayer->GetBody());

    // Noriko（プレイヤーが視界に入ったら逃げる。Creature + FleeBehavior の Agent）
    for (int i = 0; i < 2; ++i)
    {
        Vector3 pos(-30.0f + static_cast<float>(i * 10), 3.0f, 10.0f);
        mMonsters.push_back(MakeNoriko(GetApp(), pos, &mPlayer->GetBody()));
        ConstrainToPlayArea(mMonsters.back()->GetBody());
    }

    // ステージの難易度は種類ごとの採用地点数で調整する。
    // 先頭の 3 / 2 地点は従来の配置。地点を増やしても既存の配置は変わらない。
    constexpr size_t ninjaPointCount = 6;
    constexpr size_t bunnyPointCount = 4;
    const std::array<toy::kit::SpawnPointDesc, 6> ninjaPoints{{
        {.position = Vector3(-14, 0,  -8)},
        {.position = Vector3( 50, 0,  32)},
        {.position = Vector3(-32, 0,  68)},
        {.position = Vector3( 38, 0, -24)},
        {.position = Vector3(-72, 0,  -6)},
        {.position = Vector3( 56, 0, -72)},
    }};
    const std::array<toy::kit::SpawnPointDesc, 4> bunnyPoints{{
        {.position = Vector3(-54, 0, -40)},
        {.position = Vector3(  8, 0, -64)},
        {.position = Vector3( 36, 0,  76)},
        {.position = Vector3( 76, 0,   4)},
    }};
    static_assert(ninjaPointCount <= ninjaPoints.size() && bunnyPointCount <= bunnyPoints.size());

    const auto addSpawner = [this](const auto& points, size_t count, float delay, auto create)
    {
        auto& spawner = mSpawners.emplace_back(delay, [this, create](Vector3 pos)
        {
            // 複数体の地点でも各個体の足元で地形を調べる。
            toy::GroundHit ground;
            if (!GetApp()->GetPhysWorld()->GetGroundHitAt(pos, ground))
                return std::unique_ptr<Skirmisher>{};
            pos.y = ground.y + 0.2f;
            auto enemy = create(pos, &mPlayer->GetBody());
            ConstrainToPlayArea(enemy->GetBody());
            return enemy;
        });
        for (size_t i = 0; i < count; ++i)
        {
            spawner.AddPoint(points[i]);
        }
    };

    mSpawners.clear();
    addSpawner(ninjaPoints, ninjaPointCount, 15.0f, [this](const Vector3& pos, auto* player)
    {
        return MakeNinja(GetApp(), pos, player);
    });
    addSpawner(bunnyPoints, bunnyPointCount, 8.0f, [this](const Vector3& pos, auto* player)
    {
        return MakeBunny(GetApp(), pos, player);
    });

    for (auto& spawner : mSpawners) spawner.Update(0.0f, mEnemies);
}

//-----------------------------------------------------------------------------
// DefineUI — 時刻表示・移動確認ダイアログ
//-----------------------------------------------------------------------------
void FieldScene::DefineUI()
{
    auto fnt = GetApp()->GetAssetManager()->GetFont("Font/rounded-mplus-1c-bold.ttf", 24);
    auto uiActor = CreateActor<toy::Actor>();
    uiActor->SetPosition(Vector3(1100.0f, 10.0f, 0.0f)); // 2Dスクリーン座標として扱う

    auto text = uiActor->CreateComponent<toy::TextSpriteComponent>();
    text->SetFont(fnt);
    text->SetFormat("");
    text->SetColor(Vector3(1.0f, 1.0f, 0.0f)); // 黄
    mTextComp = text;

    // シーン移動の確認ダイアログ（ポーズメニューの「移動」から開く）
    toy::ConfirmDialogActor::Desc confirmDesc;
    confirmDesc.font = GetApp()->GetAssetManager()->GetFont("Font/rounded-mplus-1c-bold.ttf", 22);
    confirmDesc.pauseGame = true;   // 確認中はキャラや時間を止める
    mConfirm = CreateActor<toy::ConfirmDialogActor>(confirmDesc);
}

void FieldScene::ProcessInput(const struct toy::InputState &input)
{
    if (mPlayer)
    {
        mPlayer->ProcessInput(input);
    }
}

// ポーズメニューの「雪原へ移動」→ 確認ダイアログ（メニューの上に重ねる）
// ・「いいえ」ならポーズメニューに戻る
std::vector<toy::kit::PauseMenuItem> FieldScene::GetPauseMenuItems()
{
    toy::kit::PauseMenuItem move;
    move.label     = "雪原へ移動";
    move.closeMenu = false;   // 確認中もメニューを開いたままにする
    move.onSelect  = [this]()
    {
        mConfirm->Open("雪原へ移動しますか？",
                       [this](bool yes)
                       {
                           if (yes)
                           {
                               RequestChange(std::make_unique<SnowScene>());
                           }
                       });
    };
    return { move };
}

void FieldScene::Update(float deltaTime)
{
    if (mPlayer)
    {
        mPlayer->Update(deltaTime);
    }

    for (auto &monster : mMonsters)
    {
        monster->Update(deltaTime);
    }

    for (auto& spawner : mSpawners) spawner.Update(deltaTime, mEnemies);

    // 出現・退場はグループに任せ、被弾モーション中も AI に上書きさせない。
    mEnemies.Update(deltaTime, [](const toy::kit::Humanoid& body)
    {
        return body.IsMovable() && !body.IsPlayingAnimationOnce();
    });

    auto h = GetApp()->GetTimeOfDaySystem()->GetHour();
    auto m = GetApp()->GetTimeOfDaySystem()->GetMinute();
    (void)m;

    mTextComp->SetFormat("時刻 {:02} : {:02}  \n", h, 0);

    toy::DebugDraw::Clear();
    toy::DebugDraw::Ray(Vector3(0, 0, -100), Vector3::UnitZ, 200.0f);
    toy::DebugDraw::Ray(Vector3(0, 5, -100), Vector3::UnitZ, 200.0f);
    toy::DebugDraw::Ray(Vector3(-100, 0, 0), Vector3::UnitX, 200.0f);
    toy::DebugDraw::Ray(Vector3(-100, 5, 0), Vector3::UnitX, 200.0f);

    Vector3 pos = mPlayer->GetBody().GetPosition();
    UpdatePlayAreaBoundary(pos);
    toy::DebugDraw::Sphere(pos, 4.0f, 32);
    // toy::DebugDraw::Box(min, max);
}

void FieldScene::InitField()
{
    SetPlayArea(PlaceGround({.model = "Field/ground.glb"}));
    CreatePlayAreaBoundary(Vector3(1.0f, 0.2f, 0.2f));
    PlaceCampfire(Vector3(-8.0f, 0.0f, -30.0f));
    CreateActor<toy::kit::EffectObject>(WaterEffect(), Vector3(8.0f, 4.0f, -30.0f));
    DeployBricks();

    // 木（ビルボード）
    auto treeActor = CreateActor<toy::Actor>();
    treeActor->SetPosition(Vector3(20.0f, 4.5f, -50.0f));
    treeActor->SetScale(0.02);
    auto treeBillboard = treeActor->CreateComponent<toy::BillboardComponent>();
    treeBillboard->SetTexture(GetApp()->GetAssetManager()->GetTexture("Field/tree.png"));
    treeBillboard->SetVisible(true);
    treeActor->CreateComponent<toy::GravityComponent>();
    auto treeCollider = treeActor->CreateComponent<toy::ColliderComponent>();
    treeCollider->GetBoundingVolume()->ComputeBoundingVolume(Vector3(-100, -256, -4), Vector3(100, 200, 4));
    treeCollider->SetFlags(toy::C_WALL | toy::C_FOOT);

    {
        // 鏡を出す
        auto mirrorActor = CreateActor<toy::Actor>();
        mirrorActor->SetPosition(Vector3(20.0f, 0.0f, 15.0f));
        mirrorActor->SetScale(1.0f);
        Quaternion q = Quaternion(Vector3::UnitY, Math::ToRadians(45.0f));
        mirrorActor->SetRotation(q);
        auto capture = mirrorActor->CreateComponent<toy::SceneCaptureComponent>();
        capture->Init({.width = 512, .height = 512, .updateHz = 30});
        capture->SetCaptureMode(toy::CaptureMode::Mirror);

        auto mirrorComp = mirrorActor->CreateComponent<toy::RenderSurfaceComponent>();
        mirrorComp->SetTexture(capture->GetColorTexture());
        mirrorComp->SetScale(10.0f, 10.0f);
        capture->SetSurfaceInfo({.scWidth = 10.f, .scHeight = 10.0f});
        mirrorComp->SetFlip(true, false);
        mirrorComp->SetSurfaceMode(toy::SurfaceMode::Mirror);
    }
    {
        // 水面を出す
        auto waterActor = CreateActor<toy::Actor>();
        waterActor->SetPosition(Vector3(20.0f, -4.0f, 40.0f));
        waterActor->SetScale(1.0f);
        Quaternion q = Quaternion(Vector3::UnitX, Math::ToRadians(90.0f));
        waterActor->SetRotation(q);
        auto waterCapture = waterActor->CreateComponent<toy::SceneCaptureComponent>();
        waterCapture->Init({.width = 512, .height = 512, .updateHz = 30});
        waterCapture->SetCaptureMode(toy::CaptureMode::Water);

        auto waterComp = waterActor->CreateComponent<toy::RenderSurfaceComponent>();
        waterComp->SetTexture(waterCapture->GetColorTexture());
        waterComp->SetScale(40.0f, 40.0f);
        waterCapture->SetSurfaceInfo({.scWidth = 20.f, .scHeight = 20.0f});
        waterComp->SetFlip(true, false);
        waterComp->SetSurfaceMode(toy::SurfaceMode::Water);
        waterComp->SetOpacity(0.7f);
    }
}

//-----------------------------------------------------------------------------
// DeployBricks — レンガの配置を Desc化されたデータ（StaticObjectPlacement の
// 配列）として組み立て、まとめて生成する（設計方針16: Scene構築のDesc化）。
//-----------------------------------------------------------------------------
void FieldScene::DeployBricks()
{
    toy::kit::StaticObjectDesc brickDesc;
    brickDesc.model = "Field/brick.glb";
    brickDesc.toonRender = false;
    brickDesc.actorScale = 4.0f;
    brickDesc.colliderFlags = toy::C_GROUND | toy::C_WALL | toy::C_CEILING;

    std::vector<toy::kit::StaticObjectPlacement> placements;

    for (int i = 0; i < 8; ++i)
    {
        for (int j = 0; j < 5; ++j)
        {
            placements.push_back({brickDesc, Vector3(-80 + 15 * j / 2 + 10 * i * 1.5, 20, 20 + 5 * j * 1.5)});
        }
    }

    for (int i = 0; i < 12; ++i)
    {
        placements.push_back({brickDesc, Vector3(0, -3 + i * 2, -20 + i * 4)});
    }

    for (auto &obj : toy::kit::MakeStaticObjects(GetApp(), placements))
    {
        mStaticObjects.push_back(std::move(obj));
    }
}

void FieldScene::PlaceCampfire(const Vector3& position)
{
    using namespace toy::kit;

    auto base = MakeStaticObject(GetApp(), {
        .desc = {
            .model = "Field/campfire.glb",
            .actorScale = 0.02f,
            .colliderFlags = toy::C_GROUND | toy::C_WALL | toy::C_FOOT,
            .useGravity = true,
        },
        .position = position,
    });

    const EffectObjectDesc flame{
        .particles = EffectObjectDesc::Particles{
            .texture = "Field/fire.png",
            .desc = {
                .mode = toy::ParticleMode::Smoke,
                .maxParticles = 10,
                .particleLife = 0.6f,
                .size = 5.5f,
                .spawnRatePerSec = 30.0f,
                .spawnRampSec = 0.6f,
                .lift = 2.0f,
                .emitterOffset = Vector3(0.0f, -1.0f, 0.0f),
            },
        },
        .pointLight = EffectObjectDesc::PointLight{.color = Vector3(1.0f, 0.5f, 0.0f)},
    };
    auto* effect = CreateActor<EffectObject>(flame, *base);
    auto* sound = effect->CreateComponent<toy::SoundComponent>();
    sound->SetSound("SE/fire.wav");
    sound->SetLoop(true);
    sound->SetVolume(1.0f);
    sound->Enable3DSound(true);
    sound->Play();

    mStaticObjects.push_back(std::move(base));
}

} // namespace onitaiji
