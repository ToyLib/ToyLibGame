#pragma once

#include "KitCore/IScene.h"
#include "KitCore/PauseMenu.h"
#include <memory>

namespace toy::kit {

enum class FlowState
{
    Running,
    FadeOut,
    SwitchScene,
    FadeIn,
    LoadScene,
    Stopped
};


class GameFlow
{
public:
    explicit GameFlow(class toy::Application* app);

    void Init(); // 既存の呼び出しとの互換性のために残す。

    // Application::ShutdownGame() から呼ぶ。終了したフローは再利用しない。
    void Shutdown();

    // 起動時に最初のシーンを設定する。以降の変更は RequestChange() を使う。
    template<class Scene>
    void SetInitialScene(std::unique_ptr<Scene> scene)
    {
        SetInitialScene(IScene::PrepareScene(std::move(scene)));
    }
    void SetInitialScene(std::unique_ptr<class IScene> scene);

    // 行き先だけを予約する。複数の要求があれば最後の行き先を使う。
    template<class Scene>
    void RequestChange(std::unique_ptr<Scene> scene)
    {
        RequestChange(IScene::PrepareScene(std::move(scene)));
    }
    void RequestChange(std::unique_ptr<class IScene> next);

    void ProcessInput(const struct InputState& input);
    void Update(float deltaTime);

    //--------------------------------------------------------
    // ポーズメニュー（標準機能。使うゲームだけ有効にする）
    //  - toggleButton で開閉。どの Scene でも同じメニューを使い回す
    //  - 項目：再開 → Scene::GetPauseMenuItems() → desc.items
    //  - Scene::AllowsPause() が false の Scene では開かない
    //--------------------------------------------------------
    void EnablePauseMenu(const PauseMenuDesc& desc);
    bool IsPauseMenuOpen() const;
    void ClosePauseMenu();

    // デバッグ時は ProcessInput で F10 を処理する。
    void EnableSceneEditor();
    void ToggleSceneEditor();
    bool IsSceneEditorOpen() const;

private:
    void UnloadCurrentScene();
    void AttachSceneHooks(class IScene* scene);

    void OpenPauseMenu(int initialIndex = 0);
    bool HandlePauseToggle(const struct InputState& input);

private:
    class toy::Application* mApp = nullptr;
    struct SceneContext mCtx;

    std::unique_ptr<class IScene> mCurrentScene;
    std::unique_ptr<class IScene> mPendingScene;

    FlowState mState = FlowState::Running;

    // ポーズメニュー（Actor は Application が所有。Scene をまたいで使い回す）
    bool                     mPauseEnabled { false };
    PauseMenuDesc            mPauseDesc;
    toy::ChoiceListActor*    mPauseMenu { nullptr };

    class SceneViewer* mViewer = nullptr; // Application が所有する UIScreen

    float mFadeAlpha;
    float mFadeOutSec;
    float mFadeInSec;
};

} // namespace toy::kit
