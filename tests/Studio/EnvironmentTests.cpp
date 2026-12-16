#include "TestSupport.h"
#include "../../tools/Studio/ScenarioDesigner/Document.h"
#include "../../ToyKit/src/KitScene/EnvironmentJson.h"
#include "KitStudio/StudioPaths.h"
#include "KitScene/IScene.h"
#include <fstream>
#include <filesystem>
#include "Utils/JsonHelper.h"

namespace tests {
namespace {
using namespace toy::kit;

void EnvironmentPresets()
{
    namespace fs = std::filesystem;
    const auto root = fs::temp_directory_path() / ("PresetTest_" + std::to_string(SDL_GetTicksNS()));
    const auto scenes = root / "Studio/Scenes";
    const auto dir = scenes / "Field/Environments";
    fs::create_directories(dir);
    fs::create_directories(scenes / "Snow/Environments");
    const auto data = detail::EncodeEnvironment(EnvironmentDesc{});
    for (auto file : {"Sunset.json", "Night.json", "Night.json.bak01", "Default.json", "bad name.json"})
        std::ofstream(dir / file) << data;
    std::ofstream(scenes / "Snow/Environments/Storm.json") << data;
    const std::vector<std::string> field{"Default", "Night", "Sunset"};
    CHECK(SceneEnvironment::ListPresets(root.string(), "Field") == field);
    const std::vector<std::string> snow{"Default", "Storm"};
    CHECK(SceneEnvironment::ListPresets(root.string(), "Snow") == snow);
    CHECK(SceneEnvironment::ListPresets(root.string(), "Title") == std::vector<std::string>{"Default"});
    CHECK(SceneEnvironment::ListPresets(root.string(), "../Field").empty());
    std::ofstream(scenes / "Snow/Environments/Night.json") << data;
    const auto choices = scenario_designer::ScanEnvironments(root);
    CHECK(choices.size() == 3);
    const std::vector<std::string> shared{"Field", "Snow"};
    CHECK(choices.at("Night") == shared && choices.at("Storm").front() == "Snow");

    scenario_designer::Document draft;
    draft.New(root / "Studio/Scenarios", "Dusk");
    auto& node = draft.data["nodes"][0];
    node["text"] = "Good evening";
    node["environment"]["id"] = "Night";
    draft.Save();
    CHECK(LoadScenario(draft.file).lines.at("start").environment == "Night");
    node["environment"]["id"] = "Default";
    draft.Save();
    CHECK(LoadScenario(draft.file).lines.at("start").environment == "Default");
    node.erase("environment");
    draft.Save();
    CHECK(!LoadScenario(draft.file).lines.at("start").environment);
    fs::remove_all(root);
}

void EnvironmentSkies()
{
    using toy::kit::detail::EncodeEnvironment;
    using toy::kit::detail::DecodeEnvironment;
    EnvironmentDesc d;
    d.sun.Position = Vector3::UnitY;
    d.sun.Target = Vector3::Zero;
    d.fog.MinDist = 1;
    d.fog.MaxDist = 100;
    auto root = EncodeEnvironment(d);
    root.erase("sky");
    CHECK(DecodeEnvironment(root).sky == SkyType::Weather);
    root["weather"]["dome"] = false;
    CHECK(DecodeEnvironment(root).sky == SkyType::None);

    root["sky"] = {{"type", "Space"}, {"rotationSpeed", -0.25}};
    d = DecodeEnvironment(root);
    CHECK(d.sky == SkyType::Space && d.space.rotationSpeed == -0.25f);
    CHECK(d.space.starDensity == toy::SpaceDomeSettings{}.starDensity);
    d.space.starDensity = 0.4f;
    d.space.starBrightness = 1.5f;
    d.space.nebulaStrength = 0.8f;
    d.weather = toy::WeatherType::SNOW;
    auto saved = EncodeEnvironment(d);
    CHECK(saved["weather"]["dome"] == false);
    auto incomplete = saved;
    incomplete.erase("postEffect");
    bool missingPostRejected = false;
    try { DecodeEnvironment(incomplete); }
    catch (const std::exception&) { missingPostRejected = true; }
    CHECK(missingPostRejected);
    const auto copy = DecodeEnvironment(saved);
    CHECK(copy.sky == SkyType::Space && copy.weather == toy::WeatherType::SNOW);
    CHECK(copy.space.starDensity == 0.4f && copy.space.starBrightness == 1.5f);
    CHECK(copy.space.nebulaStrength == 0.8f && copy.space.rotationSpeed == -0.25f);
    for (const auto& invalid : {nlohmann::json{{"type", "Unknown"}},
                                nlohmann::json{{"type", "Space"}, {"starDensity", 2}}})
    {
        saved["sky"] = invalid;
        bool rejected = false;
        try { DecodeEnvironment(saved); }
        catch (const std::invalid_argument&) { rejected = true; }
        CHECK(rejected);
    }
}
} // namespace

void RunEnvironmentTests()
{
    EnvironmentPresets();
    EnvironmentSkies();
}
} // namespace tests
