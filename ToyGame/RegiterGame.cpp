#include "Engine/Core/ApplicationEntry.h"
#include "Fermat/FermatApplication.h"
#include "OniTaiji/GameApp.h"
#include "RPG/GameRPG.h"
#include "SpiralGalaxy/SpiralGalaxyApplication.h"
#include "Utils/JsonHelper.h"

#include <filesystem>
#include <iostream>

std::unique_ptr<toy::Application> CreateUserApplication()
{
    // Application::Initialize() より前にゲームを選ぶ。
    // 初回だけ共有の既定値を読み、編集用のローカル設定を作る。
    constexpr auto defaultPath = "ToyLib/Settings/Launch_Settings.json";
    constexpr auto userPath = "ToyGame/Settings/System/Launch_Settings.json";
    std::error_code error;
    const bool hasSettings = std::filesystem::exists(userPath, error);
    if (error)
    {
        std::cerr << "[Launch] " << userPath << ": " << error.message() << '\n';
        return nullptr;
    }

    const auto path = hasSettings ? userPath : defaultPath;
    nlohmann::json settings;
    if (!JsonHelper::LoadFromFile(path, settings))
    {
        return nullptr;
    }

    std::string game;
    if (!JsonHelper::GetString(settings, "game", game))
    {
        std::cerr << "[Launch] " << path
                  << ": expected JSON with a string field named 'game'.\n";
        return nullptr;
    }

    std::unique_ptr<toy::Application> app;
    if (game == "Fermat")
    {
        app = std::make_unique<fermat::FermatApplication>();
    }
    else if (game == "SpiralGalaxy")
    {
        app = std::make_unique<spiralgalaxy::SpiralGalaxyApplication>();
    }
    else if (game == "OniTaiji")
    {
        app = std::make_unique<onitaiji::GameApp>();
    }
    else if (game == "RPG")
    {
        app = std::make_unique<GameRPG>();
    }
    else
    {
        std::cerr << "[Launch] " << path << ": unknown game '" << game
                  << "'. Choose Fermat, SpiralGalaxy, OniTaiji, or RPG.\n";
        return nullptr;
    }

    // 保存できない環境でも、読み込めた既定値で今回は起動できる。
    if (!hasSettings && !JsonHelper::SaveToFile(userPath, settings))
    {
        std::cerr << "[Launch] Could not create " << userPath << ".\n";
    }
    return app;
}
