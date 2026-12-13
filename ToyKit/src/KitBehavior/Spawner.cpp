#include "KitBehavior/Spawner.h"
#include "Utils/JsonHelper.h"

#include <iostream>
#include <stdexcept>

namespace toy::kit {
namespace {

using Json = nlohmann::json;

float ReadNonNegative(const Json& obj, const char* key)
{
    const auto& value = obj.at(key);
    if (!value.is_number() || !std::isfinite(value.get<float>()) || value.get<float>() < 0)
        throw std::invalid_argument(std::string(key) + " must be a finite non-negative number");
    return value.get<float>();
}

SpawnPointDesc ReadPoint(const Json& obj)
{
    SpawnPointDesc point;
    if (!JsonHelper::GetVector3(obj, "position", point.position))
        throw std::invalid_argument("position must be [x, y, z]");
    for (const auto& v : obj.at("position"))
        if (!v.is_number() || !std::isfinite(v.get<float>()))
            throw std::invalid_argument("position must contain finite numbers");

    if (obj.contains("maxAlive"))
    {
        const auto& count = obj.at("maxAlive");
        if (!count.is_number_unsigned() || count == 0)
            throw std::invalid_argument("maxAlive must be a positive integer");
        point.maxAlive = count.get<size_t>();
    }
    if (obj.contains("radius")) point.radius = ReadNonNegative(obj, "radius");
    if (obj.contains("respawnDelaySec")) point.respawnDelaySec = ReadNonNegative(obj, "respawnDelaySec");
    return point;
}

} // namespace

std::optional<std::vector<SpawnerDesc>> LoadSpawners(const std::string& path)
{
    Json root;
    if (!JsonHelper::LoadFromFile(path, root)) return std::nullopt;

    std::vector<SpawnerDesc> result;
    std::string location = "spawners";
    try
    {
        const auto& spawners = root.at("spawners");
        if (!spawners.is_array()) throw std::invalid_argument("expected array");
        for (const auto& entry : spawners)
        {
            location = "spawners[" + std::to_string(result.size()) + "]";
            SpawnerDesc desc;
            desc.type = entry.at("type").get<std::string>();
            if (desc.type.empty()) throw std::invalid_argument("empty type");
            desc.respawnDelaySec = ReadNonNegative(entry, "respawnDelaySec");

            const auto& points = entry.at("points");
            if (!points.is_array()) throw std::invalid_argument("points must be an array");
            const auto prefix = location + ".points[";
            for (const auto& point : points)
            {
                location = prefix + std::to_string(desc.points.size()) + "]";
                desc.points.push_back(ReadPoint(point));
            }
            result.push_back(std::move(desc));
        }
    }
    catch (const std::exception& e)
    {
        std::cerr << "[Spawner] " << path << " " << location << ": " << e.what() << '\n';
        return std::nullopt;
    }
    return result;
}

} // namespace toy::kit
