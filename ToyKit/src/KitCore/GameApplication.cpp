#include "KitCore/GameApplication.h"
#include "KitStudio/StudioPaths.h"
#include "Audio/SoundMixer.h"
#include <stdexcept>

namespace toy::kit {

GameApplication::GameApplication(const std::string& project, std::string title)
    : mTitle(title.empty() ? project : std::move(title)), mFlow(this)
{
    StudioPaths::MountProject(*GetAssetManager(), std::filesystem::path("Game") / project);
}

void GameApplication::InitGame()
{
    const auto initial = ConfigureGame(mFlow);
    const auto file = GetAssetManager()->ResolvePath("Studio/GameFlow.json");
    if (std::filesystem::exists(file))
    {
        if (!mFlow.StartFlow(FlowDefinition::Load(file)))
            throw std::runtime_error("Cannot start flow: " + file.string());
        return;
    }
    if (initial.empty()) throw std::runtime_error("Missing required flow: " + file.string());
    if (!mFlow.SetInitialScene(initial))
        throw std::runtime_error("Cannot start initial scene: " + initial);
}

void GameApplication::ProcessInput(const InputState& input) { mFlow.ProcessInput(input); }
void GameApplication::UpdateGame(float dt) { mFlow.Update(dt); }

void GameApplication::ShutdownGame()
{
    mFlow.Shutdown();
    GetSoundMixer()->StopBGM();
}

} // namespace toy::kit
