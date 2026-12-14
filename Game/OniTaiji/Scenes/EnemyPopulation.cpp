#include "EnemyPopulation.h"

namespace onitaiji {

void EnemyPopulation::Spawn(toy::Application* app, toy::kit::SpawnerDesc desc, Factory create,
                            toy::kit::Prefab* player, std::function<void(toy::kit::Prefab&)> constrain)
{
    if (!mDifficulty)
        mDifficulty = LoadDifficulty(app->GetAssetManager()->GetAssetsPath() + "Settings/Difficulty.json");
    mDifficulty->Apply(desc); // 編集元を変更せず、実行用のコピーにだけ適用する。

    // 再出現でも各個体の生成位置に合わせて地面の高さを取り直す。
    auto& spawner = mSpawners.emplace_back(desc.respawnDelaySec, [app, player, constrain, create](Vector3 pos) mutable
    {
        if (!create) return std::unique_ptr<toy::kit::character::Skirmisher>{};
        toy::GroundHit ground;
        if (!app->GetPhysWorld()->GetGroundHitAt(pos, ground))
            return std::unique_ptr<toy::kit::character::Skirmisher>{};
        pos.y = ground.y + 0.2f;
        auto enemy = create(app, pos, player);
        // Spawner は失敗時に毎フレーム再試行する。定義の読み込み失敗時はシーン再読込まで止める。
        if (!enemy)
        {
            create = nullptr;
            return enemy;
        }
        enemy->GetBody().EnableSensorDebugLines();
        constrain(enemy->GetBody());
        return enemy;
    });
    for (const auto& point : desc.points) spawner.AddPoint(point);
    spawner.Update(0.0f, mEnemies);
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
