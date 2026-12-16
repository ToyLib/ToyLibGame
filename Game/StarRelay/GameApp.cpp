#include "Entry.h"
#include "Scenes/RunScene.h"

namespace game_entry::StarRelay {

std::string Application::ConfigureGame(toy::kit::GameFlow& flow)
{
    flow.RegisterScene<RunScene>();
    flow.EnablePauseMenu({.restart = true});
    return RunScene::SceneID;
}

} // namespace game_entry::StarRelay
