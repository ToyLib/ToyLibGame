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

    mShot = CreateActor<toy::kit::DialogueShot>();

    // ナレーションと会話で共用するメッセージボックスを作る。
    toy::MessageBoxActor::Desc box;
    box.font = GetApp()->GetAssetManager()->GetFont("Font/rounded-mplus-1c-bold.ttf", 24);
    //box.layout.anchor = toy::UIAnchor::Bottom;
    //box.layout.offset = Vector2(0, -24);
    //box.layout.size = Vector2(800, 152);
    box.pauseGame = true;
    box.enableBToClose = false;
    mBox = CreateHudMessageBox("MessageBox", box);
}

void PrologueScene::Update(float dt)
{
    if (!mShot || mIntroSeconds <= 0.f) return;
    mIntroSeconds -= dt;
    if (mIntroSeconds > 0.f) return;

    try
    {
        toy::kit::ScenarioCatalog scenarios;
        scenarios.Load(toy::kit::StudioPaths::Base(*GetApp()->GetAssetManager()));
        const auto& scenario = scenarios.Get("Prologue");
        auto* hero = mHero.Resolve();
        auto* master = mMaster.Resolve();
        if (!hero || !master || !mShot->Begin(*hero, *master, {.duration = 1.f}))
            throw std::runtime_error("Cannot start dialogue shot");
        mScenario.Play(*mBox, scenario, [this](const std::string& signal) {
            mShot->Return([this, signal] {
                RequestChange(signal == "GoField" ? "Field" : "Title");
            });
        }, mShot->CameraHandler(*this, {{"Toby", mHero}, {"Master", mMaster}}),
           EnvironmentHandler());
    }
    catch (const std::exception& error)
    {
        SDL_Log("Prologue: %s", error.what());
        mShot->Cancel();
        RequestChange("Title");
    }
}

void PrologueScene::UnloadScene()
{
    if (mShot) mShot->Cancel();
}

} // namespace onitaiji
