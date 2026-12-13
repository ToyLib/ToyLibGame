#include "Difficulty.h"
#include "Utils/JsonHelper.h"

#include <cmath>
#include <iostream>
#include <stdexcept>

namespace onitaiji {

Difficulty LoadDifficulty(const std::string& path)
{
    nlohmann::json root;
    if (!JsonHelper::LoadFromFile(path, root)) return {};

    try
    {
        const auto& preset = root.at(root.at("active").get<std::string>());
        const auto& ratio = preset.at("spawnPointRatio");
        const auto& scale = preset.at("respawnTimeScale");
        if (!ratio.is_number() || ratio < 0 || ratio > 1)
            throw std::invalid_argument("spawnPointRatio must be between 0 and 1");
        if (!scale.is_number() || !std::isfinite(scale.get<float>()) || scale.get<float>() <= 0)
            throw std::invalid_argument("respawnTimeScale must be positive");
        return {ratio.get<double>(), scale.get<float>()};
    }
    catch (const std::exception& e)
    {
        std::cerr << "[Difficulty] " << path << ": " << e.what()
                  << " (using unmodified stage settings)\n";
        return {};
    }
}

void Difficulty::Apply(toy::kit::SpawnerDesc& spawner) const
{
    // JSON の並び順を出現の優先順位とする。難易度を上げても既存の地点は残る。
    const auto count = static_cast<size_t>(std::ceil(spawner.points.size() * spawnPointRatio));
    spawner.points.resize(count);

    // 地点別の指定があるときも倍率は一度だけ掛ける。
    spawner.respawnDelaySec *= respawnTimeScale;
    for (auto& point : spawner.points)
    {
        if (point.respawnDelaySec) *point.respawnDelaySec *= respawnTimeScale;
    }
}

} // namespace onitaiji
