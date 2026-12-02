#include "Engine/Core/ApplicationEntry.h"
#include "Fermat/FermatApplication.h"
#include "OniTaiji/GameApp.h"
#include "RPG/GameRPG.h"
#include "Utils/JsonHelper.h"

#include <filesystem>
#include <iostream>

std::unique_ptr<toy::Application> CreateUserApplication()
{
    // ゲームを生成してから Application の設定を読み込むため、
    // 起動するゲームの選択はここで実行環境ごとのファイルから読み込む。
    constexpr auto path = "ToyGame/Settings/System/Launch_Settings.json";
    std::error_code error;
    const bool hasSettings = std::filesystem::exists(path, error);
    if (error)
    {
        std::cerr << "[Launch] " << path << ": " << error.message() << '\n';
        return nullptr;
    }
    if (!hasSettings)
    {
        return std::make_unique<fermat::FermatApplication>();
    }

    nlohmann::json settings;
    std::string game;
    if (!JsonHelper::LoadFromFile(path, settings) ||
        !JsonHelper::GetString(settings, "game", game))
    {
        std::cerr << "[Launch] " << path
                  << ": expected JSON with a string field named 'game'.\n";
        return nullptr;
    }

    if (game == "Fermat")
    {
        return std::make_unique<fermat::FermatApplication>();
    }
    if (game == "OniTaiji")
    {
        return std::make_unique<onitaiji::GameApp>();
    }
    if (game == "RPG")
    {
        return std::make_unique<GameRPG>();
    }

    std::cerr << "[Launch] " << path << ": unknown game '" << game
              << "'. Choose Fermat, OniTaiji, or RPG.\n";
    return nullptr;
}
