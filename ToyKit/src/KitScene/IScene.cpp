#include "KitScene/IScene.h"
#include "KitScene/SceneDiagnostics.h"
#include "Camera/FixedCameraComponent.h"
#include "Camera/CameraManager.h"
#include "KitStudio/StudioPaths.h"
#include "KitCore/GameFlow.h"
#include "KitScenario/DialogueController.h"
#include "UI/UIStack.h"
#include "KitEditor/Environment/LightingEditor.h"
#include "Asset/AssetManager.h"
#include "KitPrefab/Prefab.h"
#include "Physics/PhysWorld.h"
#include <filesystem>

namespace toy::kit {

IScene::IScene() = default;

void IScene::ApplyNameBoardDistance(NameBoardDistance distance)
{
    mNameBoard = distance;
    mApp->SetNameBoardDistance(&mNameBoard);
}

void IScene::ReleaseNameBoard()
{
    if (mApp && mApp->GetNameBoardDistance() == &mNameBoard)
        mApp->SetNameBoardDistance(nullptr);
}

IScene::~IScene()
{
    mAudio.Release();
    ReleaseNameBoard();
    mPostEffect.Release();
    ReleaseEnvironment();
}

//============================================================
// Init
//============================================================
void IScene::Init(const SceneContext& ctx)
{
    mApp = ctx.app;
    mPostEffect.Bind(mApp ? mApp->GetRenderer() : nullptr);
    InitScene();
}

bool IScene::UseFixedCamera(const Vector3& eye, const Vector3& target)
{
    if ((eye - target).IsZero()) return false;
    if (!mFixedCamera) mFixedCamera = CreateActor<Actor>()->CreateComponent<FixedCameraComponent>();
    if (auto* player = dynamic_cast<Character*>(mCharacters.Player())) player->SetAutoCamera(false);
    mFixedCamera->LookAt(eye, target);
    mApp->GetCameraManager()->SetActiveCamera(mFixedCamera);
    return true;
}

bool IScene::UseFixedCamera(const std::string& eyeID, const std::string& targetID)
{
    const auto* eye = FindMarker(eyeID);
    const auto* target = FindMarker(targetID);
    return eye && target && UseFixedCamera(eye->position, target->position);
}

//============================================================
// InitScene
//  4フェーズをこの順で呼ぶ。派生Sceneは各フェーズだけを override する。
//============================================================
//=============================================================================
// シーンの初期化
//  環境とワールドを準備し、明示的なレイアウト指定がなければシーン ID から読み込む。
//  ゲーム側のキャラクター登録を済ませてから配置データを適用し、最後に UI を構築する。
//=============================================================================
void IScene::InitScene()
{
    const auto dir = SceneDirectory(GetSceneID(), StudioPaths::Base(*mApp->GetAssetManager()).string());
    if (!dir.empty())
    {
        const auto file = dir + "Environment.json";
        std::error_code ec;
        if (std::filesystem::exists(mApp->GetAssetManager()->ResolvePath(file), ec))
        {
            LoadEnvironment(file);
        }
    }
    const auto audioPath = dir.empty() ? std::string{} : mApp->GetAssetManager()->ResolvePath(dir + "Audio.json").string();
    mAudio.Init(mApp->GetSoundMixer(), audioPath);
    DefineEnvironment();
    DefineWorld();
    if (!dir.empty())
    {
        ReadLayout(dir);
        if (mLayout)
        {
            ApplyNameBoardDistance(mLayout->nameBoard);
            mPostEffect.SetSettings(mLayout->postEffect);
        }
    }
    RefreshCharacters();
    SceneDiagnostics report{*mApp->GetAssetManager()};
    InspectLayout(report, nullptr);
    mLayoutBlocked = report.layoutBlocked;
    for (const auto& issue : report.issues) SDL_Log("[Scene] %s", issue.c_str());
    if (mLayout)
    {
        OnLayoutLoaded();
    }
    SpawnCharacters();
    FollowBoundaryPlayer();
    if (mLayout)
    {
        mCharacters.PlaceLayout(*mLayout);
        BindCaptureTargets();
    }
    mHud.SetWidgetFactory([this] { return CreateActor<Actor>(); });
    DefineUI();
    BindTalks();
    ReloadHud();
    UpdateHud();
}

//============================================================
// Unload
//============================================================
void IScene::Unload()
{
    for (auto& [id, dialogue] : mDialogues) dialogue->Cancel();
    mPendingTalks.clear();
    if (mResultMenu) mResultMenu->Close();
    mResultMenu = nullptr;
    mHud = {};
    mHudSample = nullptr;
    mHudImageActor = nullptr;
    mHudSprites.clear();
    mInteractions.Clear();
    mNPCInteractions.clear();
    mCharacters.Clear();
    mLayoutPlayerDefault.reset();
    mPlayerRequiresCombat = false;
    mPreviewTargets.clear();
    UnloadScene();
    mDialogues.clear();

    if (mHasGround)
    {
        mApp->GetPhysWorld()->SetGroundPolygons({});
        mHasGround = false;
    }

    mFollowPlayer = false;
    mPlayAreaBoundary.clear();
    mFixedCamera = nullptr;
    mStageBackground = nullptr;
    mTerrainArea.reset();
    mPlayArea.reset();
    mAudio.Release();
    ReleaseNameBoard();
    mPostEffect.Release();
    ReleaseEnvironment();
    mWeather.SetLayers(false, false);
    mWeather.SetWeatherDome(nullptr);
    mWeather.SetWeatherOverlay(nullptr);
    DestroyAllActors();
    mSkyWeather = {};
    mApp = nullptr;
}

//============================================================
// DestroyAllActors
//============================================================
void IScene::DestroyAllActors()
{
    for (const auto& handle : mActors)
    {
        if (auto* actor = handle.Resolve())
        {
            actor->DestroyActor();
        }
    }
    mTimedParticles.clear();
    mCaptures.clear();
    for (const auto& [id, handle] : mHudCaptures)
        if (auto* actor = handle.Resolve()) actor->DestroyActor();
    mHudCaptures.clear();
    for (const auto& [id, data] : mCapturePresets) mStaticFactories.erase("Capture/" + id);
    mCapturePresets.clear();
    mActors.clear();
}

} // namespace toy::kit
