#include "GameApp.h"
#include "ToyLib.h"
#include "Scenes/FieldScene.h"
#include "Scenes/TitleScene.h"
#include "Scenes/StoryScene.h"
#include "Scenes/PrologueScene.h"
#include "Scenes/SnowScene.h"

namespace onitaiji {

std::string GameApp::ConfigureGame(toy::kit::GameFlow& flow)
{
    flow.RegisterScene<TitleScene>("Title");
    flow.RegisterScene<StoryScene>("Story");
    flow.RegisterScene<PrologueScene>("Prologue");
    flow.RegisterScene<FieldScene>("Field");
    flow.RegisterScene<SnowScene>("Snow");

    // ポーズメニュー（Start で開閉。Scene ごとの項目は IScene::GetPauseMenuItems）
    toy::kit::PauseMenuDesc pause;
    pause.list.font = GetAssetManager()->GetFont("ToyKit/Font/rounded-mplus-1c-bold.ttf", 22);
    pause.items = {
        { "タイトルへ", [&flow] { flow.RequestChange("Title"); } },
    };
    flow.EnablePauseMenu(pause);
    return "Title";
}

} // namespace onitaiji
