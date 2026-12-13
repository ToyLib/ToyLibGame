#pragma once

#include "KitBehavior/Spawner.h"

namespace toy::kit {

// 座標はワールド座標。yaw は度数法で指定し、未指定のスケールは生成側の既定値を使う。
struct ScenePlacement
{
    std::string type;
    Vector3 position = Vector3::Zero;
    Quaternion rotation = Quaternion::Identity;
    std::optional<float> scale;
};

struct SceneDesc
{
    std::optional<ScenePlacement> player;
    std::vector<ScenePlacement> staticObjects;
    std::vector<ScenePlacement> npcs;
    std::vector<SpawnerDesc> spawners;
};

std::optional<SceneDesc> LoadSceneDesc(const std::string& path);

} // namespace toy::kit
