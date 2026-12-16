#pragma once

#include "Engine/Core/Application.h"
#include "KitCore/GameFlow.h"

namespace game_entry::StarRelay
{
inline constexpr char DisplayName[] = "Star Relay";
inline constexpr int ListPriority = 2;

class Application final : public toy::Application
{
public:
    Application();

private:
    const char* GetGameWindowTitle() const override { return DisplayName; }
    void InitGame() override;
    void ProcessInput(const toy::InputState& input) override;
    void UpdateGame(float dt) override;
    void ShutdownGame() override;

    std::unique_ptr<toy::kit::GameFlow> flow;
};
}
