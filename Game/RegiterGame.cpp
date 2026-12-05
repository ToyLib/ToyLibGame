#include "Engine/Core/ApplicationEntry.h"
#include "GameFactories.h"
#include "Launcher/LauncherWindow.h"
#include "Render/RenderBackendState.h"
#include "Utils/JsonHelper.h"

#include <iostream>
#include <string>
#include <vector>

namespace
{
using toy::RenderBackendType;
RenderBackendType ReadPreferredBackend()
{
    nlohmann::json settings;
    std::string backend;
    if (JsonHelper::LoadWithUserOverride("ToyLib/Settings/Application_Settings.json",
                                         "Game/Settings/System/Application_Settings.json",
                                         settings, /*createUserFile=*/false))
    {
        JsonHelper::GetString(settings, "renderer_backend", backend);
    }
    return toy::ParseRenderBackend(backend);
}

const GameRegistration* SelectGame(const GameRegistration* initialGame, bool& cancelled)
{
    if (games.empty())
    {
        std::cerr << "[Launch] No games are registered\n";
        return {};
    }

    std::vector<const char*> labels;
    int selected = 0;
    for (const auto& game : games)
    {
        if (&game == initialGame)
        {
            selected = static_cast<int>(labels.size());
        }
        // 表示名は Entry.h の文字列リテラルなので、終端がある
        labels.push_back(game.label.data());
    }

    const int row = launcher::RunLauncherWindow(labels, selected, cancelled);
    return row < 0 ? nullptr : &games[row];
}
}

std::unique_ptr<toy::Application> CreateUserApplication(toy::LaunchMode& mode)
{
    static const GameRegistration* lastGame = nullptr;
    bool cancelled = false;
    const auto choice = SelectGame(lastGame, cancelled);
    if (cancelled)
    {
        mode = toy::LaunchMode::Cancelled;
    }
    if (!choice)
    {
        return nullptr;
    }

    lastGame = choice;
    // 前のゲームで決まった値が残るので、起動のたびに設定ファイルから読み直す
    toy::RenderBackendState::Get().Set(ReadPreferredBackend());
    mode = toy::LaunchMode::ReturnToLauncher;
    return choice->create();
}
