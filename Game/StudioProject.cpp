#include "ToyKitStudio/Project.h"
#include "OniTaiji/Actors/CharacterProject.h"

const toy::kit::character::CharacterProject& studio::Project()
{
    return onitaiji::Characters();
}
