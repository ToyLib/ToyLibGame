#include "FieldEnemies.h"
#include "CharacterProject.h"
#include "KitCharacter/CharacterFactory.h"

namespace onitaiji {

std::unique_ptr<Skirmisher> MakeNinja(toy::Application* app, const Vector3& pos, toy::kit::Prefab* target)
{
    return CreateEnemy(Characters().Defaults("Monsters/Big/Ninja.gltf"), app, pos, target);
}

std::unique_ptr<Skirmisher> MakeBunny(toy::Application* app, const Vector3& pos, toy::kit::Prefab* target)
{
    return CreateEnemy(Characters().Defaults("Monsters/Big/Bunny.gltf"), app, pos, target);
}

} // namespace onitaiji
