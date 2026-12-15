#include "FieldScene.h"
#include "ToyLib.h"
#include "KitBehavior/MovementUtil.h"

namespace onitaiji {

void FieldScene::OnLayoutLoaded()
{
    CreatePlayAreaBoundary(Vector3(1.0f, 0.2f, 0.2f));
}

//-----------------------------------------------------------------------------
// DefineWorld — 静的オブジェクトとキャラクターの生成処理を登録する
//-----------------------------------------------------------------------------
void FieldScene::DefineWorld()
{
    RegisterStaticObject("Tree", &FieldScene::PlaceTree);
    RegisterStaticObject("Mirror", &FieldScene::PlaceMirror);
    RegisterStaticObject("Water", &FieldScene::PlaceWater);

    auto create = toy::kit::character::MakeNPCFactory("Studio/Characters/Master.json");
    RegisterNPC("Master", [this, create](toy::Application* app, const Vector3& pos, toy::kit::Prefab* player)
    {
        auto npc = create(app, pos, player);
        if (npc)
        {
            auto& body = npc->GetBody();
            mMaster = body.GetTargetHandle();
            mTalkTrigger = body.CreateEventTrigger({.eventID = "MasterTalk"});
            mTalkTrigger->OnTriggered().Connect([this](const auto& event) { PlayScenario(event.eventID); });
        }
        return npc;
    });
}

//-----------------------------------------------------------------------------
// DefineUI — 時刻表示・移動確認ダイアログ
//-----------------------------------------------------------------------------
void FieldScene::DefineUI()
{
    auto fnt = GetApp()->GetAssetManager()->GetFont("Font/rounded-mplus-1c-bold.ttf", 24);
    mTextComp = CreateClock();

    try
    {
        mScenarios.Load(GetApp()->GetAssetManager()->GetAssetsPath());
    }
    catch (const std::exception& error)
    {
        SDL_Log("Scenarios: %s", error.what());
    }

    mTalkHint = CreateHudText("InteractionHint", {Vector2(470, 590), Vector2(340, 32)}, [this] { return mHintVisible; });
    mTalkHint->SetText("［A ／ Z］師匠に話しかける");
    mHintVisible = false;

    toy::MessageBoxActor::Desc box;
    box.font = fnt;
    box.layout.anchor = toy::UIAnchor::Bottom;
    box.layout.offset = Vector2(0, -24);
    box.layout.size = Vector2(720, 160);
    box.pauseGame = true;
    box.enableBToClose = false;
    mDialogue = CreateActor<toy::MessageBoxActor>(box);

    Hud().BindMessageBox("DialogueBox", {Vector2(280, 536), Vector2(720, 160)},
        [this](const toy::UIRect& rect, const toy::kit::HudMessageStyle& style) {
            mDialogue->SetFrameVisible(style.showFrame);
            mDialogue->SetTextInsets(style.start, style.end, style.textOffset);
            toy::UILayout layout;
            layout.offset = rect.pos - toy::GetUIRootRect(GetApp()->GetRenderer()).pos;
            layout.size = rect.size;
            mDialogue->SetLayout(layout);
        }, [this] { return mDialogue->IsOpen() && mDialogue->IsEnabled(); });

    toy::ChoiceListActor::Desc choices;
    choices.font = fnt;
    choices.layout.size = Vector2(250, 0);
    choices.allowCancel = false;
    choices.pauseGame = true;
    mDialogue->AttachChoiceList(CreateActor<toy::ChoiceListActor>(choices));

    // シーン移動の確認ダイアログ（ポーズメニューの「移動」から開く）
    toy::ConfirmDialogActor::Desc confirmDesc;
    confirmDesc.font = GetApp()->GetAssetManager()->GetFont("Font/rounded-mplus-1c-bold.ttf", 22);
    confirmDesc.pauseGame = true;   // 確認中はキャラや時間を止める
    mConfirm = CreateActor<toy::ConfirmDialogActor>(confirmDesc);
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
                               RequestChange("Snow");
                           }
                       });
    };
    return { move };
}

bool FieldScene::CanTalkToMaster() const
{
    auto* master = mMaster.Resolve();
    if (!master || !master->IsActive() || !mPlayer || mDialogue->IsOpen()) return false;
    const auto& player = mPlayer->GetBody();
    constexpr float radius = 3.5f;
    return player.IsMovable() && player.IsGrounded()
        && (player.GetPosition() - master->GetPosition()).LengthSq() <= radius * radius;
}

void FieldScene::ProcessInput(const toy::InputState& input)
{
    // 会話を始めたフレームは、同じ A ボタンでジャンプしない。
    if (input.IsButtonPressed(toy::GameButton::A) && CanTalkToMaster())
    {
        mTalkTrigger->Fire();
        return;
    }
    FieldSceneBase::ProcessInput(input);
}

void FieldScene::PlayScenario(const std::string& eventID)
{
    mHintVisible = false;
    try
    {
        mScenario.Play(*mDialogue, mScenarios.Get(eventID), [this](const std::string& signal)
        {
            if (signal == "GoSnow") RequestChange("Snow");
        });
    }
    catch (const std::exception& error)
    {
        SDL_Log("Scenario %s: %s", eventID.c_str(), error.what());
    }
}

void FieldScene::Update(float deltaTime)
{
    if (!mPlayer) return;
    mPlayer->Update(deltaTime);
    mHintVisible = CanTalkToMaster();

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
    //toy::DebugDraw::Sphere(pos, 4.0f, 32);
    // toy::DebugDraw::Box(min, max);
}

} // namespace onitaiji
