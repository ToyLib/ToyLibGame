#pragma once

#include "../Actors/Skirmisher.h"
#include <functional>

namespace onitaiji {

// 各シーンが Player より後に所有し、退場・再出現まで管理する。
class EnemyPopulation
{
public:
    void Spawn(toy::Application* app, const std::string& sceneFile, toy::kit::Prefab* player,
               std::function<void(toy::kit::Prefab&)> constrain);
    void Spawn(toy::Application* app, std::vector<toy::kit::SpawnerDesc> settings, toy::kit::Prefab* player,
               std::function<void(toy::kit::Prefab&)> constrain);
    void Update(float deltaTime);

private:
    std::vector<toy::kit::Spawner<Skirmisher>> mSpawners;
    toy::kit::SpawnGroup<Skirmisher> mEnemies{{
        .spawnFadeSec = 0.5f, .despawnDelaySec = 0.5f, .despawnFadeSec = 1.5f
    }};
};

} // namespace onitaiji
