#include "TestSupport.h"
#include "../tools/ScenarioDesigner/Document.h"
#include "KitScenario/ScenarioPlayer.h"
#include "../ToyKit/src/KitCore/EnvironmentJson.h"
#include "TestBody.h"
#include "Asset/StudioPaths.h"
#include "KitCharacter/CharacterCatalog.h"
#include "../tools/CharacterDesigner/Project.h"
#include <fstream>
#include "KitCore/IScene.h"
#include "KitCore/GameFlow.h"
#include "KitObject/ObjectData.h"
#include "../ToyKit/src/KitEditor/LayoutDraft.h"
#include <filesystem>
#include "KitCharacter/CharacterFile.h"
#include "Utils/JsonHelper.h"
#include "KitCharacter/CharacterFactory.h"

namespace tests {
namespace {
using namespace toy::kit;

void Scenarios()
{
    const auto dir = std::filesystem::path(__FILE__).parent_path().parent_path()
        / "Game/OniTaiji/Assets/Studio/Scenarios";
    ScenarioCatalog catalog;
    catalog.Load(dir.parent_path().parent_path());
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

    const auto& story = catalog.Get("Story");
    const auto& narration = story.lines.at(story.start);
    CHECK(narration.Message() == narration.text);
    CHECK(narration.routes.at(0).signal == "GoField");
    CHECK(narration.routes.at(1).next == story.start);

    for (auto nodes : {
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

void ScenarioEditing()
{
    namespace fs = std::filesystem;
    using namespace scenario_designer;
    const auto dir = fs::temp_directory_path() / ("ScenarioEdit_" + std::to_string(SDL_GetTicksNS()));
    fs::create_directories(dir / "Field");
    const auto file = dir / "Field/renamed.json";
    const auto source = fs::path(__FILE__).parent_path().parent_path() /
        "Game/OniTaiji/Assets/Studio/Scenarios/MasterTalk.json";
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
        "Game/OniTaiji/Assets/Studio/Scenarios/MasterTalk.json");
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

void StudioAssetPaths()
{
    namespace fs = std::filesystem;
    using toy::StudioPaths;
    using namespace toy::kit::character;
    const auto root = fs::temp_directory_path() / ("ToyKitStudio_" + std::to_string(SDL_GetTicksNS()));
    const auto assets = root / "Assets";
    fs::create_directories(assets / "Terrain");
    std::ofstream(assets / "Terrain" / "old.glb") << "legacy";
    CHECK(StudioPaths::ValidId("Rock_2") && ValidId("Rock_2"));
    for (const auto* id : {"", "_Rock", "2Rock", "Rock__2", "Rock/2", "Rock-2"})
        CHECK(!StudioPaths::ValidId(id) && !ValidId(id));
    CHECK(!StudioPaths(assets).Enabled());
    CHECK(SceneDirectory("Town", assets.string()) == "Scenes/Town/");
    CHECK(!fs::exists(assets / "Studio"));

    fs::create_directory(assets / "Studio");
    const StudioPaths paths(assets);
    std::error_code ec;
    CHECK(paths.Enabled() && paths.EnsureDirectories(ec));
    for (const auto* folder : {"Characters","Scenes","Terrain","Objects","Particles","Textures","Models","SE","BGM"})
        CHECK(fs::is_directory(assets / "Studio" / folder));
    CHECK(SceneDirectory("Town", assets.string()) == "Studio/Scenes/Town/");
    CHECK(SceneDirectory("../bad", assets.string()).empty());
    CHECK(paths.Meshes(StudioPaths::Terrain).empty());
    fs::create_directory(paths.Directory(StudioPaths::Terrain) / "Maps");
    std::ofstream(paths.Directory(StudioPaths::Terrain) / "Maps" / "town.GLB") << "mesh";
    std::ofstream(paths.Directory(StudioPaths::Terrain) / "Maps" / "town.bin") << "data";
    CHECK(paths.Meshes(StudioPaths::Terrain) == std::vector<std::string>{"Studio/Terrain/Maps/town.GLB"});

    CharacterData hero;
    hero.id = "Hero";
    hero.model = "Studio/Models/Hero.gltf";
    std::ofstream(assets / hero.model) << "model";
    SaveCharacter(paths.Directory(StudioPaths::Characters) / "Party", hero, false);
    CHECK(paths.EnsureDirectories(ec));
    const auto entries = ScanCharacters(assets);
    CHECK(entries.size() == 1);
    CHECK(entries.at("Hero").path.generic_string() == "Studio/Characters/Party/Hero.json");
    CHECK(character_designer::ListCharacters(character_designer::Project{root}.Characters()).size() == 1);

    struct Town : IScene { const char* GetSceneID() const override { return "Town"; } };
    toy::Application app;
    app.GetAssetManager()->SetAssetsPath(assets.string());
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
    CHECK(fs::is_regular_file(assets / "Studio/Scenes/Town/Layout.json"));
    toy::ParticleDefinition fx;
    fx.id = "Fire";
    fx.texture = "Studio/Textures/Fire.png";
    fx.desc.mode = toy::ParticleMode::Smoke;
    fx.desc.tint = Vector3(1,.5f,.25f);
    fx.desc.opacity = .7f;
    const auto file = paths.Directory(StudioPaths::Particles) / "Fire.json";
    SaveParticle(file,fx,{});
    const auto initial = ParticleJson(fx);
    CHECK(ParticleJson(toy::LoadParticle(app,"Fire")) == initial);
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
    const auto layoutFile = assets / "Studio/Scenes/Town/Layout.json";
    const auto layout = LoadSceneDesc(layoutFile.string());
    CHECK(layout && SaveSceneLayout(*layout, placement.Serialize().dump()));
    const auto roundTrip = LoadSceneDesc(layoutFile.string());
    CHECK(roundTrip && roundTrip->particles.size() == 1 && roundTrip->particles[0].position == Vector3(1,2,3));
    CHECK(LayoutDraft(*roundTrip).Serialize() == placement.Serialize());
    const auto rock = assets / "Studio/Objects/Rock.glb";
    std::ofstream(rock) << "mesh";
    town.RefreshStudioObjects();
    CHECK(town.StaticObjects().contains("Studio/Objects/Rock.glb"));
    const auto definition = assets / "Studio/Objects/Props/Rock.json";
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
        "npcs":[{"type":"Guide","position":[3,0,0]}, {"type":"Ally","position":[4,0,0]}],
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
        }
        void SpawnCharacters() override
        {
            player = std::make_unique<Body>(*GetApp());
            SetCharacterPlayer(*player);
        }
        void UnloadScene() override
        {
            CHECK(!guide.Resolve());
            player.reset();
        }
    };
    toy::Application app;
    app.GetAssetManager()->SetAssetsPath(root.string());
    Town scene;
    scene.Init({&app});
    CHECK(scene.guide.Resolve() && scene.guide.Resolve()->GetPosition().x == 3);
    CHECK(scene.allies == std::vector<float>({4, 5}));
    const auto original = scene.guide;
    scene.Tick(0.1f);
    scene.RefreshCharacters();
    scene.Tick(0.1f);
    CHECK(original.Resolve() && original.Resolve() == scene.guide.Resolve());
    CHECK(scene.counter->updates == 2);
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
    app.GetAssetManager()->SetAssetsPath(assets.string());
    app.GetPhysWorld()->SetGroundPolygons({toy::Polygon{Vector3(0,2,0),Vector3(0,2,10),Vector3(10,2,0)}});
    Scene scene;
    scene.Init({&app});
    auto* layout = scene.GetSceneDesc();
    CHECK(layout && layout->staticObjects[0].position.y == 6);
    CHECK(layout->player->position.y == 7);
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
            RegisterStaticObject("Tree", [this](const ScenePlacement&) { CHECK(phase++ == 0); });
        }
        void OnLayoutLoaded() override
        {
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
    app.GetAssetManager()->SetAssetsPath(root.string());
    const auto path = root / "Scenes" / "Stage" / "Layout.json";
    Stage first;
    first.Init({&app});
    const auto* draft = first.GetSceneDesc();
    CHECK(draft && draft->newLayout && !fs::exists(path));
    CHECK(first.phase == 3);
    CHECK(SaveSceneLayout(*draft, R"({"player":{"position":[1,2,3]},
        "staticObjects":[{"type":"Tree","position":[0,0,0]}]})"));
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
    struct Explicit : IScene
    {
        const char* GetSceneID() const override { return "Stage"; }
        void DefineWorld() override { CHECK(LoadLayout<Explicit>("Scenes/Stage/Layout.json")); }
    };
    Explicit legacy;
    legacy.Init({&app});
    CHECK(legacy.GetSceneDesc() && legacy.CanEditorReload());
    legacy.Unload();
    CHECK(loaded->player->position == Vector3(1, 2, 3));
    CHECK(loaded->grounds.empty());
    CHECK(!SaveSceneLayout(*loaded, R"({"ground":{"model":"../bad.glb"}})"));
    CHECK(!SaveSceneLayout(*loaded, R"({"ground":{"model":"x.glb","scale":[1,0,1]}})"));
    CHECK(!SaveSceneLayout(*loaded, R"({"ground":{"model":"x.glb","playArea":"Unknown"}})"));
    CHECK(SaveSceneLayout(*loaded, R"({"ground":{"model":"Terrain/A.glb","tag":"keep"}})"));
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
    CHECK(restored.Serialize().at("ground").at("tag") == "keep");
    restored.grounds.clear();
    CHECK(!restored.Serialize().contains("ground"));
    CHECK(fs::exists(path.string() + ".bak01"));
    second.Unload();
    fs::remove_all(root);
}
} // namespace

void RunStudioTests()
{
    Scenarios();
    ScenarioEvents();
    ScenarioEditing();
    NewScenarioAndPreview();
    EnvironmentSkies();
    StudioAssetPaths();
    SceneCharacterLifecycle();
    LayoutTopSurface();
    DistantTerrain();
    SceneSettingsPaths();
}
} // namespace tests
