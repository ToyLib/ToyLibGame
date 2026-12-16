#include "KitCore/FlowDefinition.h"
#include "KitStudio/StudioPaths.h"
#include "Utils/JsonHelper.h"
#include <cmath>
#include <fstream>
#include <set>
#include <stdexcept>

namespace toy::kit {
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(FlowDefinition::Route, signal, target)
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(FlowDefinition::Node, x, y, routes)
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(FlowDefinition, initial, scenes)

void FlowDefinition::Validate() const
{
    if (!scenes.count(initial)) throw std::runtime_error("Select an initial scene.");
    for (const auto& [id, node] : scenes)
    {
        if (!StudioPaths::ValidId(id) || !std::isfinite(node.x) || !std::isfinite(node.y))
            throw std::runtime_error("Invalid scene: " + id);
        std::set<std::string> signals;
        for (const auto& route : node.routes)
        {
            if (route.signal.empty() || !signals.insert(route.signal).second)
                throw std::runtime_error(id + ": empty or duplicate signal " + route.signal);
            if (!scenes.count(route.target))
                throw std::runtime_error(id + ": choose a destination for " + route.signal);
        }
    }
}

FlowDefinition FlowDefinition::Load(const std::filesystem::path& file)
{
    auto flow = nlohmann::json::parse(std::ifstream(file)).get<FlowDefinition>();
    flow.Validate();
    return flow;
}

void FlowDefinition::Save(const std::filesystem::path& file, const FlowDefinition* original) const
{
    Validate();
    if (original && nlohmann::json::parse(std::ifstream(file)) != nlohmann::json(*original))
        throw std::runtime_error("File changed on disk. Reload before saving.");
    if (!(original ? JsonHelper::ReplaceWithBackup(file, *this) : JsonHelper::CreateNewFile(file, *this)))
        throw std::runtime_error("Cannot save " + file.string());
}
}
