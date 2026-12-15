#include "TestSupport.h"
#include "ToyLib.h"
#include "Engine/Runtime/Shortcuts.h"
#include "Engine/Core/ApplicationSettings.h"
#include "KitCore/GameFlow.h"
#include "KitCore/IScene.h"
#include <optional>
#include "KitObject/EffectActor.h"

namespace tests {
namespace {
using namespace toy::kit;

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

void ActorHandleLifetime()
{
    toy::ActorHandle handle;
    CHECK(!handle.Resolve());
    {
        toy::Application app;
        std::optional<toy::Actor> slot;
        auto& first = slot.emplace(&app);
        handle = first.GetHandle();
        first.SetState(toy::Actor::State::Paused);
        CHECK(handle.Resolve() == &first);
        slot.reset();
        slot.emplace(&app);
        CHECK(!handle.Resolve()); // 同じ記憶域の別個体を指さない
        handle = app.GetActorManager()->Create<toy::Actor>()->GetHandle();
        CHECK(handle.Resolve());
    }
    CHECK(!handle.Resolve());
}

void ActorFrameOrder()
{
    struct Probe : toy::Actor
    {
        using Actor::Actor;
        int inputs = 0;
        int updates = 0;
        void ActorInput(const toy::InputState&) override { ++inputs; }
        void UpdateActor(float) override { ++updates; }
    };
    struct Parent : toy::Actor
    {
        using Actor::Actor;
        Probe* fromInput = nullptr;
        Probe* fromUpdate = nullptr;
        void ActorInput(const toy::InputState&) override
        {
            if (!fromInput) fromInput = GetApp()->GetActorManager()->Create<Probe>();
        }
        void UpdateActor(float) override
        {
            if (!fromUpdate) fromUpdate = GetApp()->GetActorManager()->Create<Probe>();
        }
    };
    toy::Application app;
    auto* manager = app.GetActorManager();
    auto* parent = manager->Create<Parent>();
    auto* observer = manager->Create<Probe>();
    observer->SetAlwaysReceiveInput(true);
    observer->SetUpdateWhilePaused(true);
    const toy::InputState input{};
    manager->ProcessInput(input, true);
    CHECK(!parent->fromInput && observer->inputs == 1);
    manager->ProcessInput(input, false);
    CHECK(parent->fromInput && parent->fromInput->inputs == 0 && observer->inputs == 2);
    manager->Update(0.1f, false);
    CHECK(parent->fromInput->updates == 1);
    CHECK(parent->fromUpdate && parent->fromUpdate->updates == 0 && manager->GetCount() == 3);
    manager->Finalize();
    CHECK(manager->GetCount() == 4);
    manager->Update(0.1f, true);
    CHECK(observer->updates == 2 && parent->fromInput->updates == 1);
    manager->Finalize();
    manager->Update(0.1f, false);
    CHECK(parent->fromUpdate->updates == 1);
    const auto handle = observer->GetHandle();
    manager->Destroy(observer);
    CHECK(!handle.Resolve() && manager->GetCount() == 4);
    manager->Finalize();
    CHECK(!handle.Resolve() && manager->GetCount() == 3);
}

void SceneActorLifetime()
{
    struct Scene : IScene
    {
        Vector3 position = Vector3::Zero;
        toy::ActorHandle first, second;
        void DefineWorld() override
        {
            auto* actor = CreateActor<toy::Actor>();
            first = actor->GetHandle();
            BindPreview(position, actor);
            second = CreateActor<toy::Actor>()->GetHandle();
        }
    };
    toy::Application app;
    auto* manager = app.GetActorManager();
    Scene scene;
    scene.Init({&app});
    const auto* preview = scene.FindPreviewTarget(scene.position);
    CHECK(preview && preview->actor.Resolve() == scene.first.Resolve());
    scene.first.Resolve()->DestroyActor();
    CHECK(!scene.first.Resolve() && !scene.FindPreviewTarget(scene.position));
    manager->Finalize();
    preview->set({Vector3::Zero, Quaternion::Identity, 2});
    CHECK(!scene.FindPreviewTarget(scene.position));
    const auto other = manager->Create<toy::Actor>()->GetHandle();
    CHECK(scene.second.Resolve());
    scene.Unload();
    CHECK(!scene.second.Resolve() && other.Resolve());
    manager->Finalize();
    CHECK(manager->GetCount() == 1 && other.Resolve());
}

void StandaloneEffectActor()
{
    toy::Application app;
    EffectActorDesc desc;
    desc.scale = 2.5f;
    const Vector3 position(3, 4, 5);
    auto* effect = app.GetActorManager()->Create<EffectActor>(desc, position);
    effect->UpdateActor(0.016f);
    CHECK(effect->GetPosition() == position && effect->GetScale() == desc.scale);
    CHECK(effect->GetState() != toy::Actor::State::Dead);
}
} // namespace

void RunRuntimeTests()
{
    QuitShortcut();
    SceneSelection();
    DeveloperModeSettings();
    ActorHandleLifetime();
    ActorFrameOrder();
    SceneActorLifetime();
    StandaloneEffectActor();
}
} // namespace tests
