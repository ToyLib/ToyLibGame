#pragma once

#include "KitCore/GameApplication.h"

namespace game_entry::StarRelay
{
inline constexpr char DisplayName[] = "Star Relay";
inline constexpr int ListPriority = 2;

class Application final : public toy::kit::GameApplication
{
public:
    Application() : GameApplication("StarRelay", DisplayName) {}

private:
    std::string ConfigureGame(toy::kit::GameFlow& flow) override;
};
}
