#pragma once

#include "ToyKit.h"
#include "KitCharacter/CharacterFactory.h"

#include <memory>

namespace onitaiji {

using OnitaijiPlayer = toy::kit::character::Player;

std::unique_ptr<OnitaijiPlayer> MakeOnitaijiPlayer(toy::Application* app);

} // namespace onitaiji
