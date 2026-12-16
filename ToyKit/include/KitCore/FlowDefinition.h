#pragma once
#include <filesystem>
#include <map>
#include <string>
#include <vector>

namespace toy::kit {
struct FlowDefinition
{
    struct Route { std::string signal, target; };
    struct Node
    {
        float x = 0, y = 0;
        std::vector<Route> routes;
    };

    std::string initial;
    std::map<std::string, Node> scenes;

    void Validate() const;
    static FlowDefinition Load(const std::filesystem::path& file);
    void Save(const std::filesystem::path& file, const FlowDefinition* original) const;
};
}
