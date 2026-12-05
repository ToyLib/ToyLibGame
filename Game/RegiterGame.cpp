#include "Engine/Core/ApplicationEntry.h"
#include "GameFactories.h"
#include "Render/RenderBackendState.h"
#include "Utils/JsonHelper.h"

#include <SDL3/SDL.h>
#include <SDL3_ttf/SDL_ttf.h>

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

const GameRegistration* SelectGame(const GameRegistration* initialGame,
                                   RenderBackendType& backend, bool& cancelled)
{
    if (games.empty())
    {
        std::cerr << "[Launch] No games are registered\n";
        return {};
    }
    const int count = static_cast<int>(games.size());
    int selected = 0;
    for (int row = 0; row < count; ++row)
    {
        if (&games[row] == initialGame)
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
    std::vector<TTF_Text*> labels(games.size(), nullptr);
    if (textEngine)
    {
        for (int row = 0; row < count; ++row)
        {
            const auto label = games[row].label;
            labels[row] = TTF_CreateText(textEngine, font, label.data(), label.size());
            if (labels[row])
            {
                TTF_SetTextColor(labels[row], 237, 242, 250, 255);
            }
        }
    }

    const GameRegistration* choice = nullptr;
    while (!cancelled && !choice)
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
                SDL_RenderDebugText(renderer, 24, y + 10.0f, games[row].id.data());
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
            case SDLK_KP_ENTER: choice = &games[selected]; break;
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
                choice = &games[static_cast<int>(point.y - firstRow) / rowHeight];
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
    static const GameRegistration* lastGame = nullptr;
    static auto backend = ReadPreferredBackend();
    bool cancelled = false;
    const auto choice = SelectGame(lastGame, backend, cancelled);
    if (cancelled)
    {
        mode = toy::LaunchMode::Cancelled;
    }
    if (!choice)
    {
        return nullptr;
    }

    lastGame = choice;
    toy::RenderBackendState::Get().Set(backend);
    mode = toy::LaunchMode::ReturnToLauncher;
    return choice->create();
}
