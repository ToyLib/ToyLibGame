#pragma once

#include "KitCharacter/CharacterFile.h"

namespace studio {
using toy::kit::character::Character;
using toy::kit::character::Collider;
using toy::kit::character::ValidId;

struct Snippets
{
    std::string header;
    std::string source;
    std::string registration;
};

Snippets Generate(const Character& character, const std::string& cppNamespace);

} // namespace studio
