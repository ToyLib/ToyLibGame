#include "EnemyPopulation.h"
#include "../Difficulty.h"
#include "../Actors/FieldEnemies.h"
#include "../Actors/SnowEnemies.h"
#include <iostream>

namespace onitaiji {

void EnemyPopulation::Spawn(toy::Application* app, const std::string& sceneFile, toy::kit::Prefab* player,
                            std::function<void(toy::kit::Prefab&)> constrain)
{
    const auto assets = app->GetAssetManager()->GetAssetsPath();
    auto settings = toy::kit::LoadSpawners(assets + sceneFile);
    if (!settings) return;
    Spawn(app, std::move(*settings), player, std::move(constrain));
}

void EnemyPopulation::Spawn(toy::Application* app, std::vector<toy::kit::SpawnerDesc> settings,
                            toy::kit::Prefab* player, std::function<void(toy::kit::Prefab&)> constrain)
{
    const auto assets = app->GetAssetManager()->GetAssetsPath();
    const auto difficulty = LoadDifficulty(assets + "Settings/Difficulty.json");

    // 再出現でも各個体の生成位置に合わせて地面の高さを取り直す。
    const auto addSpawner = [&](const toy::kit::SpawnerDesc& desc, auto create)
    {
        auto& spawner = mSpawners.emplace_back(desc.respawnDelaySec, [app, player, constrain, create](Vector3 pos)
        {
            toy::GroundHit ground;
            if (!app->GetPhysWorld()->GetGroundHitAt(pos, ground))
                return std::unique_ptr<Skirmisher>{};
            pos.y = ground.y + 0.2f;
            auto enemy = create(app, pos, player);
            constrain(enemy->GetBody());
            return enemy;
        });
        for (const auto& point : desc.points) spawner.AddPoint(point);
    };

    for (auto& desc : settings)
    {
        difficulty.Apply(desc);
        if (desc.type == "Ninja")
            addSpawner(desc, MakeNinja);
        else if (desc.type == "Bunny")
            addSpawner(desc, MakeBunny);
        else if (desc.type == "Dino")
            addSpawner(desc, MakeDino);
        else if (desc.type == "Orc")
            addSpawner(desc, MakeOrc);
        else
            std::cerr << "[EnemyPopulation] Unknown spawner type: " << desc.type << '\n';
    }
    for (auto& spawner : mSpawners) spawner.Update(0.0f, mEnemies);
}

void EnemyPopulation::Update(float deltaTime)
{
    for (auto& spawner : mSpawners) spawner.Update(deltaTime, mEnemies);

    // 出現・退場はグループに任せ、被弾モーション中も AI に上書きさせない。
    mEnemies.Update(deltaTime, [](const toy::kit::Humanoid& body)
    {
        return body.IsMovable() && !body.IsPlayingAnimationOnce();
    });
}

} // namespace onitaiji
