#include "TestSupport.h"
#include "TestBody.h"
#include "KitGameplay/Cooldown.h"
#include "KitScenario/DialogueShot.h"
#include "KitScenario/DialogueController.h"
#include "ToyLib.h"
#include "Render/GL/GLRenderer.h"
#include "Physics/BoundingVolumeComponent.h"
#include <cmath>
#include "Engine/Runtime/Shortcuts.h"
#include "KitCore/GameApplication.h"
#include "KitScene/IScene.h"
#include <optional>
#include "KitObject/EffectActor.h"

namespace tests {
namespace {
using namespace toy::kit;

void TweenTiming()
{
    using toy::Ease;
    using toy::Tween;
    CHECK(toy::ApplyEase(Ease::SmoothStep, -1.f) == 0.f);
    CHECK(toy::ApplyEase(Ease::SmoothStep, 2.f) == 1.f);
    Tween instant(0.f);
    CHECK(instant.IsFinished() && instant.GetProgress() == 1.f && instant.GetValue() == 1.f);
    instant.Retarget(-2.f, -1.f);
    CHECK(instant.IsFinished() && instant.GetValue() == -2.f);

    Tween linear(2.f);
    linear.Update(.5f);
    linear.Update(-1.f);
    CHECK(linear.GetValue() == .25f && !linear.IsFinished());
    linear.Update(3.f);
    linear.Update(1.f);
    CHECK(linear.IsFinished() && linear.GetValue() == 1.f);
    Tween back(1.f, Ease::OutBack);
    back.Update(.75f);
    CHECK(back.GetProgress() == .75f && back.GetValue() > 1.f);

    // 師匠との会話を途中で閉じても、カメラと向きはそれぞれの現在値から同時に戻る。
    Tween camera(.6f, Ease::SmoothStep), facing(.3f, Ease::SmoothStep);
    camera.Update(.15f);
    facing.Update(.15f);
    CHECK(camera.GetValue() == .15625f && facing.GetValue() == .5f);
    const float seconds = .6f * std::sqrt(camera.GetValue());
    camera.Retarget(0.f, seconds);
    facing.Retarget(0.f, seconds);
    CHECK(camera.GetValue() == .15625f && facing.GetValue() == .5f);
    camera.Update(seconds * .5f);
    facing.Update(seconds * .5f);
    CHECK(camera.GetValue() == .078125f && facing.GetValue() == .25f);
    camera.Update(seconds * .5f);
    facing.Update(seconds * .5f);
    CHECK(camera.IsFinished() && facing.IsFinished());
    CHECK(camera.GetValue() == 0.f && facing.GetValue() == 0.f);
}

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

void GameApplicationLifecycle()
{
    struct Room : IScene
    {
        int inputs = 0;
        void ProcessInput(const toy::InputState&) override { ++inputs; }
        bool Restart() { return RequestRestart(); }
    };
    struct App : GameApplication
    {
        App() : GameApplication("Example", "Example Game") {}
        using GameApplication::InitGame;
        using GameApplication::ProcessInput;
        using GameApplication::UpdateGame;
        using GameApplication::ShutdownGame;
        using GameApplication::GetGameWindowTitle;

        int created = 0;
        Room* room = nullptr;
        std::string ConfigureGame(GameFlow& flow) override
        {
            CHECK(!flow.RequestRestart());
            CHECK(flow.RegisterScene("Room", [this] {
                ++created;
                auto scene = std::make_unique<Room>();
                room = scene.get();
                return scene;
            }));
            return "Room";
        }
    };
    App app;
    CHECK(std::string(app.GetGameWindowTitle()) == "Example Game");
    CHECK(std::filesystem::path(app.GetAssetManager()->GetAssetsPath()) == "Game/Example/Assets");
    app.InitGame();
    CHECK(app.created == 1 && !app.room->Restart());
    app.UpdateGame(2);
    app.ProcessInput({});
    CHECK(app.room->inputs == 1);
    auto* first = app.room;
    CHECK(first->Restart() && !first->Restart());
    for (int i = 0; i < 5; ++i) app.UpdateGame(2);
    CHECK(app.created == 2 && app.room->inputs == 0);
    app.ShutdownGame();
    CHECK(!app.GetUIStack()->IsGamePaused());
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
    std::ofstream(user) << R"({"developerMode":{"enabled":false,"editorWindow":true}})";
    nlohmann::json data;
    CHECK(JsonHelper::LoadWithUserOverride(defaults, user, data));
    CHECK(!data.contains("debug"));
    CHECK(data["developerMode"]["enabled"] == false);
    CHECK(data["developerMode"]["editorWindow"] == true);
    toy::Application app;
    const auto buttons = (dir / "buttons.json").string();
    std::ofstream(buttons) << R"({"buttons":{"A":{"keyboard":["C","Z"],"gamepad":["B"]},"B":{"keyboard":["X"]}}})";
    auto* input = app.GetInputSystem();
    CHECK(input->LoadButtonConfig(buttons, (dir / "custom.json").string()));
    CHECK(input->ButtonLabel(toy::GameButton::A) == "C / B");
    CHECK(input->ButtonLabel(toy::GameButton::B) == "X");
    CHECK(input->ButtonLabel(toy::GameButton::Y).empty());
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

void InteractionSelection()
{
    toy::Application app;
    Body player(app), first(app), second(app);
    first.SetPosition(Vector3{3, 0, 0});
    second.SetPosition(Vector3{0, 0, -3});
    auto* trigger = first.CreateEventTrigger({.eventID = "Open", .once = true});
    InteractionList items;
    int selected = 0;
    items.Add(first, {.radius = 3, .prompt = "Open", .available = [trigger] { return trigger->CanFire(); },
                      .onInteract = [&] { CHECK(trigger->Fire()); selected = 1; }});
    items.Add(second, {.radius = 3, .prompt = "Talk", .onInteract = [&] { selected = 2; }});
    CHECK(!items.Find(nullptr));
    CHECK(items.Find(&player)->prompt == "Open"); // 境界を含み、同距離なら登録順
    second.SetPosition(Vector3{0, 0, -1});
    CHECK(items.Find(&player)->prompt == "Talk");
    CHECK(items.TryInteract(&player) && selected == 2);
    second.SetPosition(Vector3{0, 0, -3});
    trigger->SetEnabled(false);
    CHECK(items.Find(&player)->prompt == "Talk");
    trigger->SetEnabled(true);
    CHECK(items.TryInteract(&player) && selected == 1);
    CHECK(items.Find(&player)->prompt == "Talk");
    second.defeated = true;
    CHECK(!items.TryInteract(&player));
    second.defeated = false;
    player.defeated = true;
    CHECK(!items.Find(&player));
    player.defeated = false;
    second.SetPosition(Vector3{0, 0, -4});
    CHECK(!items.Find(&player));
    {
        Body transient(app);
        items.Add(transient, {.prompt = "Temporary", .onInteract = [] {}});
        CHECK(items.Find(&player)->prompt == "Temporary");
    }
    CHECK(!items.TryInteract(&player));
    second.SetPosition(Vector3::Zero);
    second.Despawn();
    CHECK(!items.Find(&player));
}

void ManagedPlayer()
{
    struct Recorder : IBehavior
    {
        std::string& log;
        char id;
        Recorder(std::string& log, char id) : log(log), id(id) {}
        void OnInput(Prefab&, const toy::InputState&) override { log += 'I'; }
        void OnUpdate(Prefab&, float) override { log += id; }
    };
    struct Room : IScene
    {
        std::string log;
        TargetHandle player, npc;
        Cooldown effect;
        bool ready = true;
        using IScene::ProcessPlayerInput;
        using IScene::CurrentInteraction;
        void SpawnCharacters() override
        {
            CHECK(!SetPlayer(std::unique_ptr<Agent<Body>>{}));
            auto* body = SetPlayer(std::make_unique<Agent<Body>>(GetApp(), std::make_unique<Recorder>(log, 'P')));
            CHECK(body);
            player = body->GetTargetHandle();
            CHECK(!SetPlayer(std::make_unique<Agent<Body>>(GetApp(), nullptr)));
        }
        void DefineWorld() override
        {
            RegisterNPC("Guide", [this](toy::Application* app, const Vector3&, Prefab* target) {
                CHECK(target && target == player.Resolve());
                auto guide = std::make_unique<Agent<Body>>(app, std::make_unique<Recorder>(log, 'N'));
                npc = guide->GetBody().GetTargetHandle();
                RegisterInteraction(guide->GetBody(), {
                    .prompt = "Talk", .available = [this] { return ready; },
                    .onInteract = [this] { log += 'T'; }
                });
                return guide;
            });
        }
        void DefineUI() override
        {
            const ScenePlacement placement{.type = "Guide", .position = Vector3(1, 0, 0)};
            NPCs().at("Guide")(placement);
        }
        void Update(float dt) override { log += 'S'; effect.Update(dt); }
        void UnloadScene() override
        {
            CHECK(!player.Resolve() && !npc.Resolve() && !CurrentInteraction());
        }
    };
    toy::Application app;
    // 従来の登録では所有も入力・更新もゲーム側に残る。
    struct Borrowed : IScene
    {
        using IScene::SetCharacterPlayer;
        using IScene::SetPlayer;
    } borrowed;
    std::string log;
    Agent<Body> external(&app, std::make_unique<Recorder>(log, 'P'));
    borrowed.Init({&app});
    borrowed.SetCharacterPlayer(external.GetBody());
    CHECK(!borrowed.SetPlayer(std::make_unique<Agent<Body>>(&app, nullptr)));
    borrowed.ProcessInput({});
    borrowed.Tick(.1f);
    borrowed.Unload();
    CHECK(log.empty() && external.GetBody().GetTargetHandle().Resolve());

    GameFlow flow(&app);
    Room* room = nullptr;
    auto create = [&] {
        auto scene = std::make_unique<Room>();
        room = scene.get();
        return scene;
    };
    CHECK(flow.RegisterScene("Field", create));
    CHECK(flow.RegisterScene("Snow", create));
    CHECK(flow.RegisterScene<IScene>("Title"));
    CHECK(flow.SetInitialScene("Field"));
    flow.Update(2.f);
    const toy::InputState input{};
    flow.ProcessInput(input);
    flow.Update(.1f);
    CHECK(room->log == "IPSN"); // 入力、プレイヤー、シーン、NPC が各1回
    CHECK(room->CurrentInteraction()->prompt == "Talk");
    room->ProcessPlayerInput(input, true);
    CHECK(room->log == "IPSNT"); // 会話開始時はジャンプに流さない
    room->ready = false;
    CHECK(!room->CurrentInteraction());
    room->ProcessPlayerInput(input, true);
    CHECK(room->log == "IPSNTI");
    room->effect.Start(1.5f);
    toy::UIScreen pause(&app);
    pause.SetPausesGame(true);
    pause.PushToUIStack();
    flow.ProcessInput(input);
    flow.Update(10.f);
    CHECK(room->log == "IPSNTI");
    CHECK(room->effect.IsActive() && room->effect.Progress() == 0);
    pause.RemoveFromUIStack();
    flow.Update(.75f);
    CHECK(room->effect.Progress() == .5f);

    auto change = [&](const char* name) {
        CHECK(flow.RequestChange(name));
        for (int i = 0; i < 5; ++i) flow.Update(2.f);
    };
    for (const char* name : {"Snow", "Field"})
    {
        const auto previous = room->player;
        change(name);
        CHECK(!previous.Resolve() && room->player.Resolve());
        room->log.clear();
        flow.ProcessInput(input);
        flow.Update(.1f);
        CHECK(room->log == "IPSN");
    }
    const auto dead = room->player;
    static_cast<Body*>(dead.Resolve())->defeated = true;
    CHECK(!room->CurrentInteraction());
    change("Title");
    CHECK(!dead.Resolve());
    change("Field");
    CHECK(room->CurrentInteraction());
    flow.Shutdown();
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

void CameraTransitionPath()
{
    auto eyeAt = [](Matrix4 view) {
        view.Invert();
        return view.GetTranslation();
    };
    auto same = [](const Matrix4& a, const Matrix4& b, float tolerance) {
        for (int row = 0; row < 4; ++row)
            for (int col = 0; col < 4; ++col)
                CHECK(std::abs(a.mat[row][col] - b.mat[row][col]) <= tolerance);
    };
    const auto start = Matrix4::CreateLookAt(Vector3(0, 0, -8), Vector3::Zero, Vector3::UnitY);
    const Vector3 eye(4, 2, 0);
    const toy::CameraTransition path(start, eye, Vector3::Zero);
    same(path.ViewAt(-1.f), start, 0.f);
    same(path.ViewAt(0.f), start, 0.f);
    same(path.ViewAt(1.f), Matrix4::CreateLookAt(eye, Vector3::Zero, Vector3::UnitY), .00001f);
    same(path.ViewAt(2.f), path.ViewAt(1.f), 0.f);
    const auto middle = eyeAt(path.ViewAt(.5f));
    const float diagonal = 6.f / std::sqrt(2.f);
    CHECK((middle - Vector3(diagonal, 1, -diagonal)).Length() < .0001f);

    // ±180 度をまたぐ場合、背後を大回りせず -Z 側を通る。
    const auto nearPi = Matrix4::CreateLookAt(Vector3(.1f, 0, -5), Vector3::Zero, Vector3::UnitY);
    const toy::CameraTransition across(nearPi, Vector3(-.1f, 0, -5), Vector3::Zero);
    CHECK(eyeAt(across.ViewAt(.5f)).z < -4.99f);

    // 鉛直方向を含む経路で、ビューの各軸が正規直交していることを確認する。
    const auto above = Matrix4::CreateLookAt(Vector3(0, 5, 0), Vector3::Zero, Vector3::UnitZ);
    for (float x : {0.f, .0000001f, .001f})
    {
        const toy::CameraTransition vertical(above, Vector3(x, -5, 0), Vector3::Zero);
        for (float t : {0.f, .25f, .5f, .75f, 1.f})
        {
            auto view = vertical.ViewAt(t);
            auto world = view;
            world.Invert();
            same(view * world, Matrix4::Identity, .0001f);
            CHECK(std::abs(Vector3::Dot(world.GetXAxis(), world.GetZAxis())) < .0001f);
        }
    }
}

void TemporaryCameraView()
{
    struct Camera : toy::CameraComponent
    {
        using CameraComponent::CameraComponent;
        int updates = 0, activations = 0;
        void UpdateCamera(float) override { ++updates; }
        void OnActivated(const Vector3&, const Vector3&) override { ++activations; }
    };
    using State = toy::CameraManager::ViewState;
    toy::Application app;
    toy::GLRenderer renderer;
    auto& manager = *app.GetCameraManager();
    const auto start = Matrix4::CreateLookAt(Vector3(0, 1, -8), Vector3::Zero, Vector3::UnitY);
    renderer.SetViewMatrix(start);
    auto restored = [&] {
        const auto view = renderer.GetViewMatrix();
        for (int i = 0; i < 4; ++i)
            for (int j = 0; j < 4; ++j)
                CHECK(view.mat[i][j] == start.mat[i][j]);
    };
    auto begin = [&](float seconds) {
        return manager.BeginTemporaryView(renderer, Vector3(4, 2, 0), Vector3::Zero, seconds);
    };
    toy::CameraManager::ViewID last;
    {
        toy::Actor actor(&app);
        auto* camera = actor.CreateComponent<Camera>();
        manager.SetActiveCamera(camera);
        const auto id = begin(1.f);
        CHECK(id && !begin(1.f));
        camera->Update(.1f);
        CHECK(camera->updates == 0 && manager.GetActiveCamera() == camera);
        CHECK(manager.UpdateTemporaryView(renderer, id, .5f) == State::Moving);
        CHECK(manager.TemporaryViewWeight(id) == .5f);
        CHECK(manager.ReturnTemporaryView(id, .5f));
        CHECK(!manager.ReturnTemporaryView(id, .5f));
        CHECK(manager.UpdateTemporaryView(renderer, id, .25f) == State::Returning);
        CHECK(manager.TemporaryViewWeight(id) == .25f);
        CHECK(manager.UpdateTemporaryView(renderer, id, .25f) == State::Restored);
        CHECK(manager.UpdateTemporaryView(renderer, id, 1.f) == State::Inactive);
        restored();
        camera->Update(.1f);
        CHECK(camera->updates == 1 && camera->activations == 1);

        const auto second = begin(0.f);
        CHECK(second && second != id && !manager.CancelTemporaryView(renderer, id));
        CHECK(manager.UpdateTemporaryView(renderer, second, 0.f) == State::Holding);
        CHECK((renderer.GetCameraPosition() - Vector3(4, 2, 0)).Length() < .0001f);
        CHECK(manager.ReturnTemporaryView(second, 1.f));
        CHECK(manager.CancelTemporaryView(renderer, second));
        CHECK(manager.UpdateTemporaryView(renderer, second, 2.f) == State::Inactive);
        restored();
        const auto cut = begin(1.f);
        const Vector3 eye(2, 3, -2);
        CHECK(!manager.RetargetTemporaryView(renderer, second, eye, Vector3::Zero, 0.f));
        CHECK(manager.RetargetTemporaryView(renderer, cut, eye, Vector3::Zero, 0.f));
        CHECK((renderer.GetCameraPosition() - eye).Length() < .0001f);
        CHECK(manager.RetargetTemporaryView(renderer, cut, Vector3(4, 1, 2), Vector3::Zero, 1.f));
        CHECK(manager.UpdateTemporaryView(renderer, cut, .5f) == State::Moving);
        const auto midway = renderer.GetCameraPosition();
        CHECK((midway - eye).Length() > .1f);
        CHECK(manager.ReturnTemporaryView(cut, .5f));
        CHECK(!manager.RetargetTemporaryView(renderer, cut, eye, Vector3::Zero, 0.f));
        CHECK(manager.UpdateTemporaryView(renderer, cut, 0.f) == State::Returning);
        CHECK((renderer.GetCameraPosition() - midway).Length() < .0001f);
        CHECK(manager.UpdateTemporaryView(renderer, cut, .5f) == State::Restored);
        restored();
        last = begin(.5f);
    }
    CHECK(!manager.GetActiveCamera());
    CHECK(manager.UpdateTemporaryView(renderer, last, 1.f) == State::Holding);
    CHECK(manager.ReturnTemporaryView(last, 0.f));
    CHECK(manager.UpdateTemporaryView(renderer, last, 0.f) == State::Restored);
    CHECK(!manager.HasTemporaryView());
    restored();
}

void DialogueShotLifecycle()
{
    toy::Application app;
    toy::GLRenderer renderer;
    renderer.SetViewMatrix(Matrix4::CreateLookAt(Vector3(0, 2, -8), Vector3::Zero, Vector3::UnitY));
    Body first(app), bystander(app);
    first.SetPosition(Vector3(-1, 0, 0));
    const auto original = first.GetForward();
    DialogueShot shot(&app, &renderer);
    int completed = 0;
    {
        Body second(app);
        second.SetPosition(Vector3(1, 1, 0));
        CHECK(!shot.Begin(first, first));
        CHECK(shot.Begin(first, second));
        CHECK(!shot.Begin(first, second));
        CHECK(shot.IsPlaying() && app.GetUIStack()->IsGamePaused());
        CHECK(app.GetUIStack()->ProcessInput(toy::InputState{}));
        shot.UpdateActor(.3f);
        CHECK(Vector3::Dot(first.GetForward(), Vector3::UnitX) > .999f);
        CHECK(Vector3::Dot(second.GetForward(), Vector3::UnitX) < -.999f);
        shot.UpdateActor(.3f);
        const float beforeHold = first.pausedIdleTime;
        shot.UpdateActor(.25f);
        CHECK(beforeHold > 0.f && first.pausedIdleTime > beforeHold);
        CHECK(second.pausedIdleTime == first.pausedIdleTime && bystander.pausedIdleTime == 0.f);
        shot.Return([&] {
            CHECK(!shot.IsPlaying() && !app.GetUIStack()->IsGamePaused());
            CHECK(!app.GetCameraManager()->HasTemporaryView());
            ++completed;
        });
        shot.UpdateActor(.3f);
        CHECK(shot.IsPlaying() && completed == 0);
        shot.UpdateActor(.3f);
        const float afterReturn = first.pausedIdleTime;
        shot.UpdateActor(.3f);
        CHECK(first.pausedIdleTime == afterReturn);
        CHECK(completed == 1 && first.GetForward() == original);

        CHECK(shot.Begin(first, second, {.duration = 0.f}));
        CHECK(Vector3::Dot(first.GetForward(), Vector3::UnitX) > .999f);
        shot.Cancel();
        CHECK(!shot.IsPlaying() && first.GetForward() == original);
        CHECK(shot.Begin(first, second));
        shot.UpdateActor(.1f);
        shot.Return([&] { ++completed; });
    }
    // 復帰途中に片方が破棄されても、生存中の相手とカメラを戻せる。
    shot.Cancel();
    shot.UpdateActor(1.f);
    CHECK(first.GetForward() == original && completed == 1);
    CHECK(!app.GetCameraManager()->HasTemporaryView());
    CHECK(!app.GetUIStack()->ProcessInput(toy::InputState{}));
}

void DialoguePlayback()
{
    toy::Application app;
    toy::GLRenderer renderer;
    renderer.SetViewMatrix(Matrix4::CreateLookAt(Vector3(0, 2, -8), Vector3::Zero, Vector3::UnitY));
    IScene scene;
    DialogueShot shot(&app, &renderer);
    Body hero(app), master(app);
    hero.SetPosition(Vector3(-1, 0, 0));
    const DialogueActor first{"Hero", hero.GetTargetHandle()}, second{"Master", master.GetTargetHandle()};
    const auto assets = std::filesystem::path(__FILE__).parent_path() / "fixtures/Dialogue";

    // 画面だけを差し替え、実際のシナリオ、カメラと UIStack を進める。
    ScenarioPlayer::Decide decide;
    std::vector<std::string> lines, signals;
    bool fail = false;
    DialogueController::Display display{
        [&](const ScenarioLine& line, ScenarioPlayer::Decide next) {
            lines.push_back(line.text);
            decide = std::move(next);
            if (fail) throw std::runtime_error("display failed");
        },
        [&] { if (decide) decide(0); }, // MessageBoxActor::Close も通常行を決定する
        false};
    auto restored = [&] {
        CHECK(!shot.IsPlaying() && !app.GetUIStack()->IsGamePaused());
        CHECK(!app.GetCameraManager()->HasTemporaryView());
    };
    auto done = [&](const std::string& signal) {
        restored();
        signals.push_back(signal);
    };
    DialogueController intro(scene, shot, display, assets);
    CHECK(!intro.Play("Missing", first, second, done));
    CHECK(!intro.Play("Intro", first, {"Missing", {}}, done));
    CHECK(!intro.Play("Talk", first, second, done));
    restored();
    CHECK(intro.Play("Intro", first, second, done, {.duration = 1.f}));
    CHECK(!intro.Play("Intro", first, second, done));
    CHECK(app.GetUIStack()->IsGamePaused() && lines.back() == "Start");
    shot.UpdateActor(1.f);
    decide(0);
    decide(0);
    shot.UpdateActor(.5f);
    CHECK(signals.empty() && intro.IsPlaying());
    shot.UpdateActor(.5f);
    CHECK(signals.size() == 1 && signals.back() == "GoField");

    display.choices = true;
    DialogueController field(scene, shot, display, assets);
    CHECK(field.Play("Talk", first, second, done));
    const auto stale = decide;
    const auto count = lines.size();
    field.Cancel();
    restored();
    CHECK(lines.size() == count);
    CHECK(field.Play("Talk", first, second, done));
    stale(0);
    CHECK(lines.back() == "Hello");
    auto advance = decide;
    advance(0);
    advance(0);
    CHECK(lines.back() == "Travel?" && lines.size() == count + 2);
    shot.UpdateActor(1.f);
    decide(1);
    shot.UpdateActor(1.f);
    CHECK(signals.size() == 2 && signals.back() == "GoSnow");

    CHECK(field.Play("Intro", first, second, done));
    shot.UpdateActor(1.f);
    decide(0);
    field.Cancel();
    shot.UpdateActor(1.f);
    restored();
    CHECK(signals.size() == 2);
    CHECK(field.Play("Talk", first, second, done));
    advance = decide;
    advance(0);
    CHECK(lines.back() == "Travel?");
    field.Cancel();
    decide(1);
    restored();
    CHECK(signals.size() == 2);

    fail = true;
    CHECK(!field.Play("Intro", first, second, done));
    restored();
    CHECK(signals.size() == 2);
}

void CameraWallCollision()
{
    toy::Application app;
    toy::Actor player(&app), obstacle(&app);
    auto* follow = player.CreateComponent<toy::FollowCameraComponent>();
    auto* wall = obstacle.CreateComponent<toy::ColliderComponent>();
    wall->SetFlags(toy::C_WALL);
    wall->SetEnabled(true);
    const auto box = wall->GetBoundingVolume()->GetOBB();
    box->radius = Vector3(3, 10, 0.5f);
    box->axisX = Vector3::UnitX;
    box->axisY = Vector3::UnitY;
    box->axisZ = Vector3::UnitZ;

    CHECK(!follow->IsWallCollisionEnabled());
    box->pos = Vector3(0, 0, -4);
    follow->SnapToIdeal();
    follow->UpdateCamera(1.0f / 60);
    CHECK(follow->GetCameraPosition() == Vector3(0, 4, -10));
    follow->SetWallCollisionEnabled(true);

    // 前方の注視点と本体の間にある壁では視点を移動しない。
    box->pos = Vector3(0, 0, 5);
    follow->SnapToIdeal();
    const auto ideal = follow->GetCameraPosition();
    CHECK(ideal == Vector3(0, 4, -10));
    const auto target = follow->GetCameraTarget();

    box->pos.z = -4;
    follow->SnapToIdeal();
    CHECK(follow->GetCameraPosition().z > -3.5f && follow->GetCameraPosition().z < 0);
    const auto snapped = follow->GetCameraPosition();
    follow->OnActivated(ideal, target);
    for (int i = 0; i < 60; ++i)
    {
        follow->UpdateCamera(1.0f / 60);
        CHECK(follow->GetCameraPosition().z > -3.5f && follow->GetCameraPosition().z < 0);
        CHECK(follow->GetCameraTarget() == target);
        CHECK((follow->GetCameraPosition() - snapped).Length() < 0.01f);
    }

    const auto blocked = follow->GetCameraPosition();
    wall->SetEnabled(false);
    follow->UpdateCamera(1.0f / 60);
    CHECK(follow->GetCameraPosition().z < blocked.z && follow->GetCameraPosition().z > ideal.z);
    for (int i = 0; i < 120; ++i) follow->UpdateCamera(1.0f / 60);
    CHECK((follow->GetCameraPosition() - ideal).Length() < 0.001f);

    // 近距離でも壁の向こうに出ない。床だけのコライダーは対象外。
    wall->SetEnabled(true);
    box->pos.z = -0.8f;
    follow->SnapToIdeal();
    CHECK(follow->GetCameraPosition().z > -0.3f && follow->GetCameraPosition().z < 0);
    follow->SetWallCollisionEnabled(false);
    follow->SnapToIdeal();
    CHECK(follow->GetCameraPosition() == ideal);
    follow->SetWallCollisionEnabled(true);
    wall->SetFlags(toy::C_GROUND);
    follow->SnapToIdeal();
    CHECK(follow->GetCameraPosition() == ideal);

    wall->SetFlags(toy::C_WALL);
    box->pos.z = -3;
    auto* orbit = player.CreateComponent<toy::OrbitCameraComponent>();
    for (int i = 0; i < 60; ++i) orbit->UpdateCamera(1.0f / 60);
    CHECK(orbit->GetCameraPosition().z > -5 && orbit->GetCameraPosition().z < 0);
    CHECK(std::isfinite(orbit->GetCameraPosition().y));
    CHECK(orbit->IsWallCollisionEnabled());
    orbit->SetWallCollisionEnabled(false);
    for (int i = 0; i < 120; ++i) orbit->UpdateCamera(1.0f / 60);
    CHECK(orbit->GetCameraPosition().z < -5);
    orbit->SetWallCollisionEnabled(true);
    for (int i = 0; i < 60; ++i) orbit->UpdateCamera(1.0f / 60);
    CHECK(orbit->GetCameraPosition().z > -5);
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
    TweenTiming();
    QuitShortcut();
    GameApplicationLifecycle();
    SceneSelection();
    DeveloperModeSettings();
    ActorHandleLifetime();
    ActorFrameOrder();
    InteractionSelection();
    ManagedPlayer();
    SceneActorLifetime();
    CameraTransitionPath();
    TemporaryCameraView();
    DialogueShotLifecycle();
    DialoguePlayback();
    CameraWallCollision();
    StandaloneEffectActor();
}
} // namespace tests
