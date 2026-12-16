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
    flow.RegisterScene<TitleScene>();
    flow.RegisterScene<StoryScene>();
    flow.RegisterScene<PrologueScene>();
    flow.RegisterScene<FieldScene>();
    flow.RegisterScene<SnowScene>();

    // ポーズメニュー（Start で開閉。Scene ごとの項目は IScene::GetPauseMenuItems）
    flow.EnablePauseMenu({.titleScene = TitleScene::SceneID});
    return TitleScene::SceneID;
}

} // namespace onitaiji
