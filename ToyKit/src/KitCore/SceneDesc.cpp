#include "KitCore/SceneDesc.h"
#include "Utils/JsonHelper.h"

#include <iostream>
#include <filesystem>
#include <fstream>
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

Vector3 ReadVector(const Json& obj, const char* key)
{
    const auto& values = obj.at(key);
    if (!values.is_array() || values.size() != 3)
        throw std::invalid_argument(std::string(key) + " must be [x, y, z]");
    for (const auto& v : values)
        if (!v.is_number() || !std::isfinite(v.get<float>()))
            throw std::invalid_argument(std::string(key) + " must contain finite numbers");
    return Vector3(values[0].get<float>(), values[1].get<float>(), values[2].get<float>());
}

SpawnPointDesc ReadPoint(const Json& obj)
{
    SpawnPointDesc point;
    point.position = ReadVector(obj, "position");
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

std::vector<SpawnerDesc> ReadSpawners(const Json& root, std::string& location)
{
    std::vector<SpawnerDesc> result;
    location = "spawners";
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
    return result;
}

ScenePlacement ReadPlacement(const Json& obj, bool typed)
{
    ScenePlacement item;
    if (typed)
    {
        item.type = obj.at("type").get<std::string>();
        if (item.type.empty()) throw std::invalid_argument("empty type");
    }
    item.position = ReadVector(obj, "position");
    if (obj.contains("yaw"))
    {
        const auto& yaw = obj.at("yaw");
        if (!yaw.is_number() || !std::isfinite(yaw.get<float>()))
            throw std::invalid_argument("yaw must be a finite number");
        item.rotation = Quaternion(Vector3::UnitY, Math::ToRadians(yaw.get<float>()));
    }
    if (obj.contains("scale"))
    {
        item.scale = ReadNonNegative(obj, "scale");
        if (*item.scale == 0) throw std::invalid_argument("scale must be positive");
    }
    return item;
}

std::vector<ScenePlacement> ReadPlacements(const Json& root, const char* key, std::string& location)
{
    std::vector<ScenePlacement> result;
    if (!root.contains(key)) return result;
    location = key;
    const auto& entries = root.at(key);
    if (!entries.is_array()) throw std::invalid_argument("expected array");
    for (size_t i = 0; i < entries.size(); ++i)
    {
        location = std::string(key) + "[" + std::to_string(i) + "]";
        const auto& entry = entries[i];
        auto item = ReadPlacement(entry, true);
        size_t count = 1;
        Vector3 offset = Vector3::Zero;
        if (entry.contains("repeat"))
        {
            const auto& repeat = entry.at("repeat");
            const auto& n = repeat.at("count");
            if (!n.is_number_unsigned() || n == 0 || n > result.max_size() - result.size())
                throw std::invalid_argument("invalid repeat.count");
            count = n.get<size_t>();
            offset = ReadVector(repeat, "offset");
        }
        // count は先頭を含む総数。配置を展開してからゲーム側に渡す。
        const Vector3 origin = item.position;
        for (size_t index = 0; index < count; ++index)
        {
            item.position = origin + offset * static_cast<float>(index);
            result.push_back(item);
        }
    }
    return result;
}

} // namespace

std::optional<SceneDesc> LoadSceneDesc(const std::string& path)
{
    Json root;
    if (!JsonHelper::LoadFromFile(path, root)) return std::nullopt;
    std::string location = "root";
    try
    {
        if (!root.is_object()) throw std::invalid_argument("expected object");
        SceneDesc scene;
        location = "player";
        if (root.contains("player")) scene.player = ReadPlacement(root.at("player"), false);
        scene.staticObjects = ReadPlacements(root, "staticObjects", location);
        scene.npcs = ReadPlacements(root, "npcs", location);
        if (root.contains("spawners")) scene.spawners = ReadSpawners(root, location);
        scene.sourcePath = path;
        scene.sourceJson = root.dump();
        return scene;
    }
    catch (const std::exception& e)
    {
        std::cerr << "[Scene] " << path << " " << location << ": " << e.what() << '\n';
        return std::nullopt;
    }
}

bool SaveScenePositions(const SceneDesc& scene, const PositionEdits& edits)
{
    if (edits.empty() || scene.sourcePath.empty()) return false;
    std::ifstream input(scene.sourcePath);
    if (!input) return false;
    auto root = Json::parse(input, nullptr, false);
    input.close();
    if (root.is_discarded() || root.dump() != scene.sourceJson) return false;

    size_t applied = 0;
    auto put = [&](Json& entry, const Vector3& original, bool expand = false)
    {
        auto it = edits.find(&original);
        if (it == edits.end() && !expand) return;
        const auto& p = it == edits.end() ? original : it->second;
        if (!std::isfinite(p.x) || !std::isfinite(p.y) || !std::isfinite(p.z)) return;
        // 表示精度で調整した値に float から double への変換誤差を残さない。
        const auto number = [](float v)
        {
            const double rounded = std::round(double(v) * 100.0) / 100.0;
            return float(rounded) == v ? rounded : double(v);
        };
        entry["position"] = {number(p.x), number(p.y), number(p.z)};
        if (it != edits.end()) ++applied;
    };
    if (scene.player) put(root.at("player"), scene.player->position);
    // repeat の一部を移動した列だけ展開する。未知の属性や他の列は残す。
    auto patch = [&](const char* key, const std::vector<ScenePlacement>& items)
    {
        if (items.empty()) return;
        Json result = Json::array();
        size_t first = 0;
        for (const auto& entry : root.at(key))
        {
            const size_t count = entry.contains("repeat") ?
                entry.at("repeat").at("count").get<size_t>() : 1;
            bool changed = false;
            for (size_t i = first; i < first + count; ++i)
                changed |= edits.contains(&items.at(i).position);
            if (!changed)
            {
                result.push_back(entry);
                first += count;
                continue;
            }
            for (size_t i = first; i < first + count; ++i)
            {
                auto copy = entry;
                copy.erase("repeat");
                put(copy, items.at(i).position, true);
                result.push_back(std::move(copy));
            }
            first += count;
        }
        root[key] = std::move(result);
    };
    patch("npcs", scene.npcs);
    patch("staticObjects", scene.staticObjects);
    for (size_t i = 0; i < scene.spawners.size(); ++i)
    {
        const auto& points = scene.spawners[i].points;
        for (size_t j = 0; j < points.size(); ++j)
            put(root.at("spawners").at(i).at("points").at(j), points[j].position);
    }
    if (applied != edits.size()) return false;

    // 書き込み途中のファイルをゲームから読ませない。
    const auto temp = scene.sourcePath + ".tmp";
    std::error_code ec;
    if (std::filesystem::exists(temp, ec) || ec) return false;
    std::ofstream out(temp);
    if (!out) return false;
    out << root.dump(2) << '\n';
    out.close();
    if (out) std::filesystem::rename(temp, scene.sourcePath, ec);
    if (out && !ec) return true;
    std::filesystem::remove(temp, ec);
    return false;
}

std::optional<std::vector<SpawnerDesc>> LoadSpawners(const std::string& path)
{
    Json root;
    if (!JsonHelper::LoadFromFile(path, root)) return std::nullopt;
    std::string location;
    try
    {
        return ReadSpawners(root, location);
    }
    catch (const std::exception& e)
    {
        std::cerr << "[Spawner] " << path << " " << location << ": " << e.what() << '\n';
        return std::nullopt;
    }
}

} // namespace toy::kit
