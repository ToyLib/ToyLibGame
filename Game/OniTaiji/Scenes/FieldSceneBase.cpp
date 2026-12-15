#include "FieldSceneBase.h"
#include "TitleScene.h"
#include "KitCharacter/CharacterCatalog.h"
#include "KitCharacter/CharacterFactory.h"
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
    if (!mPlayer)
    {
        RequestChange(std::make_unique<TitleScene>());
        return;
    }
    mPlayer->GetBody().EnableSensorDebugLines();
    const auto* scene = GetSceneDesc();
    if (scene && scene->player) PlaceCharacter(mPlayer->GetBody(), *scene->player);
    else ConstrainToPlayArea(mPlayer->GetBody());
}

void FieldSceneBase::RegisterCharactersFromAssets()
{
    using namespace toy::kit::character;
    IScene::RegisterCharactersFromAssets([this](const std::string& id, const CharacterEntry& entry) {
        if (entry.role == CharacterRole::Companion)
        {
            IScene::RegisterNPC(id, [this, create = MakeCompanionFactory(entry.path)](const toy::kit::ScenePlacement& item) {
                if (!mPlayer) return;
                auto companion = create(GetApp(), item.position, mPlayer->GetBody());
                if (!companion) return;
                PlaceCharacter(companion->GetBody(), item);
                companion->GetBody().EnableSensorDebugLines();
                BindPreview(item.position, &companion->GetBody());
                mCompanions.push_back(std::move(companion));
            });
        }
        else if (entry.role == CharacterRole::NPC)
            RegisterNPC(id, MakeNPCFactory(entry.path));
        else if (entry.role == CharacterRole::Enemy)
            RegisterEnemy(id, MakeEnemyFactory(entry.path, EnemyTargeting::PlayerTeam));
    });
}

void FieldSceneBase::RegisterNPC(const std::string& type, toy::kit::character::NPCFactory create)
{
    IScene::RegisterNPC(type, [this, create](const toy::kit::ScenePlacement& item) {
        if (!mPlayer) return;
        auto npc = create(GetApp(), item.position, &mPlayer->GetBody());
        if (!npc) return;
        PlaceCharacter(npc->GetBody(), item);
        npc->GetBody().EnableSensorDebugLines();
        BindPreview(item.position, &npc->GetBody());
        mNPCs.push_back(std::move(npc));
    });
}

void FieldSceneBase::RegisterEnemy(const std::string& type, EnemyPopulation::Factory create)
{
    IScene::RegisterEnemy(type, [this, create](const toy::kit::SpawnerDesc& desc) {
        if (!mPlayer) return;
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
    for (auto& companion : mCompanions)
    {
        const auto& body = companion->GetBody();
        if (body.IsMovable() && !body.IsPlayingAnimationOnce()) companion->Update(deltaTime);
    }
    mEnemies.Update(deltaTime);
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
    treeBillboard->SetTexture(GetApp()->GetAssetManager()->GetTexture("Studio/Textures/Field/tree.png"));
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

} // namespace onitaiji
