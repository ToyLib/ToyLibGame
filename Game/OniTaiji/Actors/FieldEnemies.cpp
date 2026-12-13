#include "FieldEnemies.h"
#include "CharacterModels.h"
#include "KitCharacter/CharacterFactory.h"

namespace onitaiji {

std::unique_ptr<Skirmisher> MakeNinja(toy::Application* app, const Vector3& pos, toy::kit::Prefab* target)
{
    const auto c = toy::kit::character::LoadCharacter(*app, "Characters/Ninja.json").value_or(DefaultEnemy("Monsters/Big/Ninja.gltf"));
    return CreateEnemy(c, app, pos, target);
}

std::unique_ptr<Skirmisher> MakeBunny(toy::Application* app, const Vector3& pos, toy::kit::Prefab* target)
{
    const auto c = toy::kit::character::LoadCharacter(*app, "Characters/Bunny.json").value_or(DefaultBunny());
    return CreateEnemy(c, app, pos, target);
}

} // namespace onitaiji
