#include "Engine/Launcher/Launcher.h"
#include "LauncherWindow.h"
#include "Render/RenderBackendState.h"
#include "Utils/JsonHelper.h"

#include <iostream>
#include <string>
#include <vector>

namespace toy
{
namespace
{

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
    return ParseRenderBackend(backend);
}

const GameRegistration* FindGame(std::span<const GameRegistration> games, std::string_view id)
{
    for (const auto& game : games)
    {
        if (game.id == id)
        {
            return &game;
        }
    }

    std::cerr << "[Launch] Unknown game: " << id << "\n[Launch] Available:";
    for (const auto& game : games)
    {
        std::cerr << ' ' << game.id;
    }
    std::cerr << '\n';
    return nullptr;
}

const GameRegistration* SelectGame(std::span<const GameRegistration> games,
                                   const GameRegistration* initialGame, bool& cancelled)
{
    std::vector<const char*> labels;
    int selected = 0;
    for (const auto& game : games)
    {
        if (&game == initialGame)
        {
            selected = static_cast<int>(labels.size());
        }
        labels.push_back(game.label.data());
    }

    const int row = launcher::RunLauncherWindow(labels, selected, cancelled);
    return row < 0 ? nullptr : &games[row];
}

std::unique_ptr<Application> CreateGameApplication(const GameRegistration& game)
{
    // 前のゲームで決まった値が残るので、起動のたびに設定ファイルから読み直す
    RenderBackendState::Get().Set(ReadPreferredBackend());
    return game.create();
}

} // namespace

std::unique_ptr<Application> CreateLauncherApplication(
    std::span<const GameRegistration> games, LaunchMode& mode)
{
    if (games.empty())
    {
        std::cerr << "[Launch] No games are registered\n";
        return nullptr;
    }

    // 名前が見つからないときは、起動画面から選べるようにする
    const std::string& requested = GetLaunchOptions().game;
    if (!requested.empty())
    {
        if (const GameRegistration* game = FindGame(games, requested))
        {
            mode = LaunchMode::RunOnce;
            return CreateGameApplication(*game);
        }
    }

    static const GameRegistration* lastGame = nullptr;
    bool cancelled = false;
    const GameRegistration* choice = SelectGame(games, lastGame, cancelled);
    if (cancelled)
    {
        mode = LaunchMode::Cancelled;
    }
    if (!choice)
    {
        return nullptr;
    }

    lastGame = choice;
    mode = LaunchMode::ReturnToLauncher;
    return CreateGameApplication(*choice);
}

} // namespace toy
