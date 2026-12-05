#include "Engine/Core/ApplicationEntry.h"
#include "BlockCascade/BlockCascade.h"
#include "DoublePendulum/DoublePendulum.h"
#include "Fermat/FermatApplication.h"
#include "LangtonsAnt/LangtonsAnt.h"
#include "OniTaiji/GameApp.h"
#include "OrbHop/OrbHop.h"
#include "RPG/GameRPG.h"
#include "SolarSystem/SolarSystemApplication.h"
#include "SpiralGalaxy/SpiralGalaxyApplication.h"
#include "VectorWing/VectorWing.h"
#include "Utils/JsonHelper.h"

#include <algorithm>
#include <filesystem>
#include <iostream>
#include <string>
#include <unordered_map>
#include <vector>

namespace
{
using GameFactory = std::unique_ptr<toy::Application> (*)();

template <typename Game>
std::unique_ptr<toy::Application> CreateGame()
{
    return std::make_unique<Game>();
}

const std::unordered_map<std::string, GameFactory> gameFactories{
    {"BlockCascade", CreateGame<blockcascade::Game>},
    {"DoublePendulum", CreateGame<doublependulum::Game>},
    {"Fermat", CreateGame<fermat::FermatApplication>},
    {"LangtonsAnt", CreateGame<langtonsant::Game>},
    {"SolarSystem", CreateGame<solarsystem::SolarSystemApplication>},
    {"SpiralGalaxy", CreateGame<spiralgalaxy::SpiralGalaxyApplication>},
    {"OniTaiji", CreateGame<onitaiji::GameApp>},
    {"OrbHop", CreateGame<orbhop::Game>},
    {"RPG", CreateGame<GameRPG>},
    {"VectorWing", CreateGame<vectorwing::Game>},
};
}

std::unique_ptr<toy::Application> CreateUserApplication()
{
    // Application::Initialize() より前にゲームを選ぶ。
    // 初回だけ共有の既定値を読み、編集用のローカル設定を作る。
    constexpr auto defaultPath = "ToyLib/Settings/Launch_Settings.json";
    constexpr auto userPath = "Game/Settings/System/Launch_Settings.json";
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

    const auto factory = gameFactories.find(game);
    if (factory == gameFactories.end())
    {
        std::vector<std::string> names;
        names.reserve(gameFactories.size());
        for (const auto& entry : gameFactories)
        {
            names.push_back(entry.first);
        }
        std::sort(names.begin(), names.end());

        std::cerr << "[Launch] " << path << ": unknown game '" << game
                  << "'. Available games:";
        for (const auto& name : names)
        {
            std::cerr << ' ' << name;
        }
        std::cerr << '\n';
        return nullptr;
    }

    auto app = factory->second();

    // 保存できない環境でも、読み込めた既定値で今回は起動できる。
    if (!hasSettings && !JsonHelper::SaveToFile(userPath, settings))
    {
        std::cerr << "[Launch] Could not create " << userPath << ".\n";
    }
    return app;
}
