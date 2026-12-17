#include "TitleScene.h"
#include "KitStudio/StudioPaths.h"
#include "FieldSceneBase.h"
#include "../UI/PlayerHud.h"
#include "KitUI/HUD/HudWidgets.h"
#include <utility>

namespace onitaiji {

toy::TextSpriteComponent* FieldSceneBase::CreateHudText(const std::string& id, const toy::UIRect& fallback, toy::kit::HudBindings::Visible visible)
{
    auto font = StandardFont(24);
    return toy::kit::CreateHudText(*CreateActor<toy::Actor>(), Hud(), id, fallback, font, std::move(visible));
}

toy::TextSpriteComponent* FieldSceneBase::CreateClock()
{
    auto* text = CreateHudText("Clock", {Vector2(1100, 10), Vector2(160, 32)});
    text->SetColor(Vector3(1, 1, 0));
    return text;
}

void FieldSceneBase::RegisterMaster(const std::string& eventID)
{
    RegisterNPCTalk("Master", {
        .scenario = eventID,
        .playerRole = "Toby",
        .radius = 3.5f,
        .prompt = "［" + ButtonLabel(toy::GameButton::A) + "］師匠に話しかける",
        .available = [this] { return mPlayer && mPlayer->IsMovable() && mPlayer->IsGrounded(); },
        .onEnd = [this](const std::string& signal) {
            EmitSignal(signal);
        }
    });
}

//-----------------------------------------------------------------------------
// DefineUI — 時刻表示・師匠との会話・移動確認ダイアログ
//-----------------------------------------------------------------------------
void FieldSceneBase::DefineUI()
{
    if (mPlayer && mControls) BindPlayerHud(Hud(), *mPlayer, *mControls);
    auto fnt = StandardFont(24);
    mTextComp = CreateClock();

    CreateInteractionHint("InteractionHint", {Vector2(470, 590), Vector2(340, 32)}, fnt);

    toy::MessageBoxActor::Desc box;
    box.font = fnt;
    box.layout.anchor = toy::UIAnchor::Bottom;
    box.layout.offset = Vector2(0, -24);
    box.layout.size = Vector2(720, 160);
    auto choices = toy::kit::StandardUI::Menu();
    choices.layout.size = Vector2(250, 0);
    mDialogue = CreateDialogue("DialogueBox", box, choices);

    // シーン移動の確認ダイアログ（ポーズメニューの「移動」から開く）
    toy::ConfirmDialogActor::Desc confirmDesc;
    confirmDesc.font = StandardFont();
    confirmDesc.pauseGame = true;   // 確認中はキャラや時間を止める
    mConfirm = CreateActor<toy::ConfirmDialogActor>(confirmDesc);
}

void FieldSceneBase::SpawnCharacters()
{
    mPlayer = SpawnLayoutPlayer("Toby", {
        .requiresCombat = true,
        .fallbackPlacement = {Vector3(0, 30, 0), Quaternion(Vector3::UnitY, Math::ToRadians(180.f))},
        .behavior = [this](const auto& control, toy::kit::CharacterDesc&) {
            auto behavior = std::make_unique<PlayerControlBehavior>(GetApp(), control.motions);
            mControls = behavior.get();
            return behavior;
        }
    });
    if (!mPlayer)
    {
        RequestChange(TitleScene::SceneID);
        return;
    }
    mPlayer->EnableSensorDebugLines();

    mPlayer->OnDamaged().Connect([this](const toy::kit::DamageEvent& damage)
    {
        if (damage.remainingHp == 0) EmitSignal("Dead");
    });
}

void FieldSceneBase::ConfigureEnemySpawner(toy::kit::SpawnerDesc& desc)
{
    if (!mDifficulty)
        mDifficulty = LoadDifficulty(GetApp()->GetAssetManager()->ResolvePath("Settings/Difficulty.json").string());
    mDifficulty->Apply(desc);
}

void FieldSceneBase::UpdatePaused(float deltaTime)
{
    if (!mDialogue || !mDialogue->IsPlaying()) return;
    if (auto* environment = GetEnvironment())
    {
        environment->UpdateParticles(deltaTime, "Snow");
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
    treeBillboard->SetTexture(GetApp()->GetAssetManager()->GetTexture(toy::kit::StudioPaths::Texture("Field/tree.png")));
    treeBillboard->SetShading(toy::BillboardComponent::Shading::SimpleLit);
    treeBillboard->SetEnableFog(true);
    treeBillboard->SetAlphaMask(true);
    treeActor->CreateComponent<toy::GravityComponent>();
    auto treeCollider = treeActor->CreateComponent<toy::ColliderComponent>();
    treeCollider->GetBoundingVolume()->ComputeBoundingVolume(Vector3(-100, -256, -4), Vector3(100, 200, 4));
    treeCollider->SetFlags(toy::C_WALL | toy::C_FOOT);
}

} // namespace onitaiji
