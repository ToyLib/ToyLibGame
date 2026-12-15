#include "KitCore/GameFlow.h"
#include "KitEditor/SceneViewer.h"
#include "Engine/Debug/LightingEditor.h"
#include "KitCore/IScene.h"
#include "Engine/Runtime/InputSystem.h"
#include "Render/IRenderer.h"
#include "Engine/Core/Application.h"
#include "UI/UIStack.h"

namespace toy::kit {

namespace {
void WaitRendererIdleSafe(toy::Application* app)
{
    if (!app)
    {
        return;
    }

    auto* renderer = app->GetRenderer();
    if (!renderer)
    {
        return;
    }

    renderer->WaitIdle();
}
} // namespace

GameFlow::GameFlow(toy::Application* app)
    : mApp(app)
    , mFadeAlpha(0.0f)
    , mFadeOutSec(1.25f)
    , mFadeInSec(1.25f)
{
    mCtx.app = app;
}

void GameFlow::Init()
{

}

void GameFlow::Shutdown()
{
    if (mState == FlowState::Stopped)
    {
        return;
    }

    // 終了フックが呼ばれる前に状態を確定し、新しい遷移要求を止める。
    mState = FlowState::Stopped;
    if (mViewer)
    {
        mViewer->Close();
        mViewer->DestroyActor();
        mViewer = nullptr;
    }
    mPendingScene.reset();
    ClosePauseMenu();
    if (mPauseMenu)
    {
        // Application が所有するため、ここでは入力を外して破棄を予約する。
        mPauseMenu->DestroyActor();
        mPauseMenu = nullptr;
    }

    UnloadCurrentScene();

    mFadeAlpha = 0.0f;
    if (auto* renderer = mApp->GetRenderer())
    {
        renderer->SetFade(mFadeAlpha);
    }
}

void GameFlow::SetInitialScene(std::unique_ptr<IScene> scene)
{
    if (!scene || mCurrentScene || mState != FlowState::Running)
    {
        return;
    }

    mCurrentScene = std::move(scene);
    AttachSceneHooks(mCurrentScene.get());

    // 構築フック内から遷移を要求しても、最初のフェードインが終わるまで予約を保持する。
    mFadeAlpha = 1.0f;
    mState = FlowState::FadeIn;
    mApp->GetRenderer()->SetFade(mFadeAlpha);
    mCurrentScene->Init(mCtx);
}

void GameFlow::AttachSceneHooks(IScene* scene)
{
    if (!scene)
    {
        return;
    }
    
    scene->SetRequestChange(
        [this](std::unique_ptr<IScene> next)
        {
            this->RequestChange(std::move(next)); // ★フェード付きに統一
        }
    );
}

void GameFlow::RequestChange(std::unique_ptr<IScene> next)
{
    if (!next || mState == FlowState::Stopped ||
        (!mCurrentScene && mState != FlowState::LoadScene))
    {
        return;
    }

    // UI の選択コールバックやシーン構築中からも呼ばれる。
    // ここでは予約に徹し、フェードとシーンの差し替えは Update() で進める。
    if (IsSceneEditorOpen()) mViewer->Close();
    mPendingScene = std::move(next);
}

void GameFlow::UnloadCurrentScene()
{
    if (!mCurrentScene)
    {
        return;
    }

    // 終了するシーンから次の遷移を要求できないよう、先にフックを外す。
    // 描画が旧シーンのリソースを使用し終えてから、Actor の破棄を予約する。
    mCurrentScene->SetRequestChange({});
    WaitRendererIdleSafe(mApp);
    mCurrentScene->Unload();
    mCurrentScene.reset();
}

void GameFlow::EnableSceneEditor()
{
    if (!mViewer && mState != FlowState::Stopped)
        mViewer = mApp->CreateActor<SceneViewer>();
}

bool GameFlow::IsSceneEditorOpen() const
{
    return mViewer && mViewer->IsOpen();
}

void GameFlow::ToggleSceneEditor()
{
    if (IsSceneEditorOpen())
    {
        mViewer->Close();
        return;
    }
    if (!mCurrentScene || mState != FlowState::Running || mPendingScene) return;
    if (!mCurrentScene->GetSceneDesc())
    {
        // タイトルなど、配置データがないシーンでは環境だけを編集する。
        if (auto* editor = mApp->GetLightingEditor())
            editor->SetEnabled(!editor->IsEnabled());
        return;
    }
    auto* ui = mApp->GetUIStack();
    if (ui->IsInputCaptured() || ui->IsGamePaused()) return;
    EnableSceneEditor();
    mViewer->Open(*mCurrentScene);
}

void GameFlow::ProcessInput(const InputState& input)
{
    if (mState != FlowState::Running || mPendingScene)
    {
        return;
    }
    if (mViewer && mViewer->IsOnUIStack()) return;
    // ポーズメニューの開閉（Scene には流さない）
    if (HandlePauseToggle(input))
    {
        return;
    }
    // Modal な UI（メッセージ / メニュー等）が入力を占有している間はシーンに流さない
    if (auto* ui = mApp->GetUIStack(); ui && ui->IsInputCaptured())
    {
        return;
    }
    if (mCurrentScene)
    {
        mCurrentScene->ProcessInput(input);
    }
}

void GameFlow::Update(float deltaTime)
{
    switch (mState)
    {
        case FlowState::Running:
            if (mPendingScene)
            {
                ClosePauseMenu();
                mState = FlowState::FadeOut;
                break;
            }

            // PausesGame な UI（確認ダイアログ等）が開いている間はシーンを止める
            if (auto* ui = mApp->GetUIStack(); ui && ui->IsGamePaused())
            {
                break;
            }
            if (mCurrentScene)
            {
                mCurrentScene->Tick(deltaTime);
            }
            break;

        case FlowState::FadeOut:
            mFadeAlpha += deltaTime / mFadeOutSec;
            if (mFadeAlpha >= 1.0f)
            {
                mFadeAlpha = 1.0f;
                mState = FlowState::SwitchScene;
            }
            mApp->GetRenderer()->SetFade(mFadeAlpha);
            break;

        case FlowState::SwitchScene:
            // このフレームは旧シーンの終了だけを行う。UpdateGame() の後に
            // Application が Dead Actor を破棄し、旧コライダーも登録解除される。
            // 次のフレームまで暗転を維持し、新旧コライダーの混在を防ぐ。
            UnloadCurrentScene();
            mState = FlowState::LoadScene;
            break;

        case FlowState::LoadScene:
            mCurrentScene = std::move(mPendingScene);
            AttachSceneHooks(mCurrentScene.get());

            // フェードインに入ってから構築する。構築中の RequestChange() は
            // 新しい予約として残り、通常状態に戻った後で処理される。
            mState = FlowState::FadeIn;
            mCurrentScene->Init(mCtx);
            break;

        case FlowState::FadeIn:
            mFadeAlpha -= deltaTime / mFadeInSec;
            if (mFadeAlpha <= 0.0f)
            {
                mFadeAlpha = 0.0f;
                mState = FlowState::Running;
            }
            mApp->GetRenderer()->SetFade(mFadeAlpha);
            break;

        case FlowState::Stopped:
            break;
    }
}

//============================================================
// ポーズメニュー
//============================================================
void GameFlow::EnablePauseMenu(const PauseMenuDesc& desc)
{
    if (mState == FlowState::Stopped)
    {
        return;
    }

    mPauseDesc    = desc;
    mPauseEnabled = true;

    auto listDesc = mPauseDesc.list;
    listDesc.pauseGame   = true;   // ポーズメニューなので常に止める
    listDesc.allowCancel = true;   // B で再開

    // Scene の CreateActor ではなく Application に直接作る（Scene 切り替えで破棄されない）
    if (!mPauseMenu)
    {
        mPauseMenu = mApp->CreateActor<toy::ChoiceListActor>(listDesc);
    }
}

bool GameFlow::IsPauseMenuOpen() const
{
    return mPauseMenu && mPauseMenu->IsOpen();
}

void GameFlow::ClosePauseMenu()
{
    if (IsPauseMenuOpen())
    {
        mPauseMenu->Close();
    }
}

bool GameFlow::HandlePauseToggle(const InputState& input)
{
    if (!mPauseEnabled || !mPauseMenu)
    {
        return false;
    }
    if (!input.IsButtonPressed(mPauseDesc.toggleButton))
    {
        return false;
    }

    auto* ui = mApp->GetUIStack();

    // 開いている（かつ一番上にいる）ならもう一度押して再開
    // ・確認ダイアログ等が上に重なっている間は閉じない
    if (IsPauseMenuOpen())
    {
        if (ui && ui->GetTop() == mPauseMenu)
        {
            ClosePauseMenu();
            return true;
        }
        return false;
    }

    // 他の UI が入力を占有している間（会話中など）や、ポーズ禁止の Scene では開かない
    if (ui && ui->IsInputCaptured())
    {
        return false;
    }
    if (!mCurrentScene || !mCurrentScene->AllowsPause())
    {
        return false;
    }

    OpenPauseMenu();
    return true;
}

void GameFlow::OpenPauseMenu(int initialIndex)
{
    // 再開 → Scene の項目 → ゲーム全体の項目
    std::vector<PauseMenuItem> items;
    items.push_back({ mPauseDesc.resumeText, nullptr, true });

    if (mCurrentScene)
    {
        for (auto& item : mCurrentScene->GetPauseMenuItems())
        {
            items.push_back(std::move(item));
        }
    }
    for (const auto& item : mPauseDesc.items)
    {
        items.push_back(item);
    }

    std::vector<std::string> labels;
    labels.reserve(items.size());
    for (const auto& item : items)
    {
        labels.push_back(item.label);
    }

    mPauseMenu->Open(labels,
                     [this, items](int index)
                     {
                         const PauseMenuItem& item = items[index];

                         // メニューは決定時に閉じている。開いたままにする項目は開き直す
                         // （閉じる途中から開き直すので、見た目は開いたまま）
                         if (!item.closeMenu)
                         {
                             OpenPauseMenu(index);
                         }
                         if (item.onSelect)
                         {
                             item.onSelect();
                         }
                     },
                     nullptr,   // B：そのまま再開
                     initialIndex);
}

} // namespace toy::kit
