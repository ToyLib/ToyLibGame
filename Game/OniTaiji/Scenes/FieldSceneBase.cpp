#include "FieldSceneBase.h"
#include <algorithm>

namespace onitaiji {

toy::TextSpriteComponent* FieldSceneBase::CreateHudText(const std::string& id, const toy::UIRect& fallback, toy::kit::HudBindings::Visible visible)
{
    auto* actor = CreateActor<toy::Actor>();
    auto* text = actor->CreateComponent<toy::TextSpriteComponent>();
    text->SetFont(GetApp()->GetAssetManager()->GetFont("Font/rounded-mplus-1c-bold.ttf", 24));
    Hud().Bind(id, toy::kit::HudSlotType::Text, fallback,
        [text, fallback](const toy::UIRect& rect, const std::string&) {
            text->SetOffset(Vector3(rect.Left(), rect.Top(), 0));
            const float scale = std::min(rect.size.x / fallback.size.x, rect.size.y / fallback.size.y);
            text->SetScale(scale, scale);
        }, std::move(visible), [text](bool show) { text->SetVisible(show); });
    return text;
}

toy::TextSpriteComponent* FieldSceneBase::CreateClock()
{
    auto* text = CreateHudText("Clock", {Vector2(1100, 10), Vector2(160, 32)});
    text->SetColor(Vector3(1, 1, 0));
    return text;
}

void FieldSceneBase::SpawnCharacters()
{
    mPlayer = MakeOnitaijiPlayer(GetApp(), Hud());
    if (!mPlayer)
    {
        RequestChange("Title");
        return;
    }
    auto& player = mPlayer->GetBody();
    player.EnableSensorDebugLines();
    SetCharacterPlayer(player);

    auto* death = player.CreateEventTrigger({.eventID = "PlayerDeath", .once = true});
    death->OnTriggered().Connect([this](const toy::kit::EventTriggeredEvent&)
    {
        RequestChange("Title");
    });
    player.OnDamaged().Connect([death](const toy::kit::DamageEvent& damage)
    {
        if (damage.remainingHp == 0) death->Fire();
    });
}

void FieldSceneBase::ConfigureEnemySpawner(toy::kit::SpawnerDesc& desc)
{
    if (!mDifficulty)
        mDifficulty = LoadDifficulty(GetApp()->GetAssetManager()->GetAssetsPath() + "Settings/Difficulty.json");
    mDifficulty->Apply(desc);
}

void FieldSceneBase::ProcessInput(const struct toy::InputState &input)
{
    if (mPlayer)
    {
        mPlayer->ProcessInput(input);
    }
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
