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

#include <iostream>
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
    std::vector<const std::string*> names;
    int selected = 0;
    for (const auto& entry : gameFactories)
    {
        const auto& name = entry.first;
        if (name == initialGame)
        {
            selected = static_cast<int>(names.size());
        }
        names.push_back(&name);
    }

    if (!SDL_Init(SDL_INIT_VIDEO))
    {
        std::cerr << "[Launch] " << SDL_GetError() << '\n';
        return {};
    }

    constexpr int width = 400;
    constexpr int firstRow = 48;
    constexpr int rowHeight = 28;
    const int count = static_cast<int>(names.size());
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
        for (int row = 0; row < count; ++row)
        {
            SDL_RenderDebugText(renderer, 12, (firstRow + row * rowHeight + 6) / 2.0f,
                                names[row]->c_str());
        }
        SDL_SetRenderScale(renderer, 1.0f, 1.0f);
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
            case SDLK_KP_ENTER: choice = *names[selected]; break;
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
                choice = *names[static_cast<int>(point.y - firstRow) / rowHeight];
            }
            break;
        }
        default:
            break;
        }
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
