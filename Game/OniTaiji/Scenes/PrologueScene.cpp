#include "KitCore/StudioPaths.h"
#include "PrologueScene.h"
#include "KitBehavior/MakeAgent.h"
#include "KitCharacter/CharacterFactory.h"
#include "ToyLib.h"

namespace onitaiji {

void PrologueScene::RegisterCast(const std::string& id, toy::kit::TargetHandle& handle)
{
    // プレイヤーも演者として配置し、操作や戦闘 AI は持たせない。
    RegisterNPC(id, [id, &handle](toy::Application* app, const Vector3& pos, toy::kit::Prefab*)
        -> std::unique_ptr<toy::kit::IAgent>
    {
        auto data = toy::kit::character::LoadCharacter(*app, toy::kit::StudioPaths::Character(id));
        if (!data) return nullptr;
        auto desc = toy::kit::character::MakeNPCDesc(*data);
        desc.displayName.clear();
        auto actor = toy::kit::MakeAgent(app, desc, nullptr, pos);
        actor->GetBody().PlayAnimation(desc.idleClip);
        handle = actor->GetBody().GetTargetHandle();
        return actor;
    });
}

void PrologueScene::DefineWorld()
{
    RegisterCast("Toby", mHero);
    RegisterCast("Master", mMaster);
}

void PrologueScene::DefineUI()
{
    auto* hero = mHero.Resolve();
    auto* master = mMaster.Resolve();
    if (!hero || !master)
    {
        SDL_Log("Prologue: missing Toby or Master");
        RequestChange("Title");
        return;
    }
    const auto center = (hero->GetPosition() + master->GetPosition()) * .5f;
    auto* camera = CreateActor<toy::Actor>()->CreateComponent<toy::FixedCameraComponent>();
    const auto* eye = FindMarker("OpeningEye");
    const auto* target = FindMarker("OpeningTarget");
    if (eye && target && !(eye->position - target->position).IsZero())
        camera->LookAt(eye->position, target->position);
    else
        camera->LookAt(center + Vector3(7.f, 3.f, 1.f), center + Vector3(0, 1.f, 0));
    GetApp()->GetCameraManager()->SetActiveCamera(camera);

    // ナレーションと会話で共用するメッセージボックスを作る。
    toy::MessageBoxActor::Desc box;
    box.font = GetApp()->GetAssetManager()->GetFont("ToyKit/Font/rounded-mplus-1c-bold.ttf", 24);
    mDialogue = CreateDialogue("MessageBox", box);
}

void PrologueScene::Update(float dt)
{
    if (!mDialogue || mIntroSeconds <= 0.f) return;
    mIntroSeconds -= dt;
    if (mIntroSeconds > 0.f) return;

    if (!mDialogue->Play("Prologue", {"Toby", mHero}, {"Master", mMaster},
        [this](const std::string& signal) {
            RequestChange(signal == "GoField" ? "Field" : "Title");
        }, {.duration = 1.f}))
    {
        RequestChange("Title");
    }
}

} // namespace onitaiji
