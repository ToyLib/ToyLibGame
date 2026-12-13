#include "FieldSceneBase.h"
#include "../Actors/CharacterFactory.h"
#include "Asset/Animation/AnimationClip.h"
#include <iostream>
#include "../Actors/FieldEffects.h"

namespace onitaiji {

void FieldSceneBase::PlaceCharacter(toy::kit::Prefab& body, const toy::kit::ScenePlacement& item)
{
    body.SetPosition(item.position);
    body.SetRotation(item.rotation);
    if (item.scale) body.SetScale(*item.scale);
    ConstrainToPlayArea(body);
}

void FieldSceneBase::SpawnCharacters()
{
    mPlayer = MakeOnitaijiPlayer(GetApp());
    const auto* scene = GetSceneDesc();
    if (scene && scene->player) PlaceCharacter(mPlayer->GetBody(), *scene->player);
    else ConstrainToPlayArea(mPlayer->GetBody());
}

// IScene は同じIDの最初の登録を保持する。ユーザー設定、配布用JSON、
// 各シーンの標準Factoryの順で登録し、再スポーン時にも同じ設定を使う。
void FieldSceneBase::RegisterCharacterFiles()
{
    namespace fs = std::filesystem;
    const fs::path root = GetApp()->GetAssetManager()->GetAssetsPath();
    auto registerFile = [&](const fs::path& file)
    {
        const auto c = ReadCharacter(file);
        const fs::path model(c.model);
        if (file.stem() != c.id ||
            (!c.npc && (model.parent_path() != "Monsters/Big" || model.extension() != ".gltf" ||
                        !ValidId(model.stem().string()))) ||
            !fs::is_regular_file(root / model))
            throw std::runtime_error("Invalid character ID or model");
        if (c.npc)
        {
            auto mesh = GetApp()->GetAssetManager()->GetMesh(c.model);
            if (!mesh || size_t(std::max(c.idle, c.flee)) >= mesh->GetAnimationClips().size())
                throw std::runtime_error("Invalid NPC animation");
            RegisterNPC(c.id, [c](auto* app, const auto& pos, auto* target) {
                return CreateNPC(c, app, pos, target);
            });
        }
        else
        {
            RegisterEnemy(c.id, [c](auto* app, const auto& pos, auto* target) {
                return CreateEnemy(c, app, pos, target);
            });
        }
    };

    auto load = [&](auto directory)
    {
        try
        {
            for (const auto& file : CharacterFiles(directory()))
            {
                try { registerFile(file); }
                catch (const std::exception& e) { std::cerr << file << " : " << e.what() << '\n'; }
            }
        }
        catch (const std::exception& e) { std::cerr << "Character directory: " << e.what() << '\n'; }
    };
    load(CharacterDirectory);
    load([&] { return root / "Characters"; });
}

void FieldSceneBase::RegisterNPC(const std::string& type, NPCFactory create)
{
    IScene::RegisterNPC(type, [this, create](const toy::kit::ScenePlacement& item) {
        auto npc = create(GetApp(), item.position, &mPlayer->GetBody());
        PlaceCharacter(npc->GetBody(), item);
        BindPreview(item.position, &npc->GetBody());
        mNPCs.push_back(std::move(npc));
    });
}

void FieldSceneBase::RegisterEnemy(const std::string& type, EnemyPopulation::Factory create)
{
    IScene::RegisterEnemy(type, [this, create](const toy::kit::SpawnerDesc& desc) {
        mEnemies.Spawn(GetApp(), desc, create, &mPlayer->GetBody(),
                       [this](toy::kit::Prefab& body) { ConstrainToPlayArea(body); });
    });
}

void FieldSceneBase::ProcessInput(const struct toy::InputState &input)
{
    if (mPlayer)
    {
        mPlayer->ProcessInput(input);
    }
}

void FieldSceneBase::UpdateCharacters(float deltaTime)
{
    if (mPlayer)
    {
        mPlayer->Update(deltaTime);
    }

    for (auto& npc : mNPCs)
    {
        npc->Update(deltaTime);
    }
    mEnemies.Update(deltaTime);
}

void FieldSceneBase::PlaceBrick(const toy::kit::ScenePlacement& item)
{
    toy::kit::StaticObjectDesc brick;
    brick.model = "Field/brick.glb";
    brick.actorScale = item.scale.value_or(4.0f);
    brick.colliderFlags = toy::C_GROUND | toy::C_WALL | toy::C_CEILING;
    mStaticObjects.push_back(toy::kit::MakeStaticObject(GetApp(), {brick, item.position, item.rotation}));
    BindPreview(item.position, mStaticObjects.back().get());
}

void FieldSceneBase::PlaceWaterEffect(const toy::kit::ScenePlacement& item)
{
    auto* effect = CreateActor<toy::kit::EffectObject>(WaterEffect(), item.position);
    effect->SetActorID(item.type);
    BindPreview(item.position, effect);
    effect->SetRotation(item.rotation);
    if (item.scale) effect->SetScale(*item.scale);
}

void FieldSceneBase::PlaceTree(const toy::kit::ScenePlacement& item)
{
    auto treeActor = CreateActor<toy::Actor>();
    treeActor->SetPosition(item.position);
    BindPreview(item.position, treeActor);
    treeActor->SetRotation(item.rotation);
    treeActor->SetScale(item.scale.value_or(0.02f));
    auto treeBillboard = treeActor->CreateComponent<toy::BillboardComponent>();
    treeBillboard->SetTexture(GetApp()->GetAssetManager()->GetTexture("Field/tree.png"));
    treeBillboard->SetVisible(true);
    treeActor->CreateComponent<toy::GravityComponent>();
    auto treeCollider = treeActor->CreateComponent<toy::ColliderComponent>();
    treeCollider->GetBoundingVolume()->ComputeBoundingVolume(Vector3(-100, -256, -4), Vector3(100, 200, 4));
    treeCollider->SetFlags(toy::C_WALL | toy::C_FOOT);
}

void FieldSceneBase::PlaceMirror(const toy::kit::ScenePlacement& item)
{
    // 鏡を出す
    auto mirrorActor = CreateActor<toy::Actor>();
    mirrorActor->SetPosition(item.position);
    BindPreview(item.position, mirrorActor);
    mirrorActor->SetScale(item.scale.value_or(1.0f));
    mirrorActor->SetRotation(item.rotation);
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

void FieldSceneBase::PlaceWater(const toy::kit::ScenePlacement& item)
{
    // 水面を出す
    auto waterActor = CreateActor<toy::Actor>();
    waterActor->SetPosition(item.position);
    BindPreview(item.position, waterActor);
    waterActor->SetScale(item.scale.value_or(1.0f));
    Quaternion q = Quaternion(Vector3::UnitX, Math::ToRadians(90.0f));
    waterActor->SetRotation(Quaternion::Concatenate(q, item.rotation));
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

void FieldSceneBase::PlaceCampfire(const toy::kit::ScenePlacement& item)
{
    using namespace toy::kit;

    auto base = MakeStaticObject(GetApp(), {
        .desc = {
            .model = "Field/campfire.glb",
            .actorScale = item.scale.value_or(0.02f),
            .colliderFlags = toy::C_GROUND | toy::C_WALL | toy::C_FOOT,
            .useGravity = true,
        },
        .position = item.position,
        .rotation = item.rotation,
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
    };
    auto* effect = CreateActor<EffectObject>(flame, *base);
    effect->SetActorID(item.type);
    auto* sound = effect->CreateComponent<toy::SoundComponent>();
    sound->SetSound("SE/fire.wav");
    sound->SetLoop(true);
    sound->SetVolume(1.0f);
    sound->Enable3DSound(true);
    sound->Play();

    BindPreview(item.position, base.get());
    mStaticObjects.push_back(std::move(base));
}

} // namespace onitaiji
