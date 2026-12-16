#include "GameApp.h"
#include "KitCore/StudioPaths.h"
#include "Engine/Core/ApplicationEntry.h"
#include "ToyLib.h"
#include "Scenes/FieldScene.h"
#include "Scenes/TitleScene.h"
#include "Scenes/StoryScene.h"
#include "Scenes/PrologueScene.h"
#include "Scenes/SnowScene.h"

namespace onitaiji {

GameApp::GameApp()
    : toy::Application()
{
    toy::kit::StudioPaths::MountProject(*GetAssetManager(), "Game/OniTaiji");
}

void GameApp::InitGame()
{
    mGameFlow = std::make_unique<toy::kit::GameFlow>(this);

    mGameFlow->RegisterScene<TitleScene>("Title");
    mGameFlow->RegisterScene<StoryScene>("Story");
    mGameFlow->RegisterScene<PrologueScene>("Prologue");
    mGameFlow->RegisterScene<FieldScene>("Field");
    mGameFlow->RegisterScene<SnowScene>("Snow");

    // ポーズメニュー（Start で開閉。Scene ごとの項目は IScene::GetPauseMenuItems）
    toy::kit::PauseMenuDesc pause;
    pause.list.font = GetAssetManager()->GetFont("Font/rounded-mplus-1c-bold.ttf", 22);
    pause.items = {
        { "タイトルへ", [this]() { mGameFlow->RequestChange("Title"); } },
    };
    mGameFlow->EnablePauseMenu(pause);
    mGameFlow->SetInitialScene("Title");
}

void GameApp::ProcessInput(const toy::InputState& input)
{
    if (mGameFlow)
    {
        mGameFlow->ProcessInput(input);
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
