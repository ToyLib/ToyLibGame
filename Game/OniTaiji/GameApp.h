#pragma once

#include "KitCore/GameApplication.h"

namespace onitaiji {

class GameApp : public toy::kit::GameApplication
{
public:
    GameApp() : GameApplication("OniTaiji", "Oni Taiji") {}

private:
    std::string ConfigureGame(toy::kit::GameFlow& flow) override;
};

} // namespace onitaiji
