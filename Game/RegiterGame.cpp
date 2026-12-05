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
#include "Render/RenderBackendState.h"
#include "Utils/JsonHelper.h"

#include <SDL3/SDL.h>
#include <SDL3_ttf/SDL_ttf.h>

#include <iostream>
#include <set>
#include <map>
#include <string>
#include <string_view>
#include <vector>

namespace
{
using toy::RenderBackendType;
using GameFactory = std::unique_ptr<toy::Application> (*)();

template <typename Game>
std::unique_ptr<toy::Application> CreateGame()
{
    return std::make_unique<Game>();
}

const std::map<std::string, GameFactory, std::less<>> gameFactories{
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
struct GameListEntry
{
    std::string_view id;
    std::string label;
};

std::vector<GameListEntry> ReadGameList()
{
    constexpr auto path = "ToyLib/Settings/Game_List.json";
    std::vector<GameListEntry> entries;
    nlohmann::json settings;
    if (JsonHelper::LoadFromFile(path, settings) &&
        settings.contains("games") && settings["games"].is_array())
    {
        std::set<std::string_view> seen;
        for (const auto& item : settings["games"])
        {
            std::string id;
            if (!JsonHelper::GetString(item, "id", id))
            {
                std::cerr << "[Launch] " << path << ": entry has no game ID\n";
                continue;
            }
            const auto factory = gameFactories.find(id);
            if (factory == gameFactories.end())
            {
                std::cerr << "[Launch] " << path << ": unknown game ID: " << id << '\n';
                continue;
            }
            if (!seen.insert(factory->first).second)
            {
                continue;
            }

            std::string label;
            JsonHelper::GetString(item, "label", label);
            if (label.empty() || label.find_first_of("\r\n\t") != std::string::npos ||
                label.find('\0') != std::string::npos)
            {
                label = factory->first;
            }
            entries.push_back({factory->first, std::move(label)});
        }
    }

    if (entries.empty())
    {
        std::cerr << "[Launch] " << path << ": showing all registered games\n";
        for (const auto& entry : gameFactories)
        {
            entries.push_back({entry.first, entry.first});
        }
    }
    return entries;
}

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

std::string_view SelectGame(std::string_view initialGame, RenderBackendType& backend,
                            bool& cancelled)
{
    const auto entries = ReadGameList();
    const int count = static_cast<int>(entries.size());
    int selected = 0;
    for (int row = 0; row < count; ++row)
    {
        if (entries[row].id == initialGame)
        {
            selected = row;
            break;
        }
    }

    if (!SDL_Init(SDL_INIT_VIDEO))
    {
        std::cerr << "[Launch] " << SDL_GetError() << '\n';
        return {};
    }

    constexpr int width = 400;
    constexpr int firstRow = 48;
    constexpr int rowHeight = 28;
    const int footer = firstRow + count * rowHeight + 16;
    const SDL_FRect vkButton{108, static_cast<float>(footer), 88, 28};
    const SDL_FRect glButton{204, static_cast<float>(footer), 88, 28};
    SDL_Window* window = nullptr;
    SDL_Renderer* renderer = nullptr;
    if (!SDL_CreateWindowAndRenderer("ToyLib Game Launcher", width, footer + 76,
                                     0, &window, &renderer))
    {
        std::cerr << "[Launch] " << SDL_GetError() << '\n';
        SDL_Quit();
        return {};
    }

    const bool ttfInitialized = TTF_Init();
    TTF_Font* font = ttfInitialized
        ? TTF_OpenFont("ToyLib/Assets/rounded-mplus-1c-bold.ttf", 16.0f) : nullptr;
    TTF_TextEngine* textEngine = font ? TTF_CreateRendererTextEngine(renderer) : nullptr;
    std::vector<TTF_Text*> labels(entries.size(), nullptr);
    if (textEngine)
    {
        for (int row = 0; row < count; ++row)
        {
            const auto& label = entries[row].label;
            labels[row] = TTF_CreateText(textEngine, font, label.c_str(), label.size());
            if (labels[row])
            {
                TTF_SetTextColor(labels[row], 237, 242, 250, 255);
            }
        }
    }

    std::string_view choice;
    while (!cancelled && choice.empty())
    {
        SDL_SetRenderDrawColor(renderer, 24, 30, 40, 255);
        SDL_RenderClear(renderer);

        const SDL_FRect highlight{12.0f, static_cast<float>(firstRow + selected * rowHeight),
                                  width - 24.0f, rowHeight};
        SDL_SetRenderDrawColor(renderer, 45, 86, 128, 255);
        SDL_RenderFillRect(renderer, &highlight);

        SDL_SetRenderDrawColor(renderer, 237, 242, 250, 255);
        SDL_SetRenderScale(renderer, 2.0f, 2.0f);
        SDL_RenderDebugText(renderer, 12, 10, "Choose a game");
        SDL_SetRenderScale(renderer, 1.0f, 1.0f);
        for (int row = 0; row < count; ++row)
        {
            const int y = firstRow + row * rowHeight;
            const SDL_Rect clip{24, y, width - 48, rowHeight};
            SDL_SetRenderClipRect(renderer, &clip);
            if (labels[row])
            {
                TTF_DrawRendererText(labels[row], 24, y + 4.0f);
            }
            else
            {
                SDL_RenderDebugText(renderer, 24, y + 10.0f, entries[row].id.data());
            }
        }
        SDL_SetRenderClipRect(renderer, nullptr);
        const bool useVulkan = backend == RenderBackendType::Vulkan;
        SDL_SetRenderDrawColor(renderer, 36, 45, 60, 255);
        SDL_RenderFillRect(renderer, &vkButton);
        SDL_RenderFillRect(renderer, &glButton);
        SDL_SetRenderDrawColor(renderer, 45, 86, 128, 255);
        SDL_RenderFillRect(renderer, useVulkan ? &vkButton : &glButton);
        SDL_SetRenderDrawColor(renderer, 237, 242, 250, 255);
        SDL_RenderDebugText(renderer, 24, footer + 10.0f, "Backend");
        SDL_RenderDebugText(renderer, vkButton.x + 8, vkButton.y + 10, "VK Vulkan");
        SDL_RenderDebugText(renderer, glButton.x + 8, glButton.y + 10, "GL OpenGL");
        SDL_RenderDebugText(renderer, 24, footer + 38.0f,
                            "Click a game to launch   Left/Right: Backend");
        SDL_RenderDebugText(renderer, 24, footer + 54.0f,
                            "Up/Down: Select   Enter: Launch   Esc: Close");
        SDL_RenderPresent(renderer);

        SDL_Event event;
        if (!SDL_WaitEvent(&event))
        {
            std::cerr << "[Launch] " << SDL_GetError() << '\n';
            break;
        }
        switch (event.type)
        {
        case SDL_EVENT_QUIT:
        case SDL_EVENT_WINDOW_CLOSE_REQUESTED:
            cancelled = true;
            break;
        case SDL_EVENT_KEY_DOWN:
            switch (event.key.key)
            {
            case SDLK_UP: selected = (selected + count - 1) % count; break;
            case SDLK_DOWN: selected = (selected + 1) % count; break;
            case SDLK_LEFT: backend = RenderBackendType::Vulkan; break;
            case SDLK_RIGHT: backend = RenderBackendType::OpenGL; break;
            case SDLK_RETURN:
            case SDLK_KP_ENTER: choice = entries[selected].id; break;
            case SDLK_ESCAPE: cancelled = true; break;
            default: break;
            }
            break;
        case SDL_EVENT_MOUSE_BUTTON_UP:
        {
            if (event.button.button != SDL_BUTTON_LEFT)
            {
                break;
            }
            const SDL_FPoint point{event.button.x, event.button.y};
            if (SDL_PointInRectFloat(&point, &vkButton))
            {
                backend = RenderBackendType::Vulkan;
            }
            else if (SDL_PointInRectFloat(&point, &glButton))
            {
                backend = RenderBackendType::OpenGL;
            }
            else if (point.x >= 12 && point.x < width - 12 &&
                     point.y >= firstRow && point.y < firstRow + count * rowHeight)
            {
                choice = entries[static_cast<int>(point.y - firstRow) / rowHeight].id;
            }
            break;
        }
        default:
            break;
        }
    }

    for (auto* label : labels)
    {
        TTF_DestroyText(label);
    }
    if (textEngine)
    {
        TTF_DestroyRendererTextEngine(textEngine);
    }
    if (font)
    {
        TTF_CloseFont(font);
    }
    if (ttfInitialized)
    {
        TTF_Quit();
    }

    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
    SDL_Quit();
    return choice;
}
}

std::unique_ptr<toy::Application> CreateUserApplication(toy::LaunchMode& mode)
{
    static std::string_view lastGame;
    static auto backend = ReadPreferredBackend();
    bool cancelled = false;
    const auto choice = SelectGame(lastGame, backend, cancelled);
    if (cancelled)
    {
        mode = toy::LaunchMode::Cancelled;
    }
    if (choice.empty())
    {
        return nullptr;
    }

    lastGame = choice;
    toy::RenderBackendState::Get().Set(backend);
    mode = toy::LaunchMode::ReturnToLauncher;
    return gameFactories.find(choice)->second();
}
