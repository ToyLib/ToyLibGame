#pragma once

#include "KitCharacter/Skirmisher.h"
#include "../Difficulty.h"
#include <functional>

namespace onitaiji {

// 各シーンが Player より後に所有し、退場・再出現まで管理する。
class EnemyPopulation
{
public:
    using Factory = std::function<std::unique_ptr<toy::kit::character::Skirmisher>(toy::Application*, const Vector3&, toy::kit::Prefab*)>;
    void Spawn(toy::Application* app, toy::kit::SpawnerDesc desc, Factory create, toy::kit::Prefab* player,
               std::function<void(toy::kit::Prefab&)> constrain);
    void Update(float deltaTime);

private:
    std::optional<Difficulty> mDifficulty;
    std::vector<toy::kit::Spawner<toy::kit::character::Skirmisher>> mSpawners;
    toy::kit::SpawnGroup<toy::kit::character::Skirmisher> mEnemies{{
        .spawnFadeSec = 0.5f, .despawnDelaySec = 0.5f, .despawnFadeSec = 1.5f
    }};
};

} // namespace onitaiji
