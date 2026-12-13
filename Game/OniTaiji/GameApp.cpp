#include "GameApp.h"
#include "Engine/Core/ApplicationEntry.h"
#include "ToyLib.h"
#include "Scenes/FieldScene.h"
#include "Scenes/TitleScene.h"
#include "Scenes/StoryScene.h"
#include "Scenes/SnowScene.h"

namespace onitaiji {

GameApp::GameApp()
    : toy::Application()
{
    GetAssetManager()->SetAssetsPath("Game/OniTaiji/Assets/");

}

void GameApp::InitGame()
{
    mGameFlow = std::make_unique<toy::kit::GameFlow>(this);

    // ポーズメニュー（Start で開閉。Scene ごとの項目は IScene::GetPauseMenuItems）
    toy::kit::PauseMenuDesc pause;
    pause.list.font = GetAssetManager()->GetFont("Font/rounded-mplus-1c-bold.ttf", 22);
    pause.items = {
        { "タイトルへ", [this]() { mGameFlow->RequestChange(std::make_unique<TitleScene>()); } },
    };
    mGameFlow->EnablePauseMenu(pause);
#if defined(DEBUG) || defined(TOY_ENABLE_SCENE_VIEWER)
    mGameFlow->EnableSceneEditor();
#endif
    mGameFlow->SetInitialScene(std::make_unique<TitleScene>());
    //mGameFlow->SetInitialScene(std::make_unique<StageScene>());
    //mGameFlow->SetInitialScene(std::make_unique<FieldScene>());
    //mGameFlow->SetInitialScene(std::make_unique<SnowScene>());
}

void GameApp::ProcessInput(const toy::InputState& input)
{
    if (mGameFlow)
    {
#if defined(DEBUG) || defined(TOY_ENABLE_SCENE_VIEWER)
        if (input.Keyboard.GetKeyState(SDL_SCANCODE_F10) == toy::EPressed)
        {
            mGameFlow->ToggleSceneEditor();
            return;
        }
        if (mGameFlow->IsSceneEditorOpen()) return;
#endif
        mGameFlow->ProcessInput(input);
    }
    
    if (input.Keyboard.GetKeyState(SDL_SCANCODE_F6) == toy::EPressed)
    {
        bool enableShadow = GetRenderer()->GetEnableShadow();
        GetRenderer()->SetEnableShadow(!enableShadow);
    }
    
}

void GameApp::UpdateGame(float deltaTime)
{
    if (mGameFlow)
    {
        mGameFlow->Update(deltaTime);
    }
}

void GameApp::ShutdownGame()
{
    if (mGameFlow)
    {
        mGameFlow->Shutdown();
        mGameFlow.reset();
    }
    GetSoundMixer()->StopBGM();   
}

} // namespace onitaiji
