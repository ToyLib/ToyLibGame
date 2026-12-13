#pragma once

#include "KitBehavior/Spawner.h"
#include <unordered_map>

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

    // 読み込み後の外部変更を保存時に検出する。
    std::string sourcePath;
    std::string sourceJson;
};

// シーンの生存中だけ有効。配置配列を変更せず、同種・同座標の個体も区別する。
using PositionEdits = std::unordered_map<const Vector3*, Vector3>;
bool SaveScenePositions(const SceneDesc& scene, const PositionEdits& edits);

std::optional<SceneDesc> LoadSceneDesc(const std::string& path);

} // namespace toy::kit
