#pragma once

#include "KitBehavior/Spawner.h"

namespace onitaiji {

// 設定が読めない場合はステージに定義された全地点・元の再出現時間を使う。
struct Difficulty
{
    double spawnPointRatio = 1.0;
    float respawnTimeScale = 1.0f;

    void Apply(toy::kit::SpawnerDesc& spawner) const;
};

Difficulty LoadDifficulty(const std::string& path);

} // namespace onitaiji
