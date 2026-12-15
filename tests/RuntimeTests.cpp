#include "TestSupport.h"
#include "ToyLib.h"
#include "Engine/Runtime/Shortcuts.h"
#include "Engine/Core/ApplicationSettings.h"
#include "KitCore/GameFlow.h"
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
} // namespace

void RunRuntimeTests()
{
    QuitShortcut();
    SceneSelection();
    DeveloperModeSettings();
    StandaloneEffectActor();
}
} // namespace tests
