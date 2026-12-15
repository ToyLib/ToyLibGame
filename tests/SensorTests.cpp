#include "Engine/Runtime/Shortcuts.h"
#include "ToyLib.h"
#include "Engine/Core/ApplicationSettings.h"
#include "Asset/StudioPaths.h"
#include "KitCharacter/CharacterCatalog.h"
#include "../tools/CharacterDesigner/Project.h"
#include <fstream>
#include "KitCore/IScene.h"
#include "KitCore/GameFlow.h"
#include "KitObject/ObjectData.h"
#include "KitObject/EffectActor.h"
#include "../ToyKit/src/KitEditor/LayoutDraft.h"
#include <filesystem>
#include "KitBehavior/Actions/ChaseAction.h"
#include "KitCharacter/CharacterFile.h"
#include "Utils/JsonHelper.h"
#include "KitBehavior/TargetSelector.h"
#include "KitBehavior/LockOnController.h"
#include "KitCharacter/CharacterFactory.h"
#include "KitCharacter/CombatBehavior.h"
#include "KitBehavior/FleeBehavior.h"
#include "KitBehavior/ChaseBehavior.h"
#include "Physics/BoundingVolumeComponent.h"
#include "Physics/SensorComponent.h"
#include <iostream>
#include <optional>
#include <stdexcept>
#include <type_traits>
#include "KitPrefab/Character.h"

static_assert(std::is_convertible_v<std::unique_ptr<toy::kit::Agent<toy::kit::Character>>,
                                    toy::kit::character::NPCFactory::result_type>);

namespace {
using namespace toy::kit;

#define CHECK(expr) do { if (!(expr)) throw std::runtime_error(#expr); } while (false)

void QuitShortcut()
{
    SDL_Event event{};
    event.type = SDL_EVENT_KEY_DOWN;
    event.key.key = SDLK_Q;
    CHECK(!toy::IsQuitShortcut(event));
    event.key.mod = SDL_KMOD_LCTRL;
    CHECK(toy::IsQuitShortcut(event));
    event.key.mod = SDL_KMOD_RCTRL | SDL_KMOD_CAPS;
    CHECK(toy::IsQuitShortcut(event));
    event.key.repeat = true;
    CHECK(!toy::IsQuitShortcut(event));
    event.key.repeat = false;
    event.type = SDL_EVENT_KEY_UP;
    CHECK(!toy::IsQuitShortcut(event));
    event.type = SDL_EVENT_KEY_DOWN;
    event.key.mod = SDL_KMOD_LCTRL | SDL_KMOD_RALT;
    CHECK(!toy::IsQuitShortcut(event));
    event.key.mod = SDL_KMOD_LCTRL | SDL_KMOD_LSHIFT;
    CHECK(!toy::IsQuitShortcut(event));
    event.key.mod = SDL_KMOD_LGUI;
#if defined(__APPLE__)
    CHECK(toy::IsQuitShortcut(event));
#else
    CHECK(!toy::IsQuitShortcut(event));
#endif
    event.key.key = SDLK_ESCAPE;
    event.key.mod = SDL_KMOD_NONE;
    CHECK(!toy::IsQuitShortcut(event));
}

void SceneSelection()
{
    struct Room : IScene
    {
        int* visits;
        explicit Room(int* count) : visits(count) {}
        void SpawnCharacters() override { ++*visits; }
        bool Go(const std::string& id) { return RequestChange(id); }
    };
    int visits = 0;
    Room* room = nullptr;
    toy::Application app;
    GameFlow flow(&app);
    CHECK(flow.RegisterScene("Room", [&] {
        auto next = std::make_unique<Room>(&visits);
        room = next.get();
        return next;
    }));
    CHECK(flow.RegisterScene<IScene>("Lobby"));
    CHECK(!flow.RegisterScene<IScene>("Room"));
    CHECK(!flow.RegisterScene<IScene>(""));
    CHECK(!flow.SetInitialScene("Unknown"));
    CHECK(flow.SetInitialScene("Room") && visits == 1 && room->CanEditorReload());
    flow.Update(2);
    flow.ToggleSceneSelector();
    CHECK(!flow.IsSceneSelectorOpen());
    app.SetDeveloperMode(true);
    flow.ToggleSceneSelector();
    CHECK(flow.IsSceneSelectorOpen() && app.GetUIStack()->IsGamePaused());
    CHECK(!room->Go("Unknown") && flow.IsSceneSelectorOpen());
    CHECK(room->Go("Lobby"));
    CHECK(!flow.IsSceneSelectorOpen() && !app.GetUIStack()->IsGamePaused());
    auto finish = [&] {
        for (int i = 0; i < 5; ++i) flow.Update(2);
    };
    finish();
    CHECK(flow.RequestChange("Room"));
    finish();
    CHECK(visits == 2);
    flow.RequestChange(room->CreateEditorReload());
    finish();
    CHECK(visits == 3);
    flow.ToggleSceneSelector();
    CHECK(flow.IsSceneSelectorOpen());
    flow.Shutdown();
    CHECK(!app.GetUIStack()->IsGamePaused() && !flow.RequestChange("Room"));
}

void DeveloperModeSettings()
{
    namespace fs = std::filesystem;
    const auto dir = fs::temp_directory_path() / ("DeveloperMode_" + std::to_string(SDL_GetTicksNS()));
    fs::create_directories(dir);
    const auto defaults = (dir / "defaults.json").string();
    const auto user = (dir / "user.json").string();
    std::ofstream(defaults) << R"({"developerMode":{"enabled":true,"editorWindow":false}})";
    std::ofstream(user) << R"({"debug":{"enabled":false,"editorWindow":true}})";
    nlohmann::json data;
    CHECK(JsonHelper::LoadWithUserOverride(defaults, user, data, true, toy::NormalizeApplicationSettings));
    CHECK(!data.contains("debug"));
    CHECK(data["developerMode"]["enabled"] == false);
    CHECK(data["developerMode"]["editorWindow"] == true);
    nlohmann::ordered_json mixed = {{"debug", {{"enabled",true},{"editorWindow",true}}},
                                    {"developerMode", {{"enabled",false}}}};
    toy::NormalizeApplicationSettings(mixed);
    CHECK(!mixed.contains("debug") && mixed["developerMode"]["enabled"] == false);
    CHECK(mixed["developerMode"]["editorWindow"] == true);
    toy::Application app;
    app.SetDeveloperMode(true);
    CHECK(app.IsDeveloperMode());
    app.SetDeveloperMode(false);
    CHECK(!app.IsDeveloperMode() && !app.UsesEditorWindow());
    fs::remove_all(dir);
}

void StandaloneEffectActor()
{
    toy::Application app;
    EffectActorDesc desc;
    desc.scale = 2.5f;
    const Vector3 position(3, 4, 5);
    auto* effect = app.CreateActor<EffectActor>(desc, position);
    effect->UpdateActor(0.016f);
    CHECK(effect->GetPosition() == position && effect->GetScale() == desc.scale);
    CHECK(effect->GetState() != toy::Actor::State::Dead);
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

// Application::Initialize を呼ばず、物理ワールドと Actor のみを使う。
struct Body final : Prefab
{
    explicit Body(toy::Application& app) : Prefab(&app) {}
    bool visible = true;
    bool collisionEnabled = true;
    void SetVisible(bool value) override { visible = value; }
    void SetCollisionEnabled(bool value) override { collisionEnabled = value; }
    void PlayAnimation(int, toy::AnimFlags) override {}
    std::vector<int> blends;
    void PlayAnimationBlend(int clip, float, toy::AnimFlags) override { blends.push_back(clip); }
    bool IsDefeated() const override { return defeated; }
    bool defeated = false;

    using Prefab::GetActor;
    using Prefab::GetSensorHits;
    using Prefab::SetupSensor;

    toy::ColliderComponent* AddCollider(float x, uint32_t flags, float z = 0)
    {
        auto* collider = GetActor()->CreateComponent<toy::ColliderComponent>();
        collider->SetFlags(flags);
        collider->SetEnabled(true);
        collider->GetBoundingVolume()->GetOBB()->pos = Vector3(x, 0, z);
        return collider;
    }

    toy::ColliderComponent* AddTarget(float screenX, float distance)
    {
        SetPosition(Vector3(0, 0, distance));
        auto* col = AddCollider(screenX, toy::C_ENEMY_TEAM | toy::C_HURTBOX);
        TrackCollider(col);
        return col;
    }

    void Scan() { GetActor()->GetComponent<toy::SensorComponent>()->Update(0); }
};

void MeleeApproach()
{
    using namespace toy::kit::character;
    CharacterData c;
    c.id = "Test";
    c.model = "Test.gltf";
    c.role = CharacterRole::Enemy;
    auto& style = c.behavior.personality;
    toy::Application app;
    Body fighter(app), target(app);
    target.SetPosition(Vector3(0, 0, 3));
    ActionContext ctx{fighter, &target, 0, 0, Vector3::Zero};
    ChaseAction chase(0, 1, 0, 2, style.attackRange,
        [&style](const ActionContext&) { return style.AttackStartRange(2.0f); });
    chase.OnUpdate(ctx, 0.25f);
    CHECK(ctx.TargetDistance() == 2.5f);
    style.approachOnAttack = true;
    style.maxApproach = 0.5f;
    chase.OnUpdate(ctx, 0.25f);
    CHECK(ctx.TargetDistance() == 2.5f);
    CHECK(style.AttackStartRange(3.9f) == style.attackRange);
    style.approachOnAttack = false;
    chase.OnUpdate(ctx, 0.25f);
    chase.OnUpdate(ctx, 0.25f);
    CHECK(ctx.TargetDistance() == 2.0f);

    style.approachOnAttack = true;
    c.behavior.SetCombatStyle(CombatStyle::Aggressive);
    auto data = nlohmann::json::parse(CharacterJson(c));
    CHECK(ParseCharacter(data.dump()).behavior.personality.ApproachDistance() == 0.5f);
    data["combat"].erase("approachOnAttack");
    data["combat"].erase("maxApproach");
    const auto legacy = ParseCharacter(data.dump());
    CHECK(!legacy.behavior.personality.approachOnAttack);
    CHECK(legacy.behavior.personality.maxApproach == 2.5f);
}

void BehaviorDataRoundTrip()
{
    using namespace toy::kit::character;
    CharacterData c;
    c.id = "Scout";
    c.model = "Scout.gltf";
    c.role = CharacterRole::Enemy;
    c.behavior.standard = {Routine::Flee, CombatTrigger::OnDamage};
    c.behavior.wanderRadius = 7;
    c.behavior.disengageDistance = 42;
    const auto json = nlohmann::json::parse(CharacterJson(c));
    CHECK(json.at("wanderRadius") == 7 && json.at("combat").at("disengage") == 42);
    const auto loaded = ParseCharacter(json.dump());
    const auto ai = MakeCombatBehaviorDesc(loaded, loaded.behavior.standard);
    CHECK(ai.roaming && ai.wanderRadius == 7 && ai.disengageDistance == 42);
    CHECK(ai.trigger == CombatTrigger::OnDamage);
    const auto idle = MakeCombatBehaviorDesc(loaded, {Routine::Idle, CombatTrigger::OnSight});
    CHECK(!idle.roaming && idle.wanderRadius == 0 && idle.trigger == CombatTrigger::OnSight);
    CHECK(loaded.behavior.standard.routine == Routine::Flee);
    const auto code = character_designer::CharacterCpp(loaded);
    CHECK(code.find("c.behavior.wanderRadius = ") != std::string::npos);
    CHECK(code.find("c.behavior.disengageDistance = ") != std::string::npos);

    c.hasCombat = false;
    CHECK(MakeCombatBehaviorDesc(c, c.behavior.standard).trigger == CombatTrigger::None);
}

void CombatRoutines()
{
    using namespace toy::kit::character;
    CombatBehaviorDesc desc;
    auto describe = [&] {
        return BuildCombatBehavior(desc)->Describe([](CombatState state) -> std::string {
            switch (state)
            {
            case CombatState::Idle: return "Idle";
            case CombatState::Chase: return "Chase";
            case CombatState::Wander: return "Wander";
            case CombatState::Flee: return "Flee";
            default: return "Other";
            }
        });
    };
    // 戦闘なし・徘徊なしなら待機のみ。
    CHECK(describe().size() == 1);
    desc.wanderRadius = 5.0f;
    desc.trigger = CombatTrigger::OnSight;
    auto lines = describe();
    const auto sight = std::find(lines.begin(), lines.end(), "  Idle -> Chase : sight");
    const auto wander = std::find(lines.begin(), lines.end(), "  Idle -> Wander : elapsed");
    CHECK(sight < wander && wander != lines.end());

    // 徘徊半径があっても逃走設定を優先し、被弾開始なら視認だけでは戦闘に入らない。
    desc.roaming.emplace();
    desc.trigger = CombatTrigger::OnDamage;
    lines = describe();
    CHECK(std::any_of(lines.begin(), lines.end(), [](const auto& line) { return line.starts_with("Flee ("); }));
    CHECK(std::none_of(lines.begin(), lines.end(), [](const auto& line) { return line.ends_with(" : sight"); }));
}

void CharacterGroundPose()
{
    using namespace toy::kit::character;
    CharacterData c;
    c.id = "Slope";
    c.model = "Slope.gltf";
    CHECK(!c.enableGroundPose);
    for (auto role : {CharacterRole::NPC, CharacterRole::Player})
    {
        c.role = role;
        for (bool enabled : {false, true})
        {
            c.enableGroundPose = enabled;
            auto json = nlohmann::json::parse(CharacterJson(c));
            const auto loaded = ParseCharacter(json.dump());
            const auto body = role == CharacterRole::NPC ? MakeNPCDesc(loaded) : MakePlayerDesc(loaded);
            CHECK(body.enableGroundPose == enabled);
            json.erase("enableGroundPose");
            CHECK(ParseCharacter(json.dump()).enableGroundPose == (role == CharacterRole::NPC));
        }
    }
}

void CharacterFootsteps()
{
    using namespace toy::kit::character;
    CharacterData c;
    c.id = "Test";
    c.model = "Test.gltf";
    c.footstepSound = "SE/Walk.wav";
    c.footstepVolume = 0.8f;
    for (auto role : {CharacterRole::Player, CharacterRole::NPC, CharacterRole::Companion})
    {
        c.role = role;
        if (role == CharacterRole::Companion)
        {
            c.hasCombat = true;
            c.behavior.standard.routine = Routine::Idle;
            c.behavior.standard.trigger = CombatTrigger::OnSight;
        }
        auto data = nlohmann::json::parse(CharacterJson(c));
        const auto loaded = ParseCharacter(data.dump());
        CHECK(loaded.footstepSound == c.footstepSound);
        CHECK(loaded.footstepVolume == c.footstepVolume);
        const auto body = role == CharacterRole::NPC ? MakeNPCDesc(loaded) : MakeCharacterDesc(loaded);
        CHECK(body.footstepSound == c.footstepSound);
        CHECK(body.footstepVolume == c.footstepVolume);
        if (role == CharacterRole::NPC)
        {
            CHECK(body.enableVision);
            CHECK(body.visionMaxDist == loaded.sight);
            CHECK(!body.enablePlayerControl && !body.enableLockOnCombat);
            CHECK(!body.enableAttackCollider && body.maxHp == 0);
        }
        data.erase("footstepVolume");
        CHECK(ParseCharacter(data.dump()).footstepVolume == 1.0f);
        data.erase("footstepSound");
        CHECK(ParseCharacter(data.dump()).footstepSound.empty());
    }
}

void AttackKnockback()
{
    using namespace toy::kit::character;
    CharacterData c;
    c.id = "Test";
    c.model = "Test.gltf";
    c.role = CharacterRole::Enemy;
    c.knockback = {false, 3.0f, 0.3f};
    auto data = nlohmann::json::parse(CharacterJson(c));
    const auto disabled = MakeCharacterDesc(ParseCharacter(data.dump()));
    CHECK(!disabled.knockback.enabled);
    CHECK(disabled.knockback.distance == 3.0f);
    CHECK(disabled.knockback.duration == 0.3f);

    data["combat"]["knockback"]["enabled"] = true;
    const auto enabled = MakeCharacterDesc(ParseCharacter(data.dump()));
    toy::Application app;
    Body attacker(app);
    auto* hitbox = attacker.AddCollider(0, toy::C_HITBOX);
    hitbox->SetKnockback(enabled.knockback);
    CHECK(hitbox->GetKnockback().enabled);
    CHECK(hitbox->GetKnockback().distance == 3.0f);
    CHECK(hitbox->GetKnockback().duration == 0.3f);

    data["combat"]["knockback"]["duration"] = -1;
    bool rejected = false;
    try { ParseCharacter(data.dump()); }
    catch (const std::runtime_error&) { rejected = true; }
    CHECK(rejected);
    data["combat"].erase("knockback");
    const auto legacy = ParseCharacter(data.dump());
    CHECK(legacy.knockback.enabled);
    CHECK(legacy.knockback.distance == 1.2f);
    CHECK(legacy.knockback.duration == 0.15f);
}

void DespawnOnDeath()
{
    using namespace toy::kit::character;
    CharacterData c;
    c.id = "Test";
    c.model = "Test.gltf";
    c.role = CharacterRole::Enemy;
    c.despawnOnDeath = false;
    auto data = nlohmann::json::parse(CharacterJson(c));
    const auto desc = MakeCharacterDesc(ParseCharacter(data.dump()));
    CHECK(!desc.despawnOnDeath);

    toy::Application app;
    Body retained(app);
    int despawns = 0;
    retained.OnDespawned().Connect([&](const LifecycleEvent&) { ++despawns; });
    retained.BeginDying(desc.despawnOnDeath);
    retained.GetActor()->Update(1.0f);
    retained.GetActor()->Update(30.0f);
    CHECK(retained.GetLifecycleState() == LifecycleState::Downed);
    CHECK(retained.visible && !retained.collisionEnabled);
    CHECK(!retained.IsActive() && !retained.CanCollect() && despawns == 0);
    retained.Despawn();
    retained.GetActor()->Update(1.0f);
    CHECK(retained.CanCollect() && !retained.visible && despawns == 1);

    data["combat"].erase("despawnOnDeath");
    Body legacy(app);
    legacy.BeginDying(ParseCharacter(data.dump()).despawnOnDeath);
    legacy.GetActor()->Update(1.0f);
    legacy.GetActor()->Update(1.0f);
    CHECK(legacy.IsDespawned() && legacy.CanCollect());
}

void FilterConditions()
{
    using namespace toy;
    const ViewFilter any { .anyOf = C_ENEMY_TEAM | C_HURTBOX };
    CHECK(ViewFilter{}.Matches(C_NONE));
    CHECK(any.Matches(C_ENEMY_TEAM) && any.Matches(C_HURTBOX));
    CHECK(!any.Matches(C_BODY));

    const ViewFilter filter {
        .anyOf = C_PLAYER_TEAM | C_ENEMY_TEAM,
        .allOf = C_BODY | C_HURTBOX,
        .noneOf = C_HITBOX | C_SENSOR
    };
    const auto body = C_BODY | C_HURTBOX;
    CHECK(filter.Matches(C_PLAYER_TEAM | body));
    CHECK(filter.Matches(C_ENEMY_TEAM | body));
    CHECK(!filter.Matches(body));
    CHECK(!filter.Matches(C_ENEMY_TEAM | C_BODY));
    CHECK(!filter.Matches(C_ENEMY_TEAM | C_HURTBOX));
    CHECK(!filter.Matches(C_ENEMY_TEAM | body | C_HITBOX));
    CHECK(!filter.Matches(C_PLAYER_TEAM | body | C_SENSOR));
}

void SensorFilterAndOcclusion()
{
    using namespace toy;
    Application app;
    Body eye(app), split(app), enemy(app), wall(app);
    SensorComponent::Desc desc;
    desc.filter = { .anyOf = C_BODY | C_FOOT, .allOf = C_ENEMY_TEAM | C_HURTBOX,
                    .noneOf = C_HITBOX };
    desc.requireLOS = true;
    desc.losBlock = C_WALL;
    auto* sensor = eye.GetActor()->CreateComponent<SensorComponent>(desc);

    // 同一 Actor でも別 Collider のフラグは合算しない。
    split.AddCollider(1, C_BODY | C_ENEMY_TEAM);
    split.AddCollider(1, C_BODY | C_HURTBOX);
    const auto target = C_ENEMY_TEAM | C_HURTBOX;
    enemy.AddCollider(1, target);
    enemy.AddCollider(1, target | C_BODY | C_HITBOX);
    auto* valid = enemy.AddCollider(0, target | C_BODY, 8);
    eye.Scan();
    CHECK(sensor->GetHits().size() == 1 && app.GetPhysWorld()->ResolveViewHit(sensor->GetHits().front()) == valid);

    // 候補条件に一致しない壁も遮蔽物になる。
    auto* blocker = wall.AddCollider(0, C_WALL, 5);
    auto box = blocker->GetBoundingVolume()->GetOBB();
    box->radius = Vector3(1, 1, 1);
    box->axisX = Vector3::UnitX;
    box->axisY = Vector3::UnitY;
    box->axisZ = Vector3::UnitZ;
    eye.Scan();
    CHECK(sensor->GetHits().empty());
    blocker->SetEnabled(false);
    eye.Scan();
    CHECK(sensor->GetHits().size() == 1);
    valid->SetEnabled(false);
    eye.Scan();
    CHECK(sensor->GetHits().empty());
}

void LegacyMask()
{
    toy::Application app;
    Body eye(app), unrestricted(app), target(app);
    target.AddCollider(1, toy::C_ENEMY_TEAM);
    target.AddCollider(1, toy::C_HURTBOX);
    target.AddCollider(1, toy::C_NONE);
    eye.SetupSensor(90, 10, { .anyOf = toy::C_ENEMY_TEAM | toy::C_HURTBOX }, false, 2);
    unrestricted.SetupSensor(90, 10, {}, false, 2);
    eye.Scan();
    unrestricted.Scan();
    CHECK(eye.GetSensorHits().size() == 2);
    CHECK(unrestricted.GetSensorHits().size() == 3);
}

void Visibility()
{
    toy::Application app;
    Body eye(app), nearBody(app), side(app), front(app), farBody(app);
    CHECK(!eye.HasSensor() && !eye.HasSensorHit() && !eye.CanSee(nearBody));
    eye.SetupSensor(90, 10, { .anyOf = toy::C_BODY }, false, 2);
    auto* first = nearBody.AddCollider(1, toy::C_BODY);
    auto* second = nearBody.AddCollider(1, toy::C_BODY);
    side.AddCollider(3, toy::C_BODY);
    front.AddCollider(0, toy::C_BODY, 10);
    farBody.AddCollider(0, toy::C_BODY, 11);
    eye.AddCollider(1, toy::C_BODY);
    eye.Scan();
    CHECK(eye.HasSensorHit() && !eye.CanSee(eye));
    CHECK(eye.CanSee(nearBody) && !eye.CanSee(side));
    CHECK(eye.CanSee(front) && !eye.CanSee(farBody));
    // 検知後に無効になった Collider は次のスキャンを待たずに除外する。
    first->SetEnabled(false);
    CHECK(eye.CanSee(nearBody));
    second->SetEnabled(false);
    CHECK(!eye.CanSee(nearBody));
    eye.Despawn();
    CHECK(eye.GetSensorHits().empty());
}

void EnemySelection()
{
    toy::Application app;
    Body observer(app), enemy(app), other(app), friendly(app), attack(app);
    TargetSelector selector;
    CHECK(!selector.Select(observer).Resolve());
    const auto flags = toy::C_ENEMY_TEAM | toy::C_HURTBOX;
    observer.SetupSensor(90, 10, character::EnemyBodyFilter(), false, 3);
    auto* collider = enemy.AddCollider(1, flags);
    other.AddCollider(2, flags);
    friendly.AddCollider(0.1f, toy::C_PLAYER_TEAM | toy::C_HURTBOX);
    attack.AddCollider(0.2f, toy::C_ENEMY_TEAM | toy::C_HITBOX);
    attack.AddCollider(0.3f, flags | toy::C_HITBOX);
    observer.Scan();
    CHECK(observer.GetSensorHits().size() == 2 && !observer.CanSee(attack));
    auto current = selector.Select(observer);
    CHECK(current.Resolve() == &enemy);
    CHECK(selector.Select(observer, other.GetTargetHandle()).Resolve() == &other);
    selector.maxDistance = 1.5f;
    CHECK(selector.Select(observer, other.GetTargetHandle()).Resolve() == &enemy);
    collider->SetEnabled(false);
    CHECK(!selector.Select(observer, current).Resolve());
    selector.maxDistance = 10;
    CHECK(selector.Select(observer, current).Resolve() == &other);
    collider->SetEnabled(true);
    enemy.defeated = true;
    CHECK(selector.Select(observer, current).Resolve() == &other);
    enemy.defeated = false;
    enemy.Despawn();
    CHECK(selector.Select(observer, current).Resolve() == &other);
}

void PlayerTeamSelection()
{
    using character::SelectPlayerTeamTarget;
    toy::Application app;
    Body guard(app), player(app), ally(app), projectile(app);
    guard.SetupSensor(90, 10, character::EnemyVisionFilter(character::EnemyTargeting::PlayerTeam), false, 4);
    auto* playerBody = player.AddCollider(2, toy::C_PLAYER_TEAM | toy::C_BODY);
    auto* allyBody = ally.AddCollider(1, toy::C_PLAYER_TEAM | toy::C_BODY);
    projectile.AddCollider(0.1f, toy::C_PLAYER_TEAM | toy::C_HITBOX);
    player.AddCollider(0.2f, toy::C_PLAYER_TEAM | toy::C_HITBOX);
    projectile.AddCollider(0.3f, toy::C_PLAYER_TEAM | toy::C_BODY | toy::C_HITBOX);
    guard.Scan();
    CHECK(guard.GetSensorHits().size() == 2 && !guard.CanSee(projectile));
    CHECK(SelectPlayerTeamTarget(guard).Resolve() == &ally);
    CHECK(SelectPlayerTeamTarget(guard, player.GetTargetHandle()).Resolve() == &player);
    allyBody->SetEnabled(false);
    CHECK(SelectPlayerTeamTarget(guard).Resolve() == &player);
    playerBody->SetEnabled(false);
    CHECK(!SelectPlayerTeamTarget(guard).Resolve());
}

void NPCRoutines()
{
    using namespace toy::kit::character;
    CharacterData c;
    c.id = "Villager";
    c.model = "Villager.gltf";
    c.role = CharacterRole::NPC;
    c.hasCombat = false;
    c.motions.idle = 0;
    c.motions.flee = 1;
    c.motions.wander = 2;
    c.motions.chase = 3;
    c.behavior.wanderRadius = 3;
    c.behavior.chase.moveSpeed = 2;
    c.behavior.chase.stopRange = 1;
    CHECK(!BuildNPCBehavior(c, Routine::Idle, nullptr));
    CHECK(dynamic_cast<FleeBehavior*>(BuildNPCBehavior(c, Routine::Flee, nullptr).get()));

    toy::Application app;
    Body walker(app);
    const Vector3 home(12, 0, 9);
    walker.SetPosition(home);
    c.behavior.standard.routine = Routine::Wander;
    auto data = ParseCharacter(CharacterJson(c));
    auto wander = BuildNPCBehavior(data, data.behavior.standard.routine, nullptr);
    CHECK(wander);
    wander->OnStart(walker);
    wander->OnUpdate(walker, 2.0f);
    wander->OnUpdate(walker, 3.0f);
    CHECK(std::abs(GetDistanceXZ(walker, home) - 3.0f) < 0.001f);
    wander->OnUpdate(walker, 0.1f);
    CHECK(walker.blends == std::vector<int>({0, 2, 0}));

    Body follower(app), target(app);
    follower.SetupSensor(90, 10, EnemyVisionFilter(EnemyTargeting::Fixed), false, 2);
    target.SetPosition(Vector3(0, 0, 5));
    target.AddCollider(0, toy::C_BODY | toy::C_PLAYER_TEAM, 5);
    c.behavior.standard.routine = Routine::Chase;
    auto json = nlohmann::json::parse(CharacterJson(c));
    data = ParseCharacter(json.dump());
    CHECK(ValidMotions(data, 4) && !ValidMotions(data, 3));
    auto chase = BuildNPCBehavior(data, data.behavior.standard.routine, &target);
    CHECK(chase);
    chase->OnStart(follower);
    follower.Scan();
    chase->OnUpdate(follower, 0.1f);
    chase->OnUpdate(follower, 1.0f);
    CHECK(follower.GetPosition().z == 2 && follower.blends.back() == 3);
    CHECK(!MakeNPCDesc(data).enableAttackCollider);
    const auto code = character_designer::CharacterCpp(data);
    CHECK(code.find("Routine::Chase") != std::string::npos);
    CHECK(code.find("c.behavior.chase.moveSpeed") != std::string::npos);
    CHECK(code.find("c.motions.wander") != std::string::npos);
    CHECK(code.find("c.motions.chase") != std::string::npos);

    json.erase("chase");
    json["motions"].erase("wander");
    json["motions"].erase("chase");
    json["behavior"]["routine"] = "Flee";
    const auto legacy = ParseCharacter(json.dump());
    CHECK(ValidMotions(legacy, 2) && legacy.motions.wander == 1 && legacy.motions.chase == 1);
    json["role"] = "Enemy";
    json["behavior"]["routine"] = "Chase";
    bool rejected = false;
    try { ParseCharacter(json.dump()); }
    catch (const std::runtime_error&) { rejected = true; }
    CHECK(rejected);
}

void ChaseStopsAtRange()
{
    toy::Application app;
    Body npc(app), target(app);
    npc.SetupSensor(90, 10, character::EnemyVisionFilter(character::EnemyTargeting::Fixed), false, 2);
    target.SetPosition(Vector3(0, 0, 5));
    target.AddCollider(0, toy::C_BODY | toy::C_PLAYER_TEAM, 5);
    ChaseBehaviorDesc desc;
    desc.chaseAnim = 1;
    desc.moveSpeed = 4;
    desc.stopRange = 4;
    ChaseBehavior chase(desc);
    chase.SetTarget(&target);
    chase.OnStart(npc);
    auto step = [&] { npc.Scan(); chase.OnUpdate(npc, 0.25f); };
    step();
    step();
    CHECK(npc.GetPosition().z == 1 && npc.blends == std::vector<int>({0, 1}));
    step();
    step();
    step();
    CHECK(npc.GetPosition().z == 1 && npc.blends == std::vector<int>({0, 1, 0}));
    target.SetPosition(Vector3(0, 0, 8));
    step();
    step();
    CHECK(npc.GetPosition().z == 2);
    // 移動後に見失い距離と同じなら追跡を継続し、超えたら次の更新で待機に戻る。
    const float lost = desc.loseDistance * desc.loseRangeMultiplier;
    target.SetPosition(Vector3(0, 0, 3 + lost));
    step();
    target.SetPosition(Vector3(0, 0, 5 + lost));
    step();
    CHECK(npc.GetPosition().z == 4 && chase.GetState() == ChaseBehavior::State::Chase);
    step();
    CHECK(chase.GetState() == ChaseBehavior::State::Idle && npc.blends.back() == 0);
}

void TimedFlee()
{
    toy::Application app;
    Body npc(app), target(app);
    npc.SetupSensor(90, 10, character::EnemyVisionFilter(character::EnemyTargeting::Fixed), false, 2);
    target.SetPosition(Vector3(0, 0, 5));
    target.AddCollider(0, toy::C_BODY | toy::C_PLAYER_TEAM, 5);
    FleeBehaviorDesc desc;
    desc.fleeDurationMin = desc.fleeDurationMax = 0.25f;
    desc.observeDurationMin = desc.observeDurationMax = 0.5f;
    desc.resumeFleeDistance = 5;
    desc.stopRange = 1;
    FleeBehavior flee(desc);
    flee.SetTarget(&target);
    flee.OnStart(npc);
    using State = FleeBehavior::State;
    auto step = [&] { npc.Scan(); flee.OnUpdate(npc, 0.25f); return flee.GetState(); };
    CHECK(step() == State::Idle);
    CHECK(step() == State::Flee && npc.GetPosition().z == -1);
    CHECK(step() == State::Observe);
    CHECK(step() == State::Observe);
    target.SetPosition(Vector3(0, 0, 4));
    CHECK(step() == State::Observe);
    CHECK(step() == State::Flee && npc.GetPosition().z == -2);
    target.SetPosition(Vector3(0, 0, -1));
    CHECK(step() == State::Observe);
    CHECK(step() == State::Observe);
    CHECK(step() == State::Observe);
    target.SetPosition(Vector3(0, 0, 30));
    CHECK(step() == State::Observe);
    CHECK(step() == State::Idle);
}

void FixedTargetFlee()
{
    toy::Application app;
    Body npc(app), leader(app), ally(app);
    npc.SetupSensor(90, 10, character::EnemyVisionFilter(character::EnemyTargeting::Fixed), false, 2);
    leader.SetPosition(Vector3(0, 0, 5));
    auto* player = leader.AddCollider(0, toy::C_BODY | toy::C_PLAYER_TEAM, 5);
    player->SetEnabled(false);
    ally.AddCollider(1, toy::C_BODY | toy::C_PLAYER_TEAM);
    FleeBehavior flee({});
    flee.SetTarget(&leader);
    flee.OnStart(npc);
    // KitStateMachine は遷移予約を次フレームの先頭で適用する。
    auto step = [&] {
        npc.Scan();
        flee.OnUpdate(npc, 0.016f);
    };
    step();
    step();
    CHECK(npc.CanSee(ally) && flee.GetState() == FleeBehavior::State::Idle);
    player->SetEnabled(true);
    step();
    step();
    CHECK(flee.GetState() == FleeBehavior::State::Flee);
    // 時間指定なしの逃走は途中で観察に入らない。
    flee.OnUpdate(npc, 1.0f);
    step();
    CHECK(flee.GetState() == FleeBehavior::State::Flee);
    flee.SetTarget(nullptr);
    step();
    step();
    CHECK(flee.GetState() == FleeBehavior::State::Idle);
}

using Direction = LockOnController::Direction;
using Mode = LockOnController::Mode;
using Marker = Prefab::TargetMarker;

float ProjectX(const toy::ColliderComponent& col)
{
    return col.GetBoundingVolume()->GetOBB()->pos.x;
}

void LockSelection()
{
    toy::Application app;
    Body eye(app), right(app), left(app), middle(app);
    eye.SetupSensor(90, 20, character::EnemyBodyFilter(), false, 4);
    auto* r = right.AddTarget(2, 3);
    auto* l = left.AddTarget(-2, 1);
    auto* m = middle.AddTarget(1, 2);
    middle.AddCollider(1.5f, toy::C_ENEMY_TEAM | toy::C_HURTBOX);
    eye.Scan();

    CharacterDesc desc;
    LockOnController lock(eye, desc, ProjectX);
    CHECK(!lock.TryLock(true));
    CHECK(lock.TryLock(false) && lock.LockedCollider() == m);
    lock.Select(Direction::Right, true);
    CHECK(lock.LockedCollider() == m);
    lock.Select(Direction::Right, false);
    CHECK(lock.LockedCollider() == r && middle.GetTargetMarker() == Marker::Candidate && right.GetTargetMarker() == Marker::Locked);
    lock.Select(Direction::Right, false);
    CHECK(lock.LockedCollider() == r);
    lock.Select(Direction::Left, false);
    CHECK(lock.LockedCollider() == m);
    lock.Release();
    CHECK(lock.GetMode() == Mode::Free && !lock.LockedCollider());
    CHECK(middle.GetTargetMarker() == Marker::Candidate);

    desc.preferNearestLockOnTarget = true;
    LockOnController nearest(eye, desc, ProjectX);
    CHECK(nearest.TryLock(false) && nearest.LockedCollider() == l);
    nearest.Select(Direction::Left, false);
    CHECK(nearest.LockedCollider() == l);
}

void LockGraceAndDistance()
{
    toy::Application app;
    Body eye(app), enemy(app);
    eye.SetupSensor(90, 20, character::EnemyBodyFilter(), false, 4);
    auto* col = enemy.AddTarget(1, 3);
    CharacterDesc desc;
    desc.lockLostGraceSec = 0.5f;
    desc.lockBreakDist = 5;
    bool onScreen = false;
    LockOnController lock(eye, desc, [&](const toy::ColliderComponent& c) -> std::optional<float> {
        if (!onScreen) return {};
        return ProjectX(c);
    });
    eye.Scan();
    CHECK(eye.CanSee(enemy) && !lock.TryLock(false));
    onScreen = true;
    CHECK(lock.TryLock(false));
    onScreen = false;
    lock.Update(0.4f, false, true);
    CHECK(lock.LockedCollider() == col && enemy.GetTargetMarker() == Marker::None);
    onScreen = true;
    lock.Update(0, false, true);
    auto box = col->GetBoundingVolume()->GetOBB();
    box->pos.x = 8;
    eye.Scan();
    lock.Update(0.4f, false, true);
    lock.Update(1, true, false);
    CHECK(lock.LockedCollider() == col);
    box->pos.x = 1;
    eye.Scan();
    lock.Update(0, false, true);
    CHECK(enemy.GetTargetMarker() == Marker::Locked);
    box->pos.x = 8;
    eye.Scan();
    lock.Update(0.4f, false, true);
    CHECK(lock.LockedCollider() == col);
    lock.Update(0.2f, false, true);
    CHECK(lock.GetMode() == Mode::Free && enemy.GetTargetMarker() == Marker::None);
    box->pos.x = 1;
    eye.Scan();
    CHECK(lock.TryLock(false));
    enemy.SetPosition(Vector3(0, 0, 6));
    lock.Update(0, true, false);
    CHECK(lock.GetMode() == Mode::Free && !lock.TryLock(false));
}

void LockLifetime()
{
    toy::Application app;
    Body eye(app), other(app);
    eye.SetupSensor(90, 20, character::EnemyBodyFilter(), false, 4);
    auto* fallback = other.AddTarget(2, 3);
    std::optional<Body> slot;
    auto* first = slot.emplace(app).AddTarget(1, 1);
    CharacterDesc desc;
    desc.autoRetargetOnDefeat = true;
    desc.preferNearestLockOnTarget = true;
    LockOnController lock(eye, desc, ProjectX);
    eye.Scan();
    CHECK(lock.TryLock(false) && lock.LockedCollider() == first);
    const auto launchId = Prefab::TargetId(first);
    slot.reset();
    auto* replacement = slot.emplace(app).AddTarget(1, 1);
    CHECK(launchId && Prefab::TargetId(replacement) != launchId);
    lock.Select(Direction::Right, false);
    CHECK(!lock.LockedCollider() && !lock.TryLock(false));
    eye.Scan();
    lock.Update(0, false, true);
    CHECK(lock.GetMode() == Mode::Free);
    CHECK(lock.TryLock(false) && lock.LockedCollider() == replacement);
    slot->defeated = true;
    lock.ValidateTarget();
    CHECK(lock.GetMode() == Mode::Retargeting && !lock.LockedCollider());
    CHECK(slot->GetTargetMarker() == Marker::None);
    lock.Select(Direction::Right, false);
    lock.Update(1, true, false);
    CHECK(lock.GetMode() == Mode::Retargeting);
    lock.Update(0, false, true);
    CHECK(lock.LockedCollider() == fallback);
    slot->defeated = false;
    other.Despawn();
    CHECK(other.GetTargetMarker() == Marker::None);
    lock.Update(0, false, true);
    CHECK(lock.GetMode() == Mode::Free && !lock.LockedCollider());
}

void IndependentObservers()
{
    toy::Application app;
    Body player(app), ally(app), enemy(app);
    const auto flags = toy::C_ENEMY_TEAM | toy::C_HURTBOX;
    auto* collider = enemy.AddTarget(1, 1);
    ally.SetupSensor(90, 10, character::EnemyBodyFilter(), false, 3);
    player.SetupSensor(90, 10, character::MakePlayerDesc({}).visionFilter, false, 3);
    ally.Scan();
    CHECK(ally.CanSee(enemy) && enemy.GetTargetMarker() == Marker::None);
    enemy.AddCollider(1, flags | toy::C_HITBOX);
    player.Scan();
    CHECK(player.GetSensorHits().size() == 1 && enemy.GetTargetMarker() == Marker::None);
    LockOnController lock(player, CharacterDesc{}, ProjectX);
    lock.Update(0, false, true);
    CHECK(enemy.GetTargetMarker() == Marker::Candidate);
    CHECK(lock.TryLock(false));
    collider->SetEnabled(false);
    ally.Scan();
    CHECK(!ally.CanSee(enemy) && enemy.GetTargetMarker() == Marker::Locked);
    collider->SetEnabled(true);
    ally.Scan();
    CHECK(ally.CanSee(enemy) && enemy.GetTargetMarker() == Marker::Locked);
}

void MarkerLifetime()
{
    toy::Application app;
    Body first(app), second(app), enemy(app);
    enemy.AddTarget(1, 1);
    first.SetupSensor(90, 10, character::EnemyBodyFilter(), false, 3);
    second.SetupSensor(90, 10, character::EnemyBodyFilter(), false, 3);
    first.Scan();
    second.Scan();

    // 操作キャラ交代時、古い Controller の解除・破棄が新しいロック表示を消さない。
    std::optional<LockOnController> old;
    old.emplace(first, CharacterDesc{}, ProjectX);
    CHECK(old->TryLock(false));
    {
        LockOnController current(second, CharacterDesc{}, ProjectX);
        CHECK(current.TryLock(false));
        old->Release();
        old.reset();
        CHECK(enemy.GetTargetMarker() == Marker::Locked);
    }
    CHECK(enemy.GetTargetMarker() == Marker::None);

    LockOnController lock(first, CharacterDesc{}, ProjectX);
    lock.Update(0, false, true);
    CHECK(enemy.GetTargetMarker() == Marker::Candidate);
    first.Despawn();
    lock.Update(0, false, false);
    CHECK(enemy.GetTargetMarker() == Marker::None && !lock.TryLock(false));
}

void ColliderLifetime()
{
    toy::Application app;
    Body eye(app), enemy(app);
    eye.SetupSensor(90, 10, character::EnemyBodyFilter(), false, 3);
    auto* col = enemy.AddTarget(1, 1);
    auto* world = app.GetPhysWorld();
    TargetSelector selector;
    LockOnController lock(eye, CharacterDesc{}, ProjectX);
    eye.Scan();
    CHECK(eye.GetSensorHits().size() == 1);
    const auto old = eye.GetSensorHits().front();
    CHECK(world->ResolveViewHit(old) == col);
    CHECK(lock.TryLock(false));

    // 同じアドレス、同じ Actor でも、再登録した Collider は次の検知まで選ばない。
    world->RemoveCollider(col);
    lock.Update(0, false, true);
    CHECK(!eye.HasSensorHit() && !eye.CanSee(enemy) && !lock.LockedCollider());
    world->AddCollider(col);
    CHECK(!world->ResolveViewHit(old) && !selector.Select(eye).Resolve());
    CHECK(!lock.TryLock(false));
    eye.Scan();
    CHECK(eye.CanSee(enemy) && lock.TryLock(false));
    CHECK(!world->ResolveViewHit(old));

    // 入力直前に Component 自体が回収された場合も、古い検知結果を参照しない。
    enemy.GetActor()->RemoveComponent(col);
    lock.Select(Direction::Right, false);
    lock.Update(0, false, true);
    CHECK(!eye.HasSensorHit() && !eye.CanSee(enemy));
    CHECK(!selector.Select(eye).Resolve() && !lock.LockedCollider());
    CHECK(enemy.GetTargetMarker() == Marker::None);
}

void TargetLifetime()
{
    toy::Application app;
    Body eye(app);
    TargetSelector selector;
    eye.SetupSensor(90, 10, character::EnemyBodyFilter(), false, 3);
    std::optional<Body> slot;
    slot.emplace(app).AddCollider(1, selector.requiredFlags);
    eye.Scan();
    auto old = selector.Select(eye);
    CHECK(old.Resolve() == &*slot);
    slot.reset();
    CHECK(!old.Resolve() && !selector.Select(eye, old).Resolve());
    // 同じ記憶域に別個体を生成しても発射時のハンドルは復活しない。
    slot.emplace(app).AddCollider(1, selector.requiredFlags);
    eye.Scan();
    CHECK(!old.Resolve() && selector.Select(eye, old).Resolve() == &*slot);
}
} // namespace

int main()
{
    try
    {
        QuitShortcut();
        SceneSelection();
        DeveloperModeSettings();
        StandaloneEffectActor();
        StudioAssetPaths();
        DistantTerrain();
        LayoutTopSurface();
        SceneSettingsPaths();
        MeleeApproach();
        BehaviorDataRoundTrip();
        CombatRoutines();
        CharacterGroundPose();
        CharacterFootsteps();
        AttackKnockback();
        DespawnOnDeath();
        FilterConditions();
        SensorFilterAndOcclusion();
        LegacyMask();
        Visibility();
        EnemySelection();
        PlayerTeamSelection();
        NPCRoutines();
        ChaseStopsAtRange();
        TimedFlee();
        FixedTargetFlee();
        LockSelection();
        LockGraceAndDistance();
        LockLifetime();
        IndependentObservers();
        MarkerLifetime();
        ColliderLifetime();
        TargetLifetime();
    }
    catch (const std::exception& error)
    {
        std::cerr << "SensorTests failed: " << error.what() << '\n';
        return 1;
    }
}
