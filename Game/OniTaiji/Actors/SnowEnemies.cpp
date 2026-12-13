#include "SnowEnemies.h"
#include "CharacterProject.h"
#include "KitCharacter/CharacterFactory.h"

namespace onitaiji {

std::unique_ptr<Skirmisher> MakeDino(toy::Application* app, const Vector3& pos, toy::kit::Prefab* target)
{
    return CreateEnemy(Characters().Defaults("Monsters/Big/Dino.gltf"), app, pos, target);
}

std::unique_ptr<Skirmisher> MakeOrc(toy::Application* app, const Vector3& pos, toy::kit::Prefab* target)
{
    return CreateEnemy(Characters().Defaults("Monsters/Big/Orc.gltf"), app, pos, target);
}

} // namespace onitaiji
