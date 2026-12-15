#include "FieldSceneBase.h"
#include "KitBehavior/MovementUtil.h"
#include "Render/IRenderer.h"
#include "UI/UIScreen.h"
#include <algorithm>
#include <cmath>
#include <functional>
#include <utility>

namespace onitaiji {

// 会話 UI の下に積み、復帰が完了するまで通常の追従カメラと操作を停止する。
class DialogueShot final : public toy::UIScreen
{
public:
    explicit DialogueShot(toy::Application* app) : UIScreen(app)
    {
        SetPausesGame(true);
        SetModal(true);
    }

    void Begin(toy::kit::Prefab& player, toy::kit::Prefab& master)
    {
        const auto playerPos = player.GetPosition();
        const auto masterPos = master.GetPosition();
        Vector3 towardPlayer = playerPos - masterPos;
        towardPlayer.y = 0.f;
        if (towardPlayer.IsZero()) towardPlayer = Vector3::UnitZ;
        towardPlayer.Normalize();

        // 二人を斜め横から捉える。師匠の顔が見えやすい側を選び、足元に会話枠の余地を取る。
        Vector3 side = Vector3::Cross(Vector3::UnitY, towardPlayer);
        if (Vector3::Dot(side, master.GetForward()) < 0.f) side = side * -1.f;
        const auto center = (playerPos + masterPos) * .5f;
        const auto eye = center + side * 4.5f + towardPlayer * 2.2f + Vector3(0, 2.1f, 0);
        const auto target = center + Vector3(0, 1.25f, 0);

        mPlayerTurn = Turn(player, towardPlayer * -1.f);
        mMasterTurn = Turn(master, towardPlayer);
        mFacing = 0.f;

        auto* renderer = GetApp()->GetRenderer();
        mOriginal = renderer->GetViewMatrix();
        auto world = mOriginal;
        world.Invert();
        const auto start = world.GetTranslation();
        const auto forward = world.GetZAxis();
        // 元の視線上に注視点を置いて、補間開始時の画角を保つ。
        mFromTarget = start + forward * std::max(1.f, Vector3::Dot(target - start, forward));
        mToTarget = target;
        mFromArm = start - mFromTarget;
        mToArm = eye - target;
        mYaw = std::atan2(mFromArm.x, mFromArm.z);
        mTurn = std::remainder(std::atan2(mToArm.x, mToArm.z) - mYaw, Math::TwoPi);
        mElapsed = mWeight = 0.f;
        mReturning = false;
        PushToUIStack();
    }

    void Return(std::function<void()> done)
    {
        if (!IsOnUIStack()) { done(); return; }
        mDone = std::move(done);
        mReturning = true;
        mReturnFrom = mWeight;
        mReturnFacing = mFacing;
        mElapsed = 0.f;
    }

    void Cancel()
    {
        mDone = {};
        if (!IsOnUIStack()) return;
        FaceEachOther(0.f);
        GetApp()->GetRenderer()->SetViewMatrix(mOriginal);
        RemoveFromUIStack();
    }

    void UpdateActor(float dt) override
    {
        if (!IsOnUIStack() || (!mReturning && mWeight >= 1.f)) return;
        constexpr float duration = .6f;
        mElapsed += dt;
        const float seconds = mReturning ? duration * std::sqrt(mReturnFrom) : duration;
        const float t = seconds > 0 ? std::min(1.f, mElapsed / seconds) : 1.f;
        if (mReturning && t >= 1.f)
        {
            auto done = std::move(mDone);
            Cancel();
            if (done) done();
            return;
        }
        const float ease = t * t * (3.f - 2.f * t);
        mWeight = mReturning ? mReturnFrom * (1.f - ease) : ease;
        // 寄りの前半で向き合い、早送り時も現在の向きから復帰する。
        const float turn = std::min(1.f, t * 2.f);
        FaceEachOther(mReturning ? mReturnFacing * (1.f - ease) : turn * turn * (3.f - 2.f * turn));
        // 二人の間を横切らないよう、水平距離と最短の回転角を別々に補間する。
        const auto target = Vector3::Lerp(mFromTarget, mToTarget, mWeight);
        const float radius = Math::Lerp(std::hypot(mFromArm.x, mFromArm.z),
                                        std::hypot(mToArm.x, mToArm.z), mWeight);
        const float yaw = mYaw + mTurn * mWeight;
        const Vector3 arm(std::sin(yaw) * radius, Math::Lerp(mFromArm.y, mToArm.y, mWeight),
                          std::cos(yaw) * radius);
        GetApp()->GetRenderer()->SetViewMatrix(Matrix4::CreateLookAt(target + arm, target, Vector3::UnitY));
    }

private:
    struct Turn
    {
        toy::kit::TargetHandle actor;
        Quaternion from, to;

        Turn() = default;
        Turn(toy::kit::Prefab& body, const Vector3& direction)
            : actor(body.GetTargetHandle()), from(body.GetRotation()),
              to(Vector3::UnitY, std::atan2(direction.x, direction.z)) {}

        void Apply(float weight) const
        {
            if (auto* body = actor.Resolve())
                body->SetRotation(weight == 0.f ? from : Quaternion::Slerp(from, to, weight));
        }
    };

    void FaceEachOther(float weight)
    {
        mFacing = weight;
        mPlayerTurn.Apply(weight);
        mMasterTurn.Apply(weight);
    }

    Turn mPlayerTurn, mMasterTurn;
    float mFacing = 0, mReturnFacing = 0;
    Matrix4 mOriginal;
    Vector3 mFromTarget, mToTarget, mFromArm, mToArm;
    float mYaw = 0, mTurn = 0, mElapsed = 0, mWeight = 0, mReturnFrom = 0;
    bool mReturning = false;
    std::function<void()> mDone;
};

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

void FieldSceneBase::RegisterMaster(const std::string& eventID)
{
    auto create = toy::kit::character::MakeNPCFactory("Studio/Characters/Master.json");
    RegisterNPC("Master", [this, create, eventID](toy::Application* app, const Vector3& pos, toy::kit::Prefab* player)
    {
        auto npc = create(app, pos, player);
        if (npc)
        {
            auto& body = npc->GetBody();
            mMaster = body.GetTargetHandle();
            mTalkTrigger = body.CreateEventTrigger({.eventID = eventID});
            mTalkTrigger->OnTriggered().Connect([this](const auto& event) { PlayScenario(event.eventID); });
        }
        return npc;
    });
}

//-----------------------------------------------------------------------------
// DefineUI — 時刻表示・師匠との会話・移動確認ダイアログ
//-----------------------------------------------------------------------------
void FieldSceneBase::DefineUI()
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

    mTalkHint = CreateHudText("InteractionHint", {Vector2(470, 590), Vector2(340, 32)}, [this] { return CanTalkToMaster(); });
    mTalkHint->SetText("［A ／ Z］師匠に話しかける");

    toy::MessageBoxActor::Desc box;
    box.font = fnt;
    box.layout.anchor = toy::UIAnchor::Bottom;
    box.layout.offset = Vector2(0, -24);
    box.layout.size = Vector2(720, 160);
    box.pauseGame = true;
    box.enableBToClose = false;
    mDialogueShot = CreateActor<DialogueShot>();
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

bool FieldSceneBase::CanTalkToMaster() const
{
    auto* master = mMaster.Resolve();
    if (!master || !master->IsActive() || !mPlayer || !mDialogue || !mTalkTrigger || mDialogue->IsOpen() || mDialogueShot->IsOnUIStack()) return false;
    const auto& player = mPlayer->GetBody();
    constexpr float radius = 3.5f;
    return player.IsMovable() && player.IsGrounded()
        && (player.GetPosition() - master->GetPosition()).LengthSq() <= radius * radius;
}

void FieldSceneBase::UnloadScene()
{
    if (mDialogueShot) mDialogueShot->Cancel();
}

void FieldSceneBase::PlayScenario(const std::string& eventID)
{
    try
    {
        const auto& scenario = mScenarios.Get(eventID);
        auto* master = mMaster.Resolve();
        if (!master || !mPlayer || mDialogueShot->IsOnUIStack()) return;
        mDialogueShot->Begin(mPlayer->GetBody(), *master);
        mScenario.Play(*mDialogue, scenario, [this](const std::string& signal)
        {
            mDialogueShot->Return([this, signal] {
                if (signal == "GoSnow") RequestChange("Snow");
                else if (signal == "GoField") RequestChange("Field");
            });
        });
    }
    catch (const std::exception& error)
    {
        mDialogueShot->Cancel();
        SDL_Log("Scenario %s: %s", eventID.c_str(), error.what());
    }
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
    // 会話を始めたフレームは、同じ A ボタンでジャンプしない。
    if (input.IsButtonPressed(toy::GameButton::A) && CanTalkToMaster())
    {
        mTalkTrigger->Fire();
        return;
    }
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
