#include "TestSupport.h"
#include "../Game/StarRelay/Scenes/SceneChecks.h"
#include "Asset/Font/TextFont.h"
#include "KitUI/HUD/HudLayout.h"
#include "../ToyKit/src/KitUI/HUD/HudWidgetBinding.h"
#include <imgui.h>
#include "../ToyKit/src/KitEditor/HUD/HudEditor.h"
#include "../tools/Studio/ScenarioDesigner/Document.h"
#include "KitScenario/ScenarioPlayer.h"
#include "../ToyKit/src/KitScene/EnvironmentJson.h"
#include "TestBody.h"
#include "KitStudio/StudioPaths.h"
#include "KitStudio/StudioSettings.h"
#include "KitCharacter/CharacterCatalog.h"
#include "../tools/Studio/CharacterDesigner/Project.h"
#include "../tools/Studio/StudioConfig/Projects.h"
#include "../tools/Studio/StudioConfig/StandardAssets.h"
#include <fstream>
#include "KitScene/IScene.h"
#include "KitCore/GameFlow.h"
#include "KitObject/ObjectData.h"
#include "../ToyKit/src/KitEditor/Layout/LayoutDraft.h"
#include "../ToyKit/src/KitEditor/Layout/LayoutOverview.h"
#include <filesystem>
#include "KitCharacter/CharacterFile.h"
#include "Utils/JsonHelper.h"
#include "KitCharacter/CharacterFactory.h"

namespace tests {
namespace {
using namespace toy::kit;

void SceneChecks()
{
    namespace fs = std::filesystem;
    using namespace game_entry::StarRelay;
    const auto game = fs::path(__FILE__).parent_path().parent_path() / "Game/StarRelay";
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

void Scenarios()
{
    const auto dir = std::filesystem::path(__FILE__).parent_path().parent_path()
        / "Game/OniTaiji/Studio/Scenarios";
    ScenarioCatalog catalog;
    catalog.Load(dir.parent_path().parent_path());
    const auto& intro = catalog.Get("Prologue");
    const auto& opening = intro.lines.at(intro.start);
    CHECK(opening.speaker.empty() && opening.camera && opening.environment == "Narration");
    CHECK(opening.camera->position == "MasterCloseUp" && opening.camera->actor == "Master");
    CHECK(opening.camera->marker == "Camera" && opening.camera->duration == 0.f);
    const auto& conversation = intro.lines.at("bundle");
    CHECK(conversation.camera && conversation.camera->position == "Departure");
    CHECK(conversation.environment == "Default");
    const auto& camera = intro.lines.at("dumplings").camera;
    CHECK(camera && camera->position == "HeroCloseUp" && camera->actor == "Toby");
    CHECK(camera->marker == "Camera" && camera->offset[1] == 0.f && camera->duration == .65f);
    const auto& master = intro.lines.at("share").camera;
    CHECK(master && master->actor == "Master" && master->marker == "Camera");
    CHECK(intro.lines.at("farewell").camera->offset[1] == -.55f);
    const auto atOrigin = ParseScenario(R"({"eventID":"Old","start":"a","nodes":[
        {"id":"a","text":"x","camera":{"position":"Cam","lookAt":{"actor":"A"}}}]})");
    CHECK(atOrigin.lines.at("a").camera->offset[1] == 0.f);
    const auto& talk = catalog.Get("MasterTalk");
    const auto& greeting = talk.lines.at(talk.start);
    CHECK(greeting.Message().starts_with("師匠「"));
    const auto& reply = talk.lines.at(greeting.routes.front().next);
    CHECK(reply.speaker == "桃太郎");
    const auto& offer = talk.lines.at(reply.routes.front().next);
    CHECK(offer.choices.size() == 2);
    CHECK(offer.routes.at(0).signal == "GoSnow");
    const auto& later = talk.lines.at(offer.routes.at(1).next);
    CHECK(later.routes.front().next.empty() && later.routes.front().signal.empty());

    const auto& snow = catalog.Get("SnowMasterTalk");
    const auto& back = snow.lines.at(snow.start);
    CHECK(back.speaker == "師匠" && back.choices.size() == 2);
    CHECK(back.routes.at(0).signal == "GoField");
    const auto& stay = snow.lines.at(back.routes.at(1).next);
    CHECK(stay.routes.front().signal.empty() && stay.routes.front().next.empty());

    const auto& story = catalog.Get("Story");
    const auto& narration = story.lines.at(story.start);
    CHECK(narration.Message() == narration.text);
    CHECK(narration.routes.at(0).signal == "GoField");
    CHECK(narration.routes.at(1).next == story.start);

    for (auto nodes : {
        R"([{"id":"a","text":"x","camera":{"position":"Cam","lookAt":{"actor":"A"},"duration":-1}}])",
        R"([{"id":"a","text":"x","camera":{"position":"Cam","lookAt":{"actor":"A","offset":[1,2]}}}])",
        R"([{"id":"a","text":"x","camera":{"position":"Cam","lookAt":{"actor":""}}}])",
        R"([{"id":"a","text":"x","environment":{"id":"../Night"}}])",
        R"([{"id":"a","text":"x","environment":{"id":""}}])",
        R"([{"id":"a","text":"x","next":"missing"}])",
        R"([{"id":"a","text":"x"},{"id":"a","text":"y"}])",
        R"([{"id":"a","text":"x","choices":[]}])",
        R"([{"id":"a","text":"x","next":"a","signal":"done"}])"})
    {
        bool rejected = false;
        try { ParseScenario(std::string(R"({"eventID":"Test","start":"a","nodes":)") + nodes + "}"); }
        catch (const std::exception&) { rejected = true; }
        CHECK(rejected);
    }
}

void ScenarioEvents()
{
    namespace fs = std::filesystem;
    const auto assets = fs::temp_directory_path() / ("ScenarioEvents_" + std::to_string(SDL_GetTicksNS()));
    const auto dir = assets / "Studio/Scenarios/Field";
    fs::create_directories(dir);
    const auto file = dir / "renamed.json";
    std::ofstream(file) << R"({"eventID":"Talk","start":"a","nodes":[{"id":"a","text":"Hello"}]})";

    ScenarioCatalog catalog;
    catalog.Load(assets);
    toy::Application app;
    Body npc(app);
    auto* trigger = npc.CreateEventTrigger({.eventID = "Talk"});
    std::string message;
    trigger->OnTriggered().Connect([&](const EventTriggeredEvent& event)
    {
        const auto& scenario = catalog.Get(event.eventID);
        message = scenario.lines.at(scenario.start).Message();
    });
    CHECK(trigger->Fire() && message == "Hello");

    auto unavailable = [&](const char* id)
    {
        try { catalog.Get(id); }
        catch (const std::runtime_error&) { return true; }
        return false;
    };
    CHECK(unavailable("renamed"));
    fs::copy_file(file, dir.parent_path() / "other.json");
    catalog.Load(assets);
    CHECK(unavailable("Talk"));
    fs::remove_all(assets);

    for (auto json : {
        R"({"start":"a","nodes":[{"id":"a","text":"Hello"}]})",
        R"({"eventID":"","start":"a","nodes":[{"id":"a","text":"Hello"}]})"})
    {
        bool rejected = false;
        try { ParseScenario(json); }
        catch (const std::exception&) { rejected = true; }
        CHECK(rejected);
    }
}

void ScenarioCameraEditing()
{
    using namespace scenario_designer;
    const auto assets = fs::path(__FILE__).parent_path().parent_path() / "Game/OniTaiji";
    auto options = CameraOptions::Scan(assets);
    const auto& markers = options.scenes.at("Prologue");
    CHECK(std::find(markers.begin(), markers.end(), "HeroCloseUp") != markers.end());
    CHECK(options.actors.at("Toby").markers.front() == "Camera");
    CHECK(options.actors.at("Master").markers.front() == "Camera");

    const auto dir = fs::temp_directory_path() / ("CameraEdit_" + std::to_string(SDL_GetTicksNS()));
    fs::create_directories(dir);
    const auto file = dir / "Prologue.json";
    fs::copy_file(assets / "Studio/Scenarios/Prologue.json", file);
    Document draft;
    draft.Open(file);
    CHECK(!draft.Dirty());
    auto& node = draft.data["nodes"][draft.Find("dumplings")];
    auto& camera = node["camera"];
    camera["position"] = "MasterCloseUp";
    auto& look = camera["lookAt"];
    options.ChangeActor(look, "Master");
    CHECK(look.at("marker") == "Camera");
    camera["duration"] = 0.25;
    look["offset"] = {0, .2, 0};
    draft.Save();
    const auto saved = LoadScenario(file);
    const auto& cue = saved.lines.at("dumplings").camera;
    CHECK(cue && cue->actor == "Master" && cue->position == "MasterCloseUp");
    CHECK(cue->marker == "Camera" && cue->duration == .25f && cue->offset[1] == .2f);
    CHECK(saved.lines.at("farewell").camera->actor == "Toby");
    options.actors["Other"] = {};
    options.ChangeActor(look, "Other");
    CHECK(!look.contains("marker"));
    node.erase("camera");
    draft.Save();
    CHECK(!LoadScenario(file).lines.at("dumplings").camera);
    fs::remove_all(dir);
}

void ScenarioEditing()
{
    namespace fs = std::filesystem;
    using namespace scenario_designer;
    const auto dir = fs::temp_directory_path() / ("ScenarioEdit_" + std::to_string(SDL_GetTicksNS()));
    fs::create_directories(dir / "Field");
    const auto file = dir / "Field/renamed.json";
    const auto source = fs::path(__FILE__).parent_path().parent_path() /
        "Game/OniTaiji/Studio/Scenarios/MasterTalk.json";
    fs::copy_file(source, file);
    auto entries = Scan(dir);
    CHECK(entries.size() == 1 && entries[0].id == "MasterTalk" && entries[0].error.empty());
    Document draft;
    draft.Open(entries.front().file);
    auto rejects = [](auto action) {
        try { action(); }
        catch (const std::exception&) { return true; }
        return false;
    };
    CHECK(!draft.Dirty());
    CHECK(rejects([&] { draft.Remove(draft.Find("later")); }));
    CHECK(rejects([&] { draft.Rename(draft.Find("ask"), "tracks"); }));
    draft.Rename(draft.Find("tracks"), "opening");
    draft.Rename(draft.Find("later"), "return");
    draft.Rename(draft.Find("ask"), "reply");
    int i = draft.Add();
    CHECK(rejects([&] { draft.Save(); }));
    auto& nodes = draft.data["nodes"];
    nodes[i]["text"] = "また会おう。";
    nodes[i]["editorPos"] = {10, 25};
    nodes[draft.Find("return")]["next"] = nodes[i]["id"];
    draft.AddChoice(i);
    nodes[i]["choices"][0] = {{"text", "戻る"}, {"next", "opening"}};
    draft.AddChoice(i);
    nodes[i]["choices"][1] = {{"text", "終わる"}, {"signal", "Done"}};
    draft.Save();
    CHECK(!draft.Dirty() && fs::exists(file.string() + ".bak01"));
    const auto saved = LoadScenario(file);
    CHECK(saved.start == "opening" && saved.lines.at("opening").routes.front().next == "reply");
    CHECK(saved.lines.at("offer").routes.at(1).next == "return");
    CHECK(saved.lines.at("node1").routes.at(1).signal == "Done");
    draft.Open(file);
    CHECK(draft.data.at("nodes").at(i).at("editorPos").at(1) == 25);
    draft.RemoveChoice(i, 1);
    draft.RemoveChoice(i, 0);
    CHECK(draft.data["nodes"][i]["next"] == "opening");
    draft.Remove(draft.Add());
    fs::copy_file(source, dir / "duplicate.json");
    for (const auto& e : Scan(dir)) CHECK(!e.error.empty());
    fs::copy_file(source, file, fs::copy_options::overwrite_existing);
    CHECK(rejects([&] { draft.Save(); }));
    CHECK(LoadScenario(file).start == "tracks");
    fs::remove_all(dir);
}

void NewScenarioAndPreview()
{
    namespace fs = std::filesystem;
    using namespace scenario_designer;
    const auto assets = fs::temp_directory_path() / ("ScenarioNew_" + std::to_string(SDL_GetTicksNS()));
    const auto dir = assets / "Studio/Scenarios";
    auto rejects = [](auto action) {
        try { action(); }
        catch (const std::exception&) { return true; }
        return false;
    };

    Document draft;
    CHECK(rejects([&] { draft.New(dir, "../bad"); }));
    draft.New(dir, "VillageTalk");
    CHECK(draft.Dirty() && !fs::exists(draft.file));
    CHECK(rejects([&] { draft.Save(); }));
    CHECK(!fs::exists(draft.file));
    auto& opening = draft.data["nodes"].at(0);
    opening["text"] = "旅立ちの朝。";
    draft.Save();
    CHECK(!draft.Dirty() && fs::exists(dir / "VillageTalk.json"));
    CHECK(LoadScenario(draft.file).eventID == "VillageTalk");

    opening["text"] = "準備はいいか？";
    opening["speaker"] = "師匠";
    opening["choices"] = Json::array({
        {{"text","行く"}, {"signal","GoSnow"}},
        {{"text","もう一度"}, {"next","start"}},
        {{"text","やめる"}}
    });
    Preview preview;
    preview.Start(draft.data);
    CHECK(preview.Line().Message() == "師匠「準備はいいか？」");
    CHECK(!preview.CanBack() && preview.Line().choices.size() == 3);
    preview.Advance(1);
    CHECK(preview.CanBack() && preview.Node() == "start");
    preview.Advance(0);
    CHECK(preview.Finished() && preview.Signal() == "GoSnow");
    preview.Back();
    CHECK(!preview.Finished() && preview.Signal().empty());
    preview.Advance(2);
    CHECK(preview.Finished() && preview.Signal().empty());
    preview.Restart();
    CHECK(!preview.CanBack() && !preview.Finished());
    CHECK(LoadScenario(draft.file).lines.at("start").text == "旅立ちの朝。");
    CHECK(draft.Dirty());

    Document other;
    CHECK(rejects([&] { other.New(dir, "VillageTalk"); }));
    other.New(dir, "Camp");
    other.data["nodes"][0]["text"] = "hello";
    fs::create_directories(dir / "Field");
    fs::rename(draft.file, dir / "Field/renamed.json");
    CHECK(rejects([&] { draft.New(dir, "VillageTalk"); }));
    Document first;
    first.New(dir / "Field", "Camp");
    first.data["nodes"][0]["text"] = "first";
    first.Save();
    CHECK(rejects([&] { other.Save(); }));
    CHECK(!fs::exists(other.file));
    fs::remove_all(assets);

    draft.Open(fs::path(__FILE__).parent_path().parent_path() /
        "Game/OniTaiji/Studio/Scenarios/MasterTalk.json");
    preview.Start(draft.data, "offer");
    preview.Advance(1);
    CHECK(preview.Node() == "later");
    preview.Back();
    CHECK(preview.Node() == "offer");
    preview.Advance(0);
    CHECK(preview.Signal() == "GoSnow");
    preview.Restart();
    CHECK(preview.Node() == "offer");
    preview.Start(draft.data);
    preview.Advance();
    CHECK(preview.Node() == "ask");
    CHECK(rejects([&] { preview.Start(draft.data, "missing"); }));
}

void HudLayouts()
{
    const auto path = std::filesystem::path(__FILE__).parent_path() / "fixtures/HudLayout.json";
    const auto hud = LoadHudLayout(path);
    CHECK(hud.id == "Field");
    const auto& panel = hud.slots.front();
    CHECK(panel.type == HudSlotType::Panel && panel.children.size() == 3);
    CHECK(panel.children[2].type == HudSlotType::Gauge && panel.children[2].label == "魔法");
    const auto json = HudLayoutJson(hud);
    auto loaded = ParseHudLayout(json);
    CHECK(HudLayoutJson(loaded) == json);

    const auto boxes = loaded.Resolve(toy::GetUIRootRect(nullptr));
    CHECK(boxes.size() == 7);
    CHECK(boxes.at("PlayerStatus").Left() == 920 && boxes.at("PlayerStatus").Top() == 602);
    CHECK(boxes.at("PlayerHP").Left() == 932 && boxes.at("PlayerHP").Top() == 611);
    CHECK(boxes.at("PlayerMP").Top() == 639 && boxes.at("MagicCooldown").Top() == 667);
    CHECK(boxes.at("Clock").Left() == 1100 && boxes.at("InteractionHint").Top() == 590);
    CHECK(boxes.at("DialogueBox").Left() == 280 && boxes.at("DialogueBox").Bottom() == 696);
    const auto wide = loaded.Resolve({Vector2(-160, 0), Vector2(1600, 720)});
    CHECK(wide.at("PlayerStatus").Right() == 1420 && wide.at("PlayerHP").Left() == 1092);
    CHECK(wide.at("DialogueBox").Left() == 280);

    auto& layout = loaded.slots.back().layout;
    layout.stretch = toy::UIStretch::Horizontal;
    layout.stretchMargin = Vector2(30, 0);
    layout.pivot = toy::UIAnchor::BottomLeft;
    const auto stretched = ParseHudLayout(HudLayoutJson(loaded));
    CHECK(stretched.slots.back().layout.pivot == toy::UIAnchor::BottomLeft);
    CHECK(stretched.Resolve(toy::GetUIRootRect(nullptr)).at("DialogueBox").size.x == 1220);

    auto rejected = [](const nlohmann::json& value) {
        try { ParseHudLayout(value.dump()); }
        catch (const std::exception&) { return true; }
        return false;
    };
    auto data = nlohmann::json::parse(json);
    data["slots"][0]["children"][0]["id"] = "Clock";
    CHECK(rejected(data));
    for (auto change : {R"({"type":"Unknown"})", R"({"layout":{"size":[0,10]}})",
                        R"({"layout":{"anchor":"Wrong"}})", R"({"children":[]})"})
    {
        data = nlohmann::json::parse(json);
        data["slots"][1].merge_patch(nlohmann::json::parse(change));
        CHECK(rejected(data));
    }
}

void HudImages()
{
    namespace fs = std::filesystem;
    using Json = nlohmann::json;
    const fs::path assets = fs::temp_directory_path() / ("HudImages_" + std::to_string(SDL_GetTicksNS()));
    const auto path = assets / "Studio/HUDs/Images.json";
    fs::create_directories(path.parent_path());
    auto data = Json::parse(R"({
        "version":1, "id":"Images", "slots":[
          {"id":"frame","type":"Panel","layout":{"offset":[10,20],"size":[300,200]},
           "children":[
              {"id":"icon","type":"Image","texture":"Studio/Textures/UI/lockon.png","drawOrder":120,
               "layout":{"offset":[20,30],"size":[64,64]},"keep":true}
           ]},
          {"id":"bg","type":"Image","texture":"Studio/Textures/Field/tree.png",
           "layout":{"size":[300,200]}},
          {"id":"empty","type":"Image","layout":{"size":[20,20]}}
        ]})");
    std::ofstream(path) << data.dump();
    HudEditor editor(assets, "Images");
    HudBindings bindings;
    const auto root = toy::GetUIRootRect(nullptr);
    editor.Preview(bindings, root);
    const auto& images = bindings.Images();
    CHECK(bindings.ImagesChanged() && images.size() == 2);
    CHECK(images[0].drawOrder == 100 && images[1].drawOrder == 120);
    CHECK(images[1].texture == "Studio/Textures/UI/lockon.png");
    CHECK(images[1].rect.Left() == 30 && images[1].rect.Top() == 50);
    CHECK(images[1].rect.size.x == 64 && images[1].rect.size.y == 64);
    bindings.MarkImagesApplied();
    editor.Preview(bindings, root);
    CHECK(!bindings.ImagesChanged());

    auto& icon = editor.hud.slots.at(0).children.at(0);
    icon.texture = "Studio/Textures/UI/candidate.png";
    icon.drawOrder = 80;
    CHECK(!images[1].nineSlice.enabled);
    icon.nineSlice = {true, 8, 10, 12, 14, .5f};
    editor.Save();
    editor.Reload();
    editor.Preview(bindings, root);
    CHECK(images.size() == 2 && images[0].drawOrder == 80);
    CHECK(images[0].texture == "Studio/Textures/UI/candidate.png");
    const HudNineSlice expected{true, 8, 10, 12, 14, .5f};
    CHECK(images[0].nineSlice == expected);
    CHECK(expected.Fits(21,25) && !expected.Fits(20,25) && !expected.Fits(21,24));
    editor.hud.slots[0].children[0].nineSlice = {};
    editor.Save();
    editor.Reload();
    editor.Preview(bindings, root);
    CHECK(!images[0].nineSlice.enabled);
    CHECK(Json::parse(std::ifstream(path))["slots"][0]["children"][0]["keep"] == true);
    editor.hud.slots[0].children[0].texture.clear();
    editor.hud.slots[1].texture.clear();
    editor.Save();
    editor.Reload();
    editor.Preview(bindings, root);
    CHECK(images.empty() && bindings.ImagesChanged());
    bindings.MarkImagesApplied();
    CHECK(bindings.Empty());

    auto rejected = [](const Json& value) {
        try { ParseHudLayout(value.dump()); }
        catch (const std::exception&) { return true; }
        return false;
    };
    data["slots"][1]["texture"] = "Studio/Textures/../outside.png";
    CHECK(rejected(data));
    data["slots"][1]["texture"] = "Studio/Textures/UI/lockon.png";
    auto& bg = data["slots"][1];
    bg["nineSlice"] = {{"border", {4,4,-1,4}}};
    CHECK(rejected(data));
    bg["nineSlice"] = {{"border", {4,4,4,4}}, {"cornerScale", 0}};
    CHECK(rejected(data));
    bg.erase("nineSlice");
    data["slots"][1]["drawOrder"] = 1.25;
    CHECK(rejected(data));
    fs::remove_all(assets);
}

void HudWidgets()
{
    toy::Application app;
    HudBindings hud;
    const toy::UIRect root{Vector2::Zero, Vector2(1280, 720)};
    const toy::UIRect fallback{Vector2(10, 20), Vector2(316, 26)};
    auto layout = LoadHudLayout(std::filesystem::path(__FILE__).parent_path() / "fixtures/HudLayout.json");
    int checks = 0;
    for (int visit = 0; visit < 2; ++visit)
    {
        bool visible = true;
        toy::Actor owner(&app);
        toy::kit::detail::GaugeState hp;
        float panelX = 0;
        toy::kit::detail::BindWidget(owner, hud, "PlayerStatus", HudSlotType::Panel, fallback,
            [&](const toy::UIRect& rect, const std::string&) { panelX = rect.Left(); },
            [&] { ++checks; return visible; }, [](bool) {});
        toy::kit::detail::BindWidget(owner, hud, "PlayerHP", HudSlotType::Gauge, fallback,
            [&](const toy::UIRect& rect, const std::string&) { hp.Resize(rect); },
            {}, [&](bool show) { hp.visible = show; });
        hp.SetValue(5, 10);
        hud.SetLayout(layout, root);
        CHECK(panelX == 920);
        CHECK(hp.IsFillVisible() && hp.FillWidth() == 90);
        hp.SetValue(5, 0);
        CHECK(!hp.IsFillVisible() && hp.ratio == 0);
        hp.SetRatio(-1);
        CHECK(!hp.IsFillVisible() && hp.ratio == 0);
        visible = false;
        hud.UpdateVisibility();
        hp.SetValue(20, 10);
        CHECK(!hp.IsFillVisible());
        CHECK(hp.ratio == 1);
        auto edited = layout;
        edited.slots.front().children.front().layout.size.x = 416;
        hud.SetLayout(edited, root);
        CHECK(!hp.IsFillVisible() && hp.FillWidth() == 280);
        visible = true;
        hud.UpdateVisibility();
        CHECK(hp.IsFillVisible());
        hud.SetLayout({}, root);
        CHECK(panelX == 10 && hp.FillWidth() == 180);
        const int before = checks;
        owner.DestroyActor();
        hud.SetLayout(layout, root);
        CHECK(checks == before);
    }
    hud.UpdateVisibility();
}

void StudioHudWidgets()
{
    namespace fs = std::filesystem;
    const auto game = fs::temp_directory_path() / ("StudioHud_" + std::to_string(SDL_GetTicksNS()));
    fs::create_directories(game / "Studio/HUDs");
    const auto file = game / "Studio/HUDs/Run.json";
    fs::copy_file(fs::path(__FILE__).parent_path().parent_path() / "Game/StarRelay/Studio/HUDs/Run.json", file);
    HudEditor editor(game, "Run");
    auto& controls = editor.hud.slots.at(1).children.at(0);
    CHECK(controls.widget && !controls.widget->text);
    controls.widget->fontSize = 28;
    controls.widget->text = "Play";
    editor.Save();
    auto saved = LoadHudLayout(file);
    const auto& style = *saved.slots.at(1).children.at(0).widget;
    CHECK(style.fontSize == 28 && style.text == "Play");
    CHECK(HudLayoutJson(saved) == HudLayoutJson(editor.hud));
    controls.widget->text.reset();
    editor.Save();
    CHECK(!LoadHudLayout(file).slots.at(1).children.at(0).widget->text);
    controls.widget.reset();
    editor.Save();
    CHECK(!LoadHudLayout(file).slots.at(1).children.at(0).widget);
    for (const auto* invalid : {R"({"fontSize":0})", R"({"fontSize":257})", R"({"font":"../x.ttf"})",
                                R"({"color":[0,1,2]})", R"({"alpha":0.5})"})
    {
        auto data = nlohmann::json::parse(HudLayoutJson(saved));
        data["slots"][1]["children"][0]["widget"] = nlohmann::json::parse(invalid);
        bool rejected = false;
        try { ParseHudLayout(data.dump()); }
        catch (const std::exception&) { rejected = true; }
        CHECK(rejected);
    }
    fs::remove_all(game);
}

void HudHierarchy()
{
    namespace fs = std::filesystem;
    const auto assets = fs::temp_directory_path() / ("HudParents_" + std::to_string(SDL_GetTicksNS()));
    const auto path = assets / "Studio/HUDs/Hierarchy.json";
    fs::create_directories(path.parent_path());
    std::ofstream(path) << R"({
        "version":1, "id":"Hierarchy", "slots":[
          {"id":"picture","type":"Image","texture":"Studio/Textures/UI/messagebox.png",
           "drawOrder":80,"keep":true,"layout":{"anchor":"Center","size":[760,180]},
           "children":[{"id":"caption","type":"Text","layout":{"size":[80,20]}}]},
          {"id":"dialog","type":"MessageBox","layout":{"anchor":"Bottom","offset":[-110,-24],"size":[720,160]}}
        ]})";
    HudEditor editor(assets, "Hierarchy");
    const toy::UIRect root{Vector2(-160,0),Vector2(1600,720)};
    const auto before = editor.hud.Resolve(root);
    CHECK(editor.Reparent("picture", "dialog", root));
    CHECK(!editor.Reparent("dialog", "picture", root));
    CHECK(!editor.Reparent("dialog", "dialog", root));
    CHECK(!editor.Reparent("picture", "missing", root));
    CHECK(editor.hud.slots.at(0).message.showBackground && editor.hud.slots.at(0).message.showBorder);
    auto legacy = nlohmann::json::parse(std::ifstream(path));
    legacy["slots"][1]["showFrame"] = false;
    bool rejected = false;
    try { ParseHudLayout(legacy.dump()); }
    catch (const std::exception&) { rejected = true; }
    CHECK(rejected);
    for (bool background : {false, true})
        for (bool border : {false, true})
        {
            auto& message = editor.hud.slots.at(0).message;
            message.showBackground = background;
            message.showBorder = border;
            const auto loaded = ParseHudLayout(HudLayoutJson(editor.hud)).slots.at(0).message;
            CHECK(loaded.showBackground == background && loaded.showBorder == border);
        }
    auto& style = editor.hud.slots.at(0).message;
    CHECK(style.start.x == 16 && style.end.y == 16);
    style.showBackground = false;
    style.showBorder = true;
    style.start = Vector2(32, 12);
    style.end = Vector2(28, 20);
    style.textOffset = Vector2(-4, 3);
    editor.Save();
    editor.Reload();
    const auto after = editor.hud.Resolve(root);
    bool open = false, captionAllowed = true, captionVisible = true;
    HudBindings hud;
    auto place = [](const toy::UIRect&, const std::string&) {};
    HudMessageStyle applied;
    hud.BindMessageBox("dialog", root, [&](const toy::UIRect&, const HudMessageStyle& style) {
        applied = style;
    }, [&] { return open; });
    hud.Bind("caption", HudSlotType::Text, root, place, [&] { return captionAllowed; },
             [&](bool visible) { captionVisible = visible; });
    hud.SetLayout(editor.hud, root);
    CHECK(!applied.showBackground && applied.showBorder && !hud.Images().at(0).visible && !captionVisible);
    CHECK(applied.start.x == 32 && applied.start.y == 12 && applied.end.x == 28 && applied.end.y == 20);
    CHECK(applied.textOffset.x == -4 && applied.textOffset.y == 3);
    hud.MarkImagesApplied();
    editor.Preview(hud, root);
    CHECK(hud.ImagesChanged() && hud.Images().at(0).visible && !captionVisible);
    hud.MarkImagesApplied();
    editor.Preview(hud, root);
    CHECK(!hud.ImagesChanged());
    hud.SetImagePreview(false);
    CHECK(hud.ImagesChanged() && !hud.Images().at(0).visible && !captionVisible);
    hud.MarkImagesApplied();
    open = true;
    hud.UpdateVisibility();
    CHECK(!applied.showBackground && applied.showBorder && hud.ImagesChanged() && hud.Images().at(0).visible && captionVisible);
    hud.MarkImagesApplied();
    captionAllowed = false;
    hud.UpdateVisibility();
    CHECK(!hud.ImagesChanged() && !captionVisible && hud.Images().at(0).visible);
    open = false;
    captionAllowed = true;
    hud.UpdateVisibility();
    CHECK(hud.ImagesChanged() && !hud.Images().at(0).visible && !captionVisible);
    CHECK(editor.hud.slots.size() == 1);
    CHECK(after.at("caption").Left() == before.at("caption").Left());
    CHECK(after.at("picture").Top() == before.at("picture").Top());
    CHECK(after.at("picture").size.x == 760);
    CHECK(nlohmann::json::parse(std::ifstream(path))["slots"][0]["children"][0]["keep"] == true);
    editor.hud.slots.at(0).layout.offset.x += 25;
    CHECK(editor.hud.Resolve(root).at("caption").Left() == before.at("caption").Left() + 25);
    CHECK(editor.Reparent("picture", "", root));
    hud.SetLayout(editor.hud, root);
    CHECK(!applied.showBackground && applied.showBorder && hud.Images().at(0).visible && captionVisible);
    hud.SetLayout({}, root);
    CHECK(applied.showBackground && applied.showBorder && applied.start.x == 16 && applied.textOffset.y == 0);
    editor.hud.slots.at(0).message.showBackground = true;
    editor.hud.slots.at(0).message.showBorder = false;
    CHECK(!editor.Reparent("dialog", "caption", root));
    CHECK(editor.Reparent("dialog", "picture", root));
    editor.Save();
    editor.Reload();
    CHECK(editor.hud.slots.at(0).children.size() == 2);
    CHECK(editor.hud.slots.at(0).children.at(1).message.showBackground);
    CHECK(!editor.hud.slots.at(0).children.at(1).message.showBorder);
    CHECK(editor.hud.slots.at(0).drawOrder == 80);
    CHECK(editor.hud.Resolve(root).at("caption").Left() == before.at("caption").Left() + 25);
    fs::remove_all(assets);
}

void HudAssignmentTests()
{
    namespace fs = std::filesystem;
    const auto assets = fs::temp_directory_path() / ("HudShare_" + std::to_string(SDL_GetTicksNS()));
    const auto dir = assets / "Studio/HUDs";
    fs::create_directories(dir);
    std::ofstream(dir / "Snow.json") << R"({"version":1,"id":"Snow","slots":[]})";
    std::ofstream(dir / "Field.json") << R"({"version":1,"id":"Field","slots":[
        {"id":"DialogueBox","type":"MessageBox","layout":{"size":[720,160]},"children":[
          {"id":"MboxPics","type":"Image","texture":"Studio/Textures/UI/messagebox.png",
           "nineSlice":{"border":[24,24,24,24]},"layout":{"size":[760,180]}}]}]})";
    HudEditor snow(assets, "Snow");
    CHECK(snow.AvailableHuds() == std::vector<std::string>{"Field"});
    CHECK(LoadSceneHud(assets, "Snow").id == "Snow");
    const auto mapping = assets / "Studio/Scenes/Snow/HUD.json";
    CHECK(!fs::exists(mapping));
    snow.Assign("Field");
    CHECK(fs::exists(mapping) && !fs::exists(dir / "Snow.json.bak01"));
    CHECK(LoadSceneHud(assets, "Snow").id == "Field");
    HudEditor reopened(assets, "Snow");
    CHECK(reopened.hud.slots.at(0).children.at(0).nineSlice.enabled);
    HudBindings hud;
    const auto root = toy::GetUIRootRect(nullptr);
    reopened.Preview(hud, root);
    CHECK(hud.Images().at(0).visible);
    hud.SetImagePreview(false);
    CHECK(!hud.Images().at(0).visible);
    reopened.hud.slots.at(0).message.start.x = 31;
    reopened.Save();
    CHECK(LoadSceneHud(assets, "Field").slots.at(0).message.start.x == 31);
    CHECK(LoadSceneHud(assets, "Snow").slots.at(0).message.start.x == 31);
    auto rejects = [](auto action) {
        try { action(); } catch (const std::exception&) { return true; }
        return false;
    };
    CHECK(rejects([&] { reopened.Assign("../Field"); }));
    CHECK(rejects([&] { reopened.Assign("Missing"); }));
    CHECK(LoadSceneHud(assets, "Snow").id == "Field");
    reopened.Assign("Snow");
    CHECK(fs::exists(mapping.string() + ".bak01"));
    CHECK(LoadSceneHud(assets, "Snow").slots.empty());
    CHECK(rejects([&] { snow.Save(); }));
    CHECK(rejects([&] { snow.Assign("Snow"); }));
    snow.Reload();
    CHECK(snow.hud.id == "Snow");
    std::ofstream(mapping) << R"({"version":1,"hudID":"Missing"})";
    HudEditor broken(assets, "Snow");
    broken.Assign("Field");
    CHECK(broken.Reparent("MboxPics", "", root));
    CHECK(rejects([&] { broken.Assign("Snow"); }));
    CHECK(LoadSceneHud(assets, "Snow").id == "Field");
    fs::remove_all(assets);
}

void HudEditing()
{
    namespace fs = std::filesystem;
    const auto assets = fs::temp_directory_path() / ("HudDraft_" + std::to_string(SDL_GetTicksNS()));
    const auto dir = assets / "Studio/HUDs";
    const auto file = dir / "Field.json";
    const auto source = fs::path(__FILE__).parent_path() / "fixtures/HudLayout.json";
    auto json = nlohmann::json::parse(std::ifstream(source));
    json["slots"][0]["children"][0]["style"] = "custom";
    fs::create_directories(dir);
    std::ofstream(file) << json.dump();
    HudEditor editor(assets, "Field");
    HudBindings bindings;
    toy::UIRect live;
    int updates = 0;
    bindings.Bind("PlayerHP", HudSlotType::Gauge, {Vector2(1,2), Vector2(3,4)},
        [&](const toy::UIRect& rect, const std::string& label) {
            ++updates;
            live = rect;
            if (!label.empty()) CHECK(label == "HP");
        });
    const auto viewport = toy::GetUIRootRect(nullptr);
    editor.Preview(bindings, viewport);
    CHECK(live.Left() == 932 && live.Top() == 611);
    editor.Preview(bindings, viewport);
    CHECK(updates == 1);
    // ゲーム側と操作パネルは別の ImGui コンテキストを使用する。
    auto* previous = ImGui::GetCurrentContext();
    auto context = [](float w, float h) {
        auto* ctx = ImGui::CreateContext();
        ImGui::SetCurrentContext(ctx);
        auto& io = ImGui::GetIO();
        io.IniFilename = nullptr;
        io.DisplaySize = {w,h};
        io.BackendFlags |= ImGuiBackendFlags_RendererHasTextures;
        return ctx;
    };
    auto* canvas = context(1280,720);
    auto* controls = context(520,660);
    auto frame = [&](float x, float y, bool down) {
        ImGui::SetCurrentContext(controls);
        ImGui::NewFrame();
        ImGui::SetNextWindowSize({510,650});
        ImGui::Begin("Scene Editor");
        editor.DrawPanel(viewport);
        ImGui::End();
        ImGui::Render();
        ImGui::SetCurrentContext(canvas);
        auto& io = ImGui::GetIO();
        io.AddMousePosEvent(x,y);
        io.AddMouseButtonEvent(ImGuiMouseButton_Left,down);
        ImGui::NewFrame();
        editor.DrawCanvas(Vector2(x,y), true);
        editor.Preview(bindings, viewport);
        ImGui::Render();
        CHECK(ImGui::GetDrawData()->TotalVtxCount > 0);
    };
    // 会話ボックスにも重なる HP 行を選択し、右下ハンドルを操作する。
    frame(950,620,false);
    frame(950,620,true);
    frame(940,618,true);
    frame(940,618,false);
    CHECK(editor.Dirty());
    const auto hpBox = editor.hud.Resolve(toy::GetUIRootRect(nullptr)).at("PlayerHP");
    CHECK(hpBox.Left() == 922 && hpBox.Top() == 609);
    CHECK(live.Left() == 922 && live.Top() == 609);
    frame(hpBox.Right(),hpBox.Bottom(),true);
    frame(hpBox.Right()+3,hpBox.Bottom()+1,true);
    frame(hpBox.Right()+3,hpBox.Bottom()+1,false);
    auto resizedHP = editor.hud.Resolve(toy::GetUIRootRect(nullptr)).at("PlayerHP");
    CHECK(resizedHP.size.x == 319 && resizedHP.size.y == 27);
    CHECK(live.size.x == 319 && live.size.y == 27);
    frame(500,570,false);
    frame(500,570,true);
    frame(500,570,false);
    CHECK(bindings.preview.id == "DialogueBox" && !bindings.preview.text.empty());
    CHECK(bindings.preview.rect.Left() == 280 && bindings.preview.style.start.x == 16);
    bindings.SetMessagePreview("DialogueBox", "プレビュー専用の文章");
    CHECK(bindings.preview.changed && bindings.preview.rect.Left() == 280);
    CHECK(HudLayoutJson(editor.hud).find("プレビュー専用の文章") == std::string::npos);
    bindings.SetImagePreview(false);
    CHECK(bindings.preview.id.empty());
    frame(500,570,false);
    CHECK(bindings.preview.id == "DialogueBox");
    frame(500,220,true);
    frame(500,220,false);
    CHECK(bindings.preview.id.empty());
    ImGui::DestroyContext(canvas);
    ImGui::DestroyContext(controls);
    ImGui::SetCurrentContext(previous);
    editor.Reload();
    CHECK(!editor.Dirty());
    editor.Preview(bindings, viewport);
    CHECK(live.Left() == 932 && live.size.x == 316);
    bindings.Resize({Vector2(-160, 0), Vector2(1600, 720)});
    CHECK(live.Left() == 1092);
    auto mismatch = editor.hud;
    mismatch.slots.front().children.front().type = HudSlotType::Text;
    bindings.SetLayout(mismatch, viewport);
    CHECK(live.Left() == 1 && live.size.x == 3);
    bindings.SetLayout({}, viewport);
    CHECK(live.Top() == 2 && live.size.y == 4);
    auto& panel = editor.hud.slots.at(0);
    const auto root = toy::GetUIRootRect(nullptr);
    const auto before = panel.layout.Resolve(root);
    HudDrag move{before, root, before.pos};
    move.Apply(panel.layout, Vector2(820, 552));
    auto rects = editor.hud.Resolve(root);
    CHECK(rects.at("PlayerHP").Left() == 832 && rects.at("PlayerMP").Top() == 589);
    CHECK(panel.layout.offset.x == -120 && panel.layout.offset.y == -70);

    const auto moved = rects.at("PlayerStatus");
    HudDrag corner{moved, root, moved.pos, -1, -1};
    corner.Apply(panel.layout, Vector2(800, 540));
    const auto resized = panel.layout.Resolve(root);
    CHECK(resized.size.x == 360 && resized.size.y == 110);
    CHECK(resized.Right() == moved.Right() && resized.Bottom() == moved.Bottom());
    CHECK(corner.Bounds(Vector2(1500, 900)).size.x == 1);
    auto& hp = panel.children.at(0).layout;
    HudDrag right{hp.Resolve(resized), resized, Vector2::Zero, 1, 0};
    right.Apply(hp, Vector2(12, 40));
    CHECK(hp.size.x == 328 && hp.size.y == 26 && hp.offset.x == 12);

    editor.Save();
    CHECK(fs::exists(file.string() + ".bak01"));
    auto saved = nlohmann::json::parse(std::ifstream(file));
    CHECK(saved["slots"][0]["children"][0]["style"] == "custom");
    editor.Reload();
    CHECK(editor.hud.Resolve(root).at("PlayerHP").size.x == 328);
    editor.Preview(bindings, viewport);
    CHECK(live.size.x == 328);
    std::ofstream(file) << json.dump();
    bool conflict = false;
    try { editor.Save(); } catch (const std::exception&) { conflict = true; }
    CHECK(conflict && LoadHudLayout(file).Resolve(root).at("PlayerHP").size.x == 316);

    HudEditor fresh(assets, "Snow");
    CHECK(fresh.hud.id == "Snow" && fresh.hud.slots.empty());
    fresh.hud.slots.push_back(editor.hud.slots.front());
    fresh.Save();
    CHECK(LoadHudLayout(dir / "Snow.json").slots.at(0).id == "PlayerStatus");
    fs::remove_all(assets);

    toy::UILayout stretch;
    stretch.anchor = toy::UIAnchor::BottomRight;
    stretch.stretch = toy::UIStretch::Horizontal;
    stretch.size = Vector2(100, 24);
    HudDrag left{stretch.Resolve(root), root, Vector2::Zero, -1, 0};
    left.Apply(stretch, Vector2(50, 0));
    CHECK(stretch.Resolve(root).Left() == 50 && stretch.Resolve(root).Right() == 1280);
}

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

void AssetMounts()
{
    namespace fs = std::filesystem;
    CHECK(TTF_Init());
    {
        toy::AssetManager assets;
        const auto fonts = fs::path(__FILE__).parent_path().parent_path() / "ToyLib/Assets";
        assets.Mount(fonts);
        assets.Mount("System", fonts);
        CHECK(assets.ResolvePath("System") == fonts);
        CHECK(assets.ResolvePath("System/UI/icon.png") == fonts / "UI/icon.png");
        CHECK(assets.ResolvePath("SystemExtra/file") == fonts / "SystemExtra/file");
        auto common = assets.GetFont("System/Hermit-Bold.otf", 16);
        auto local = assets.GetFont("Hermit-Bold.otf", 16);
        CHECK(common && local);
        assets.UnloadData("");
        CHECK(assets.GetFont("System/Hermit-Bold.otf", 16) == common);
        CHECK(assets.GetFont("Hermit-Bold.otf", 16) != local);
        assets.Mount("Other");
        CHECK(assets.ResolvePath("hero.png") == fs::path("Other/hero.png"));
        CHECK(assets.GetFont("System/Hermit-Bold.otf", 16) == common);
        assets.Mount("Studio", "One/Studio");
        assets.Mount("Studio", "Two/Studio");
        CHECK(assets.ResolvePath("Studio/file") == fs::path("Two/Studio/file"));
        assets.Unmount("Studio");
        CHECK(assets.ResolvePath("Studio/file") == fs::path("Other/Studio/file"));
        assets.UnloadData("System");
        CHECK(assets.GetFont("System/Hermit-Bold.otf", 16) != common);
    }
    TTF_Quit();
}

void StudioProjectInitialization()
{
    namespace fs = std::filesystem;
    const auto root = fs::temp_directory_path() / ("StudioInit_" + std::to_string(SDL_GetTicksNS()));
    fs::create_directories(root / "Settings/System");
    fs::create_directories(root / "Managed/Studio");
    fs::create_directories(root / "Runtime/Assets");
    const auto game = root / "Example";
    fs::create_directory(game);
    std::ofstream(game / "Entry.h") << "original";
    const auto list = studio::config::Projects(root);
    CHECK(list.size() == 3 && list.front() == root / "Managed");
    CHECK(!fs::exists(game / "Studio"));
    studio::config::Initialize(game);
    CHECK(studio::Project{game}.Paths().Enabled());
    CHECK(fs::is_regular_file(game / "Studio/Settings.json"));
    for (auto folder : StudioPaths::Folders)
        CHECK(fs::is_directory(game / "Studio" / folder));
    StudioSettings config(game);
    config.Set(StudioPaths::Models, "Art");
    config.Save();
    bool rejected = false;
    try { studio::config::Initialize(game); } catch (const std::exception&) { rejected = true; }
    CHECK(rejected && StudioSettings(game).Value(StudioPaths::Models) == "Art");
    CHECK(fs::file_size(game / "Entry.h") == 8);
    CHECK(!fs::exists(root / "Runtime/Studio"));
    fs::remove_all(root);
}

void StudioConfigSaving()
{
    namespace fs = std::filesystem;
    const auto game = fs::temp_directory_path() / ("StudioConfig_" + std::to_string(SDL_GetTicksNS()));
    fs::create_directories(game / "Studio");
    StudioSettings config(game);
    const auto file = game / "Studio/Settings.json";
    CHECK(config.File() == file && !fs::exists(file) && !config.Dirty());
    CHECK(config.Value(StudioPaths::SE) == "SE");
    config.Set(StudioPaths::Models, "Art/Meshes");
    CHECK(config.Dirty());
    config.Save();
    CHECK(!config.Dirty() && StudioPaths(game).Directory(StudioPaths::Models) == game / "Studio/Art/Meshes");
    CHECK(!fs::exists(game / "Studio/Art"));
    config.Set(StudioPaths::Models, "../outside");
    bool rejected = false;
    try { config.Save(); } catch (const std::invalid_argument&) { rejected = true; }
    CHECK(rejected && StudioSettings(game).Value(StudioPaths::Models) == "Art/Meshes");
    config.Reset();
    std::ofstream(file) << R"({"other":42,"directories":{"se":"SFX","future":"Extra"}})";
    rejected = false;
    try { config.Save(); } catch (const std::runtime_error&) { rejected = true; }
    CHECK(rejected);
    StudioSettings reload(game);
    reload.Reset();
    reload.Save();
    CHECK(fs::exists(game / "Studio/Settings.json.bak01"));
    const auto saved = nlohmann::json::parse(std::ifstream(file));
    CHECK(saved.at("other") == 42 && saved.at("directories").at("future") == "Extra");
    CHECK(!saved.at("directories").contains("se"));
    fs::remove_all(game);
}

void StandardAssets()
{
    namespace fs = std::filesystem;
    using namespace studio::config;
    const auto root = fs::temp_directory_path() / ("StandardAssets_" + std::to_string(SDL_GetTicksNS()));
    const auto game = root / "Game/Example";
    const auto standard = root / "ToyKit/Assets";
    fs::create_directories(game / "Studio");
    fs::create_directories(standard);
    fs::copy(fs::path(__FILE__).parent_path().parent_path() / "ToyKit/Assets",
             standard, fs::copy_options::recursive);
    std::ofstream(game / "Studio/Settings.json") << R"({"directories":{"models":"Art/Models"}})";
    const StudioPaths paths(game);
    toy::AssetManager assets;
    StudioPaths::MountProject(assets, game);
    const std::string hero = "ToyKit/Models/Hero/hero_f.gltf";
    const auto mesh = standard / "Models/Hero/hero_f.gltf";
    CHECK(paths.Resolve(hero) == mesh && assets.ResolvePath(hero) == mesh);
    CHECK(character_designer::ModelPath(game, mesh) == hero);
    CHECK(paths.Resolve("ToyKit/../escape").empty());
    CHECK(paths.Meshes(StudioPaths::Terrain) == std::vector<std::string>{"ToyKit/Terrain/Field.glb"});
    const auto sounds = paths.AssetFiles(StudioPaths::SE, {".wav"});
    for (const auto* sound : {StandardUI::DecideSound, StandardUI::CancelSound, "ToyKit/SE/Walk.wav",
                              "ToyKit/SE/Cast.wav", "ToyKit/SE/FireCast.wav", "ToyKit/SE/Hit.wav"})
        CHECK(std::ranges::find(sounds, sound) != sounds.end());
    const std::string font = "ToyKit/Font/rounded-mplus-1c-bold.ttf";
    CHECK(paths.AssetFiles(StudioPaths::Font, {".ttf"}) == std::vector<std::string>{font});
    CHECK(assets.ResolvePath(font) == standard / "Font/rounded-mplus-1c-bold.ttf");
    CHECK(fs::is_regular_file(assets.ResolvePath(font)));
    CHECK(character::ScanCharacters(game).empty());
    SceneDesc blank;
    blank.sourceJson = "{}";
    blank.sourcePath = (game / "Studio/Scenes/Run/Layout.json").string();
    blank.newLayout = true;
    fs::create_directories(fs::path(blank.sourcePath).parent_path());
    LayoutDraft draft(blank);
    draft.Add(LayoutDraft::Player, "Toby");
    CHECK(SaveSceneLayout(blank, draft.Serialize().dump()));
    auto loaded = LoadSceneDesc(blank.sourcePath);
    CHECK(loaded && loaded->player && loaded->player->type == "Toby");
    CHECK(LayoutDraft(*loaded).Serialize()["player"]["type"] == "Toby");

    for (size_t i = 0; i < std::size(StandardGroups); ++i)
        CopyStandardGroup(game, i);
    CHECK(character::ScanCharacters(game).size() == 2);

    // 空のプロジェクトに標準のプレイヤー、NPC、地形、ゲージを追加する。
    LayoutDraft example(*loaded);
    example.Add(LayoutDraft::NPC, "Master");
    example.Current().Move(Vector3(3,0,0));
    example.grounds.push_back({{"model", "ToyKit/Terrain/Field.glb"}});
    CHECK(SaveSceneLayout(*loaded, example.Serialize().dump()));
    loaded = LoadSceneDesc(blank.sourcePath);
    CHECK(loaded && loaded->grounds.size() == 1 && loaded->npcs.size() == 1);
    fs::create_directories(game / "Studio/HUDs");
    HudEditor editor(game, "Run");
    editor.hud = ParseHudLayout(R"({"version":1,"id":"Run","slots":[
        {"id":"Energy","type":"Gauge","widget":{},"layout":{"size":[200,24]}}]})");
    editor.Save();
    const auto hud = LoadSceneHud(game, "Run");
    SceneDiagnostics check{assets, loaded->sourcePath, "HUDs/Run.json"};
    check.CheckLayout(*loaded);
    check.CheckHud(hud, {});
    check.RequireWidget(hud, "Energy", HudSlotType::Gauge);
    CHECK(check.issues.empty());
    fs::rename(mesh, standard / "Models/Hero/temp.gltf");
    check.CheckLayout(*loaded);
    CHECK(check.issues.size() == 1 && check.issues[0].find("Toby.json [Toby]") != std::string::npos &&
          check.issues[0].find(hero) != std::string::npos);
    fs::rename(standard / "Models/Hero/temp.gltf", mesh);
    CHECK(paths.AssetFiles(StudioPaths::Font, {".ttf"}).size() == 2);
    CHECK(character::ReadCharacterAsset(game, StudioPaths::Character("Toby")).appearance.font == font);
    CHECK(character::ReadCharacterAsset(game, StudioPaths::Character("Toby")).model == hero);
    const auto local = game / "Studio/Art/Models/Hero/hero_f.gltf";
    CHECK(character_designer::ModelPath(game, local) == "Studio/Models/Hero/hero_f.gltf");
    CHECK(paths.Resolve(hero) == mesh && fs::exists(local.parent_path() / "hero_f.bin"));
    CHECK(paths.Meshes(StudioPaths::Terrain).size() == 2);
    std::ofstream(local) << "edited";
    fs::remove(local.parent_path() / "hero_f.bin");
    bool rejected = false;
    try
    {
        for (size_t i = 0; i < std::size(StandardGroups); ++i)
            if (StandardGroups[i].files.front() == "Hero/hero_f.gltf") CopyStandardGroup(game, i);
    }
    catch (const std::runtime_error&) { rejected = true; }
    CHECK(rejected && fs::file_size(local) == 6 && fs::file_size(mesh) > 6);
    CHECK(!fs::exists(local.parent_path() / "hero_f.bin"));

    ObjectData object;
    object.id = "Shared";
    object.model = hero;
    object.sound = "ToyKit/SE/Hit.wav";
    const auto file = game / "Studio/Objects/Shared.json";
    SaveObject(file, object, {});
    CHECK(ReadObject(file).model == hero && ReadObject(file).sound == object.sound);
    fs::remove_all(root);
}

void StudioDirectorySettings()
{
    namespace fs = std::filesystem;
    using namespace toy::kit::character;
    const auto game = fs::temp_directory_path() / ("StudioDirs_" + std::to_string(SDL_GetTicksNS()));
    const auto studio = game / "Studio";
    fs::create_directories(studio);
    const auto file = studio / "Settings.json";
    std::ofstream(file) << R"({"directories":{
        "characters":"Actors","models":"Art/Models","textures":"Art/Images","scenes":"Maps",
        "scenarios":"Story","huds":"UI","particles":"FX","bgm":"Audio/Music","se":"Audio/Effects"
    }})";
    const character_designer::Project project{game};
    const auto& paths = project.Paths();
    std::error_code ec;
    CHECK(paths.EnsureDirectories(ec));
    CHECK(!fs::exists(studio / "Models") && fs::is_directory(studio / "Terrain"));
    CHECK(paths.Directory(StudioPaths::BGM) == studio / "Audio/Music");
    CHECK(paths.Directory(StudioPaths::SE) == studio / "Audio/Effects");
    CHECK(project.Characters() == studio / "Actors");
    CHECK(project.Scenarios() == studio / "Story");
    toy::AssetManager assets;
    project.Mount(assets);
    CHECK(assets.ResolvePath("Studio/Textures/UI/a.png") == studio / "Art/Images/UI/a.png");
    CHECK(assets.ResolvePath("Studio/Particles/Fire.json") == studio / "FX/Fire.json");
    CHECK(assets.ResolvePath("Font/main.ttf") == game / "Assets/Font/main.ttf");

    CharacterData hero;
    hero.id = "Hero";
    hero.model = "Studio/Models/Hero.gltf";
    const auto mesh = studio / "Art/Models/Hero.gltf";
    std::ofstream(mesh) << "mesh";
    CHECK(assets.ResolvePath(hero.model) == mesh);
    CHECK(character_designer::ModelPath(game, mesh) == hero.model);
    CHECK(paths.Meshes(StudioPaths::Models) == std::vector<std::string>{hero.model});
    SaveCharacter(project.Characters(), hero, false);
    CHECK(ScanCharacters(game).at("Hero").path == StudioPaths::Character("Hero"));
    CHECK(scenario_designer::CameraOptions::Scan(game).actors.contains("Hero"));

    std::ofstream(studio / "Story/Talk.json") << R"({"eventID":"Talk","start":"a","nodes":[{"id":"a","text":"Hello"}]})";
    ScenarioCatalog catalog;
    catalog.Load(game);
    CHECK(catalog.Get("Talk").start == "a");
    std::ofstream(studio / "UI/Field.json") << R"({"version":1,"id":"Field","slots":[]})";
    HudEditor editor(game, "Snow");
    editor.Assign("Field");
    CHECK(fs::is_regular_file(studio / "Maps/Snow/HUD.json"));
    CHECK(LoadSceneHud(game, "Snow").id == "Field");

    const auto other = game / "Other";
    fs::create_directories(other / "Studio");
    StudioPaths::MountProject(assets, other);
    CHECK(assets.ResolvePath(hero.model) == other / hero.model);
    for (const char* bad : {"../escape", "/absolute", "bad/../path", "C:/outside", ""})
    {
        std::ofstream(file) << R"({"directories":{"models":")" << bad << R"("}})";
        CHECK(StudioPaths(game).Resolve(hero.model) == game / hero.model);
    }
    fs::remove_all(game);
}

void StudioAssetPaths()
{
    namespace fs = std::filesystem;
    using toy::kit::StudioPaths;
    using namespace toy::kit::character;
    const auto root = fs::temp_directory_path() / ("ToyKitStudio_" + std::to_string(SDL_GetTicksNS()));
    const auto assets = root / "Assets";
    fs::create_directories(assets / "Terrain");
    std::ofstream(assets / "Terrain" / "old.glb") << "legacy";
    CHECK(StudioPaths::ValidId("Rock_2") && ValidId("Rock_2"));
    for (const auto* id : {"", "_Rock", "2Rock", "Rock__2", "Rock/2", "Rock-2"})
        CHECK(!StudioPaths::ValidId(id) && !ValidId(id));
    CHECK(!StudioPaths(assets).Enabled());
    CHECK(StudioPaths(assets).Directory(StudioPaths::Particles) == assets / "Particles");
    CHECK(StudioPaths::Character("Master").generic_string() == "Studio/Characters/Master.json");
    CHECK(StudioPaths::HUD("Field").generic_string() == "Studio/HUDs/Field.json");
    CHECK(StudioPaths::Scene("Town").generic_string() == "Studio/Scenes/Town");
    CHECK(StudioPaths::Texture("UI/frame.png") == "Studio/Textures/UI/frame.png");
    CHECK(StudioPaths::Model("Hero/model.glb") == "Studio/Models/Hero/model.glb");
    CHECK(StudioPaths::SEPath("Hit.wav") == "Studio/SE/Hit.wav");
    CHECK(SceneDirectory("Town", assets.string()) == "Scenes/Town/");
    CHECK(!fs::exists(assets / "Studio"));

    fs::create_directory(assets / "Studio");
    CHECK(!character_designer::Project{root}.Paths().Enabled());
    fs::remove(assets / "Studio");
    const auto& project = root;
    fs::create_directory(project / "Studio");
    const StudioPaths paths(project);
    std::error_code ec;
    CHECK(paths.Enabled() && paths.EnsureDirectories(ec));
    for (const auto* folder : {"Characters","Scenes","Terrain","Objects","Particles","Textures","Models","SE","BGM","HUDs","Scenarios"})
        CHECK(fs::is_directory(project / "Studio" / folder));
    CHECK(SceneDirectory("Town", project.string()) == "Studio/Scenes/Town/");
    CHECK(SceneDirectory("../bad", project.string()).empty());
    CHECK(paths.Meshes(StudioPaths::Terrain).empty());
    fs::create_directory(paths.Directory(StudioPaths::Terrain) / "Maps");
    std::ofstream(paths.Directory(StudioPaths::Terrain) / "Maps" / "town.GLB") << "mesh";
    std::ofstream(paths.Directory(StudioPaths::Terrain) / "Maps" / "town.bin") << "data";
    CHECK(paths.Meshes(StudioPaths::Terrain) == std::vector<std::string>{"Studio/Terrain/Maps/town.GLB"});

    CharacterData hero;
    hero.id = "Hero";
    hero.model = "Studio/Models/Hero.gltf";
    std::ofstream(project / hero.model) << "model";
    SaveCharacter(paths.Directory(StudioPaths::Characters) / "Party", hero, false);
    CHECK(paths.EnsureDirectories(ec));
    const auto entries = ScanCharacters(project);
    CHECK(entries.size() == 1);
    CHECK(character_designer::ModelPath(project, project / hero.model) == hero.model);
    CHECK(entries.at("Hero").path.generic_string() == "Studio/Characters/Party/Hero.json");
    CHECK(character_designer::ListCharacters(character_designer::Project{root}.Characters()).size() == 1);

    struct Town : IScene { const char* GetSceneID() const override { return "Town"; } };
    toy::Application app;
    StudioPaths::MountProject(*app.GetAssetManager(), project);
    CHECK(app.GetAssetManager()->ResolvePath("Font/a.ttf") == assets / "Font/a.ttf");
    CHECK(app.GetAssetManager()->ResolvePath(hero.model) == project / hero.model);
    auto saveRole = [&](const char* id, CharacterRole role) {
        auto c = hero;
        c.id = id;
        c.role = role;
        c.behavior.standard.routine = Routine::Idle;
        c.behavior.standard.trigger = CombatTrigger::OnSight;
        SaveCharacter(paths.Directory(StudioPaths::Characters), c, false);
    };
    saveRole("Guide", CharacterRole::NPC);
    saveRole("Ally", CharacterRole::Companion);
    saveRole("Scout", CharacterRole::Enemy);
    saveRole("Player", CharacterRole::Player);
    Town town;
    town.Init({&app});
    CHECK(town.GetSceneDesc() && town.GetSceneDesc()->newLayout);
    CHECK(town.NPCs().contains("Guide") && town.Enemies().contains("Scout"));
    CHECK(town.Companions().contains("Ally") && !town.NPCs().contains("Ally"));
    CHECK(town.CharacterNames().size() == 3);
    CHECK(town.Players().size() == 1 && town.Players().contains("Player"));
    CHECK(!town.Players().contains("Guide"));
    auto peaceful = hero;
    peaceful.id = "Peaceful";
    peaceful.role = CharacterRole::Player;
    peaceful.hasCombat = false;
    SaveCharacter(paths.Directory(StudioPaths::Characters), peaceful, false);
    town.RefreshCharacters();
    CHECK(town.Players().contains("Peaceful") && !town.PlayerIssue("Peaceful"));
    struct Battle : Town {
        void SpawnCharacters() override
        {
            CHECK(!SpawnLayoutPlayer("Peaceful", {.requiresCombat = true}));
        }
    } battle;
    battle.Init({&app});
    CHECK(battle.PlayerIssue("Peaceful") && !battle.PlayerIssue("Player"));
    CHECK(battle.PlayerIssue("Guide"));
    const auto issues = battle.CheckScene();
    CHECK(std::any_of(issues.begin(), issues.end(), [](const auto& issue) {
        return issue.find("Peaceful") != std::string::npos && issue.find("requires combat") != std::string::npos;
    }));
    const std::string validPlayer = R"({"player":{"position":[0,0,0],"type":"Player"}})";
    const auto validIssues = battle.CheckScene(&validPlayer);
    CHECK(std::none_of(validIssues.begin(), validIssues.end(), [](const auto& issue) {
        return issue.find("requires combat") != std::string::npos;
    }));
    battle.Unload();
    struct CustomTown : IScene {
        int calls = 0;
        void DefineWorld() override
        {
            RegisterNPC("Guide", [this](const ScenePlacement&) { ++calls; });
        }
    } custom;
    custom.Init({&app});
    fs::remove(paths.Directory(StudioPaths::Characters) / "Scout.json");
    custom.RefreshCharacters();
    CHECK(!custom.Enemies().contains("Scout"));
    CHECK(!custom.CharacterNames().contains("Guide"));
    custom.NPCs().at("Guide")(ScenePlacement{});
    CHECK(custom.calls == 1);
    custom.Unload();
    town.RefreshCharacters();
    CHECK(!town.Enemies().contains("Scout"));
    CHECK(SaveSceneLayout(*town.GetSceneDesc(), "{}"));
    CHECK(fs::is_regular_file(project / "Studio/Scenes/Town/Layout.json"));
    toy::kit::ParticleDefinition fx;
    fx.id = "Fire";
    fx.texture = "Studio/Textures/Fire.png";
    fx.desc.mode = toy::ParticleMode::Smoke;
    fx.desc.tint = Vector3(1,.5f,.25f);
    fx.desc.opacity = .7f;
    const auto file = paths.Directory(StudioPaths::Particles) / "Fire.json";
    SaveParticle(file,fx,{});
    const auto initial = ParticleJson(fx);
    CHECK(ParticleJson(toy::kit::LoadParticle(app,"Fire")) == initial);
    fx.desc.size = 3;
    SaveParticle(file,fx,initial);
    CHECK(fs::exists(file.string()+".bak01"));
    auto invalid = [&](const std::string& before) {
        try { SaveParticle(file,fx,before); }
        catch (const std::exception&) { return true; }
        return false;
    };
    CHECK(invalid(initial));
    auto savedFx = ParticleJson(fx);
    fx.desc.maxParticles = 0;
    CHECK(invalid(savedFx));
    fx.desc.maxParticles = 20;
    fx.texture = "Studio/Textures/../../escape.png";
    CHECK(invalid(savedFx));
    town.RefreshStudioObjects();
    CHECK(town.Particles().contains("Fire"));
    LayoutDraft placement(*town.GetSceneDesc());
    placement.Add(LayoutDraft::Companion,"Ally");
    CHECK(placement.Serialize().at("companions")[0].at("type") == "Ally");
    placement.Add(LayoutDraft::Particle,"Fire");
    placement.Current().Move(Vector3(1,2,3));
    placement.Duplicate();
    CHECK(placement.Serialize().at("particles").size() == 2);
    placement.Delete();
    CHECK(placement.Serialize().at("particles")[0].at("type") == "Fire");
    const auto layoutFile = project / "Studio/Scenes/Town/Layout.json";
    const auto layout = LoadSceneDesc(layoutFile.string());
    CHECK(layout && SaveSceneLayout(*layout, placement.Serialize().dump()));
    const auto roundTrip = LoadSceneDesc(layoutFile.string());
    CHECK(roundTrip && roundTrip->particles.size() == 1 && roundTrip->particles[0].position == Vector3(1,2,3));
    CHECK(LayoutDraft(*roundTrip).Serialize() == placement.Serialize());
    const auto rock = project / "Studio/Objects/Rock.glb";
    std::ofstream(rock) << "mesh";
    town.RefreshStudioObjects();
    CHECK(town.StaticObjects().contains("Studio/Objects/Rock.glb"));
    const auto definition = project / "Studio/Objects/Props/Rock.json";
    ObjectData prop;
    prop.id = "Rock";
    prop.model = "Studio/Objects/Rock.glb";
    prop.scale = 2;
    prop.wall = true;
    prop.gravity = true;
    prop.boxScale = Vector3(2, 1, 1);
    prop.sound = "Studio/SE/Rock.wav";
    prop.particles.push_back({"Fire",Vector3(0,-1,0),2});
    SaveObject(definition, prop, {});
    const auto objectJson = nlohmann::json::parse(ObjectJson(prop));
    CHECK(objectJson.at("format") == "ToyKit.Object.1" && !objectJson.contains("smoke"));
    CHECK(ObjectJson(ReadObject(definition)) == ObjectJson(prop));
    CHECK(prop.Bounds({Vector3(1, 0, 0), Vector3(3, 2, 2)}).min == Vector3(0, 0, 0));
    town.RefreshStudioObjects();
    CHECK(town.StaticObjects().contains("Object/Rock"));
    const auto original = ObjectJson(prop);
    prop.scale = 3;
    SaveObject(definition, prop, original);
    CHECK(fs::exists(definition.string() + ".bak01"));
    auto rejected = [&](const std::string& previous) {
        try { SaveObject(definition, prop, previous); }
        catch (const std::exception&) { return true; }
        return false;
    };
    CHECK(rejected({}) && rejected(original));
    const auto saved = ObjectJson(prop);
    prop.model = "Studio/Objects/../../outside.glb";
    CHECK(rejected(saved));
    CHECK(ObjectJson(ReadObject(definition)) == saved);
    fs::remove(definition);
    fs::remove(rock);
    town.RefreshStudioObjects();
    CHECK(town.StaticObjects().empty());
    town.Unload();
    fs::remove_all(root);
}

void SceneCharacterLifecycle()
{
    namespace fs = std::filesystem;
    const auto root = fs::temp_directory_path() / ("SceneCharacters_" + std::to_string(SDL_GetTicksNS()));
    const auto dir = root / "Studio/Scenes/Town";
    fs::create_directories(dir);
    std::ofstream(dir / "Layout.json") << R"({
        "npcs":[{"type":"Guide","position":[-3,0,0]}, {"type":"Guide","position":[3,0,0]},
                {"type":"Ally","position":[4,0,0]}],
        "companions":[{"type":"Ally","position":[5,0,0]}]
    })";

    struct Counter : IBehavior
    {
        int updates = 0;
        void OnUpdate(Prefab&, float) override { ++updates; }
    };
    struct Town : IScene
    {
        std::unique_ptr<Body> player;
        TargetHandle guide;
        int spawned = 0;
        int visits = 0;
        bool ready = false;
        using IScene::CurrentInteraction;
        using IScene::ProcessPlayerInput;
        Counter* counter = nullptr;
        std::vector<float> allies;
        const char* GetSceneID() const override { return "Town"; }
        void DefineWorld() override
        {
            RegisterNPC("Guide", [this](toy::Application* app, const Vector3&, Prefab* target) {
                CHECK(target && target == player.get());
                auto behavior = std::make_unique<Counter>();
                counter = behavior.get();
                auto agent = std::make_unique<Agent<Body>>(app, std::move(behavior));
                guide = agent->GetBody().GetTargetHandle();
                return agent;
            });
            RegisterCompanion("Ally", [this](const ScenePlacement& item) { allies.push_back(item.position.x); });
            RegisterNPCInteraction("Guide", {
                .radius = 1.f, .prompt = "Visit",
                .available = [this] { return ready; },
                .onInteract = [this] { ++visits; }
            });
        }
        void SpawnCharacters() override
        {
            player = std::make_unique<Body>(*GetApp());
            SetCharacterPlayer(*player);
            OnNPCSpawned("Guide", [this](Prefab& body) {
                CHECK(&body == guide.Resolve() && std::abs(body.GetPosition().x) == 3);
                ++spawned;
            });
        }
        void UnloadScene() override
        {
            CHECK(!guide.Resolve());
            player.reset();
        }
    };
    toy::Application app;
    app.GetAssetManager()->Mount(root.string());
    Town scene;
    scene.Init({&app});
    CHECK(scene.guide.Resolve() && scene.guide.Resolve()->GetPosition().x == 3);
    CHECK(scene.allies == std::vector<float>({5}));
    const auto original = scene.guide;
    scene.Tick(0.1f);
    scene.RefreshCharacters();
    scene.Tick(0.1f);
    CHECK(original.Resolve() && original.Resolve() == scene.guide.Resolve());
    CHECK(scene.counter->updates == 2 && scene.spawned == 2);
    CHECK(!scene.CurrentInteraction());
    scene.player->SetPosition(Vector3(-3,0,0));
    scene.ProcessPlayerInput({}, true);
    CHECK(scene.visits == 0 && !scene.CurrentInteraction());
    scene.ready = true;
    CHECK(scene.CurrentInteraction() && scene.CurrentInteraction()->prompt == "Visit");
    scene.ProcessPlayerInput({}, true);
    scene.player->SetPosition(Vector3(3,0,0));
    scene.ProcessPlayerInput({}, true);
    CHECK(scene.visits == 2);
    scene.guide.Resolve()->Despawn();
    CHECK(!scene.CurrentInteraction());
    scene.Unload();
    CHECK(!original.Resolve());
    fs::remove_all(root);
}

void LayoutTopSurface()
{
    namespace fs = std::filesystem;
    const auto assets = fs::temp_directory_path() / ("ToyKitTop_" + std::to_string(SDL_GetTicksNS()));
    const auto dir = assets / "Studio/Scenes/Top";
    fs::create_directories(dir);
    std::ofstream(dir / "Layout.json") << R"({
        "playArea":{"min":[-16,-9],"max":[16,9]},
        "markers":[{"id":"Eye","position":[0,5,1]}, {"id":"Target","position":[1,2,3]}],
        "player":{"position":[1,-10,1],"onTop":true},
        "staticObjects":[
            {"type":"Box","position":[1,-30,1],"onTop":true},
            {"type":"Box","position":[1,4,1]},
            {"type":"Wall","position":[1,20,1]}
        ],
        "npcs":[{"type":"Guide","position":[1,12,1]},
                {"type":"Guide","position":[40,9,40],"onTop":true},
                {"type":"Guide","position":[4,-3,1],"onTop":true}],
        "spawners":[{"type":"Scout","respawnDelaySec":1,"points":[{"position":[1,0,1],"onTop":true}]}]
    })";
    struct Scene : IScene
    {
        const char* GetSceneID() const override { return "Top"; }
        using IScene::UseFixedCamera;
        void DefineWorld() override
        {
            auto box = [this](const ScenePlacement& item) {
                auto* actor = CreateActor<toy::Actor>();
                actor->SetPosition(item.position);
                auto* c = actor->CreateComponent<toy::ColliderComponent>();
                c->GetBoundingVolume()->ComputeBoundingVolume(Vector3(-1,-1,-1), Vector3(1,1,1));
                c->SetFlags(item.type == "Box" ? toy::C_GROUND : toy::C_WALL);
                c->SetEnabled(true);
                BindPreview(item.position, actor);
            };
            RegisterStaticObject("Box", box);
            RegisterStaticObject("Wall", box);
            RegisterNPC("Guide", [](const ScenePlacement&) {});
            RegisterEnemy("Scout", [](const SpawnerDesc& d) { CHECK(d.points.front().onTop == true); });
        }
    };
    toy::Application app;
    app.GetAssetManager()->Mount(assets.string());
    app.GetPhysWorld()->SetGroundPolygons({toy::Polygon{Vector3(0,2,0),Vector3(0,2,10),Vector3(10,2,0)}});
    Scene scene;
    scene.Init({&app});
    auto* layout = scene.GetSceneDesc();
    CHECK(layout && layout->staticObjects[0].position.y == 6);
    CHECK(layout->player->position.y == 7);
    CHECK(scene.GetPlayArea() && scene.GetPlayArea()->min == Vector3(-16,0,-9));
    CHECK(scene.GetPlayArea()->max == Vector3(16,0,9));
    CHECK(scene.TerrainPoint(1,1,1) == Vector3(1,3,1));
    auto missing = Vector3(40,8,40);
    CHECK(!scene.SnapToTerrain(missing) && missing.y == 8);
    CHECK(scene.TerrainPoint(40,40,1).y == 1);
    CHECK(scene.UseFixedCamera("Eye", "Target"));
    auto* camera = app.GetCameraManager()->GetActiveCamera();
    CHECK(camera && camera->GetCameraPosition() == Vector3(0,5,1));
    CHECK(!scene.UseFixedCamera("Eye", "Eye") && !scene.UseFixedCamera("Missing", "Target"));
    CHECK(scene.UseFixedCamera(Vector3(1,2,3), Vector3::Zero));
    CHECK(app.GetCameraManager()->GetActiveCamera() == camera && camera->GetCameraTarget() == Vector3::Zero);
    LayoutDraft areaDraft(*layout);
    areaDraft.playArea->min.x = 16;
    CHECK(!SaveSceneLayout(*layout, areaDraft.Serialize().dump()));
    areaDraft.playArea.reset();
    CHECK(!areaDraft.Serialize().contains("playArea"));
    CHECK(layout->npcs[0].position.y == 12 && layout->npcs[1].position.y == 9 && layout->npcs[2].position.y == 2);
    auto p = layout->staticObjects[0].position;
    CHECK(scene.SnapToTop(p, &layout->staticObjects[0].position) && p.y == 6);
    auto saved = LayoutDraft(*layout).Serialize();
    CHECK(saved["player"]["position"][1] == -10 && saved["player"]["onTop"] == true);
    CHECK(saved["staticObjects"][0]["position"][1] == -30);
    scene.Unload();
    fs::remove_all(assets);
}

void DistantTerrain()
{
    toy::PhysWorld world;
    const auto patch = [](float origin, float y) {
        return toy::Polygon{Vector3(origin, y, origin), Vector3(origin, y, origin + 10),
                            Vector3(origin + 10, y, origin)};
    };
    world.SetGroundPolygons({patch(0, 1), patch(1000000, 2)});
    toy::GroundHit hit;
    CHECK(world.GetGroundHitAt(Vector3(1, 10, 1), hit) && hit.y == 1);
    CHECK(!world.GetGroundHitAt(Vector3(500000, 10, 500000), hit));
    CHECK(world.GetGroundHitAt(Vector3(1000001, 10, 1000001), hit) && hit.y == 2);
}

void SceneSettingsPaths()
{
    namespace fs = std::filesystem;
    CHECK(SceneDirectory("Snow_2") == "Scenes/Snow_2/");
    CHECK(SceneDirectory("").empty());
    CHECK(SceneDirectory("../Field").empty());
    CHECK(SceneDirectory("A/B").empty());

    struct Stage final : IScene
    {
        const char* GetSceneID() const override { return "Stage"; }
        int phase = 0;
        void DefineWorld() override
        {
            CHECK(!GetSceneDesc());
            CHECK(!Markers().Find("Eye") && Markers().Group("Town").empty());
            CHECK(Markers().Routes("Spikes").empty());
            RegisterStaticObject("Tree", [this](const ScenePlacement&) { CHECK(phase++ == 0); });
        }
        mutable int checks = 0;
        void ValidateLayout(const SceneDesc&, SceneDiagnostics&) const override { ++checks; }
        void OnLayoutLoaded() override
        {
            CHECK(checks == 1);
            CHECK(GetSceneDesc());
            CHECK(phase == (GetSceneDesc()->newLayout ? 0 : 1));
            phase = 2;
        }
        void SpawnCharacters() override { CHECK(phase++ == 2); }
        void Restart() { RequestChange(std::make_unique<Stage>()); }
    };
    const auto root = fs::temp_directory_path() / ("ToyKitSceneTest_" + std::to_string(SDL_GetTicksNS()));
    CHECK(fs::create_directory(root));
    toy::Application app;
    app.GetAssetManager()->Mount(root.string());
    const auto path = root / "Scenes" / "Stage" / "Layout.json";
    Stage first;
    first.Init({&app});
    const auto* draft = first.GetSceneDesc();
    CHECK(draft && draft->newLayout && !fs::exists(path));
    CHECK(first.phase == 3);
    first.ReloadHud();
    CHECK(first.checks == 1 && !first.LayoutBlocked());
    CHECK(!first.FindMarker("Eye"));
    LayoutDraft markers(*draft);
    CHECK(!markers.Serialize().contains("markers"));
    markers.Add(LayoutDraft::Marker, {});
    markers.Current().Move(Vector3(1, 4.5f, -3));
    markers.Current().data["id"] = "Eye";
    markers.Current().data["yaw"] = 90;
    markers.Duplicate();
    CHECK(markers.Current().data.at("id") != "Eye");
    markers.Current().data["id"] = "Eye";
    CHECK(!SaveSceneLayout(*draft, markers.Serialize().dump()));
    markers.Current().data["id"] = "  ";
    CHECK(!SaveSceneLayout(*draft, markers.Serialize().dump()));
    markers.Delete();
    auto json = markers.Serialize();
    CHECK(json.at("markers").size() == 1);
    auto& points = json["markers"];
    points[0]["group"] = "Spikes";
    points[0]["route"] = {{"to", "StartPoint"}, {"period", 4.5}, {"phase", 90}};
    CHECK(!SaveSceneLayout(*draft, json.dump())); // missing destination
    const auto invalidDraft = json.dump();
    first.Hud().Bind("Life", HudSlotType::Gauge, {}, [](const auto&, const auto&) {});
    auto hudDraft = ParseHudLayout(R"({"version":1,"id":"Stage","slots":[
        {"id":"Life","type":"Text","layout":{"size":[100,20]}}]})");
    const auto issues = first.CheckScene(&invalidDraft, &hudDraft);
    CHECK(issues.size() == 2);
    CHECK(issues[0].find("Layout.json") != std::string::npos && issues[0].find("Eye") != std::string::npos);
    CHECK(issues[1].find("Stage.json [Life] expected Gauge, got Text") != std::string::npos);
    CHECK(first.CheckScene().empty() && !fs::exists(path));
    points.push_back({{"id", "StartPoint"}, {"position", {0,0,0}}});
    auto invalidRoute = json;
    auto& route = invalidRoute["markers"][0]["route"];
    route["to"] = "Eye";
    CHECK(!SaveSceneLayout(*draft, invalidRoute.dump()));
    route["to"] = "StartPoint";
    route["period"] = 0;
    CHECK(!SaveSceneLayout(*draft, invalidRoute.dump()));
    route["period"] = 4;
    route["phase"] = true;
    CHECK(!SaveSceneLayout(*draft, invalidRoute.dump()));
    json["npcs"] = {{{"type", "Guide"}, {"position", {0,0,0}}, {"patrolGroup", "Town"}, {"patrolSpeed", 3}}};
    points.push_back({{"id", "Gate"}, {"group", "Town"}, {"position", {3,0,1}}, {"wait", .5}});
    CHECK(!SaveSceneLayout(*draft, json.dump()));
    points.push_back({{"id", "House"}, {"group", "Town"}, {"position", {1,0,1}}});
    json["player"] = {{"position", {1,2,3}}};
    json["staticObjects"] = {{{"type", "Tree"}, {"position", {0,0,0}}}};
    CHECK(SaveSceneLayout(*draft, json.dump()));
    CHECK(!SaveSceneLayout(*draft, "{}"));
    std::unique_ptr<IScene> next;
    first.SetRequestChange([&](std::unique_ptr<IScene> scene) { next = std::move(scene); });
    first.Restart();
    CHECK(next && next->CanEditorReload());
    auto again = next->CreateEditorReload();
    CHECK(again && again->CanEditorReload());
    CHECK(dynamic_cast<Stage*>(again->CreateEditorReload().get()));
    first.Unload();

    Stage second;
    second.Init({&app});
    const auto* loaded = second.GetSceneDesc();
    CHECK(loaded && !loaded->newLayout && loaded->player);
    CHECK(second.phase == 3);
    const auto* eye = second.FindMarker("Eye");
    CHECK(eye && eye->position == Vector3(1, 4.5f, -3) && eye->yaw == 90);
    CHECK(eye->group == "Spikes" && eye->route && eye->route->to == "StartPoint");
    CHECK(eye->route->period == 4.5f && eye->route->phase == 90);
    const auto* start = second.FindMarker("StartPoint");
    CHECK(start && start->group.empty() && !start->route);
    const auto markerView = second.Markers();
    CHECK(markerView.Find("Eye") == eye && markerView.Destination(*eye) == start);
    CHECK(!markerView.Destination(*start) && markerView.Group("").empty());
    CHECK(markerView.Group("town").empty() && markerView.Routes("Town").empty());
    const auto routes = markerView.Routes("Spikes");
    CHECK(routes.size() == 1 && routes.front().start == eye->position && routes.front().end == start->position);
    CHECK(routes.front().period == 4.5f && routes.front().phase == 90.f);
    std::vector<std::string> order;
    for (const auto& marker : second.Markers().Group("Town")) order.push_back(marker.id);
    CHECK(order == std::vector<std::string>({"Gate", "House"}));
    SceneDesc edited;
    edited.markers = {*eye, *start};
    edited.markers.front().route->to = "Missing";
    CHECK(edited.Markers().Routes("Spikes").empty());
    edited.markers.front().route->to = "Eye";
    CHECK(!edited.Markers().Destination(edited.markers.front()));
    CHECK(loaded->npcs.size() == 1 && loaded->npcs[0].patrolGroup == "Town" && loaded->npcs[0].patrolSpeed == 3);
    CHECK(second.FindMarker("Gate")->wait == .5f);
    CHECK(!second.FindMarker("Missing"));
    LayoutDraft reloaded(*loaded);
    CHECK(reloaded.Serialize() == json);
    const auto patrols = reloaded.PatrolGroups(LayoutDraft::PatrolFilter::Assigned);
    CHECK(patrols.size() == 1 && patrols.at("Town") == std::vector<Vector3>({Vector3(3,0,1), Vector3(1,0,1)}));
    for (auto& group : reloaded.groups)
    {
        if (group.kind != LayoutDraft::Marker) continue;
        group.rows.back().Move(Vector3(7,0,1));
        CHECK(reloaded.PatrolGroups().at("Town").back() == Vector3(7,0,1));
        group.rows.back().data["group"] = "Spikes";
        CHECK(reloaded.PatrolGroups().contains("Spikes"));
        CHECK(reloaded.PatrolGroups(LayoutDraft::PatrolFilter::Assigned).empty());
    }
    CHECK(second.FindMarker("House")->position == Vector3(1,0,1));
    CHECK(!SaveSceneLayout(*loaded, R"({"markers":[{"id":"A","position":[0,1]}]})"));
    CHECK(!SaveSceneLayout(*loaded, R"({"markers":[{"id":"A","position":[0,1,2],"yaw":true}]})"));
    CHECK(!SaveSceneLayout(*loaded, R"({"ground":{"model":"Terrain/A.glb"}})"));
    CHECK(!SaveSceneLayout(*loaded, R"({"npcs":[{"type":"Guide","position":[0,0,0],"repeat":{"count":2,"offset":[1,0,0]}}]})"));
    CHECK(!SaveSceneLayout(*loaded, R"({"spawners":[{"type":"Scout","points":[{"position":[0,0,0]}]}]})"));
    CHECK(loaded->player->position == Vector3(1, 2, 3) && loaded->player->type.empty());
    CHECK(!SaveSceneLayout(*loaded, R"({"player":{"type":"../Hero","position":[1,2,3]}})"));
    CHECK(!SaveSceneLayout(*loaded, R"({"player":{"type":"","position":[1,2,3]}})"));
    CHECK(loaded->grounds.empty());
    CHECK(!SaveSceneLayout(*loaded, R"({"ground":[{"model":"../bad.glb"}]})"));
    CHECK(!SaveSceneLayout(*loaded, R"({"ground":[{"model":"x.glb","scale":[1,0,1]}]})"));
    CHECK(!SaveSceneLayout(*loaded, R"({"ground":[{"model":"x.glb","playArea":"Unknown"}]})"));
    CHECK(SaveSceneLayout(*loaded, R"({"ground":[{"model":"Terrain/A.glb","tag":"keep"}]})"));
    const auto single = LoadSceneDesc(path.string());
    CHECK(single && single->grounds.size() == 1);
    const auto& ground = single->grounds.front();
    CHECK(ground.collision && ground.autoPlayArea && ground.axisScale == Vector3(1, 1, 1));
    LayoutDraft edit(*single);
    edit.grounds.push_back({{"model", "Terrain/B.glb"}, {"position", {1, 2, 3}},
                            {"rotation", {0, 90, 0}}, {"scale", {2, 3, 4}},
                            {"collision", false}, {"playArea", "None"}});
    CHECK(SaveSceneLayout(*single, edit.Serialize().dump()));
    const auto multiple = LoadSceneDesc(path.string());
    CHECK(multiple && multiple->grounds.size() == 2);
    const auto& extra = multiple->grounds.back();
    CHECK(!extra.collision && !extra.autoPlayArea);
    CHECK(extra.position == Vector3(1, 2, 3) && extra.axisScale == Vector3(2, 3, 4));
    CHECK(std::abs(extra.rotation.y - 0.707107f) < 0.0001f);
    LayoutDraft restored(*multiple);
    restored.grounds.pop_back();
    CHECK(restored.Serialize().at("ground").at(0).at("tag") == "keep");
    restored.grounds.clear();
    CHECK(!restored.Serialize().contains("ground"));
    CHECK(fs::exists(path.string() + ".bak01"));
    second.Unload();
    fs::remove_all(root);
}
} // namespace

void RunStudioTests()
{
    {
        LayoutDraft draft(SceneDesc{.sourceJson = "{}"});
        draft.Add(LayoutDraft::Marker, {});
        draft.Current().Move(Vector3(80, 25, 30));
        LayoutOverview camera;
        const PlayArea area{Vector3(-16,0,-9), Vector3(16,0,9)};
        for (float shift : {0.f, .4f, -.4f})
        {
            camera.Fit(draft, area, 1.6f, 1 - std::abs(shift));
            const auto vp = camera.View(1.6f, shift) * camera.Projection(1.6f);
            for (auto p : {area.min, area.max, draft.Current().Position()})
            {
                const auto q = Vector3::TransformWithPerspDiv(p, vp, 1);
                CHECK(std::abs(q.x + shift) < 1 - std::abs(shift));
                CHECK(std::abs(q.y) < 1 && q.z > 0 && q.z < 1);
            }
        }
    }
    SceneChecks();
    Scenarios();
    ScenarioEvents();
    ScenarioCameraEditing();
    ScenarioEditing();
    NewScenarioAndPreview();
    HudLayouts();
    HudWidgets();
    StudioHudWidgets();
    HudHierarchy();
    HudAssignmentTests();
    HudEditing();
    HudImages();
    EnvironmentPresets();
    EnvironmentSkies();
    AssetMounts();
    StudioProjectInitialization();
    StudioConfigSaving();
    StandardAssets();
    StudioDirectorySettings();
    StudioAssetPaths();
    SceneCharacterLifecycle();
    LayoutTopSurface();
    DistantTerrain();
    SceneSettingsPaths();
}
} // namespace tests
