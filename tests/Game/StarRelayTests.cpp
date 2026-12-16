#include "TestSupport.h"
#include "../../Game/StarRelay/Scenes/SceneChecks.h"
#include "KitStudio/StudioPaths.h"
#include "KitScene/IScene.h"
#include <fstream>
#include <filesystem>
#include "Utils/JsonHelper.h"

namespace tests {
namespace {
using namespace toy::kit;

void SceneChecks()
{
    namespace fs = std::filesystem;
    using namespace game_entry::StarRelay;
    const auto game = fs::path(__FILE__).parent_path().parent_path().parent_path() / "Game/StarRelay";
    toy::Application app;
    StudioPaths::MountProject(*app.GetAssetManager(), game);
    auto scene = LoadSceneDesc((game / "Studio/Scenes/Run/Layout.json").string());
    CHECK(scene && scene->playArea);
    auto hud = LoadSceneHud(game, "Run");
    SceneDiagnostics report{*app.GetAssetManager(), scene->sourcePath, "HUDs/Run.json"};
    report.CheckLayout(*scene);
    HudBindings bindings;
    bindings.BindText("Score", [] { return "Score"; });
    bindings.BindText("Goal", [] { return "Goal"; });
    bindings.BindText("Controls", [] { return "Controls"; });
    bindings.BindGauge("Pulse", [] { return .5f; });
    bindings.ShowTextWhen("Deliver", [](auto&) { return true; });
    report.CheckHud(hud, bindings);
    CheckRunLayout(*scene, {}, report);
    CheckRunHud(hud, report);
    CHECK(!report.layoutBlocked && report.issues.empty());

    auto has = [&](const std::string& file, const std::string& id, const std::string& text) {
        return std::ranges::any_of(report.issues, [&](const std::string& issue) {
            return issue.find(file) != std::string::npos && issue.find("[" + id + "]") != std::string::npos &&
                   issue.find(text) != std::string::npos;
        });
    };
    scene->grounds.front().model = "ToyKit/Terrain/Missing.glb";
    scene->npcs.clear();
    scene->markers.clear();
    SceneMarker start{"Spike", Vector3(30,0,0)};
    start.group = "Spikes";
    scene->markers.push_back(start);
    report.CheckLayout(*scene);
    CheckRunLayout(*scene, {}, report);
    CHECK(report.layoutBlocked);
    CHECK(has("Layout.json", "ground[0]", "Missing.glb"));
    CHECK(has("Layout.json", "Master", "missing") && has("Layout.json", "Stars", "no stars"));
    CHECK(has("Layout.json", "Spike", "outside") && has("Layout.json", "Spike", "destination"));
    auto& score = hud.slots.front().children.front();
    CHECK(score.id == "Score" && score.widget);
    score.type = HudSlotType::Gauge;
    score.widget->font = "ToyKit/Font/Missing.ttf";
    report.CheckHud(hud, bindings);
    CheckRunHud(hud, report);
    CHECK(has("Run.json", "Score", "expected Text, got Gauge"));
    CHECK(has("Run.json", "Score", "Missing.ttf"));
    score.type = HudSlotType::Text;
    score.widget.reset();
    bindings.BindGauge("Missing", [] { return 1.f; });
    report.CheckHud(hud, bindings);
    CHECK(has("Run.json", "Score", "enable Create widget"));
    CHECK(has("Run.json", "Missing", "missing HUD slot"));

    std::string error;
    CHECK(!ParseSceneLayout("Layout.json", R"({"markers":[{"id":"RouteA","position":[0,0,0],
          "route":{"to":"Gone"}}]})", error));
    CHECK(error.find("RouteA") != std::string::npos && error.find("Gone") != std::string::npos);
}
} // namespace

void RunStarRelayTests()
{
    SceneChecks();
}
} // namespace tests
