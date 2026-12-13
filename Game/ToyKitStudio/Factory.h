#pragma once

#include "../OniTaiji/Actors/CharacterFile.h"

namespace studio {
using onitaiji::Character;
using onitaiji::Collider;
using onitaiji::ValidId;

struct Snippets
{
    std::string header;
    std::string source;
    std::string registration;
};

Snippets Generate(const Character& character);

} // namespace studio
