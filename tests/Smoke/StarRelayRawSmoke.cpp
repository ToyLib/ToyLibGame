// ランチャーを経由せず ToyLib だけでリンクし、実際の描画ループを通す。
#include "../../Game/StarRelayRaw/Entry.h"

#include "../Common/TestSupport.h"
#include "ToyLib.h"

namespace game_entry::StarRelayRaw {
struct GameplaySmoke
{
    static void Run(Application& app)
    {
        auto tick = [&] {
            constexpr float dt = 1.f / 60;
            app.UpdateGame(dt);
            app.GetActorManager()->Update(dt, app.GetUIStack()->IsGamePaused());
            app.GetActorManager()->Finalize();
        };
        auto walk = [&] {
            app.hero->SetPosition(app.hero->GetPosition() + Vector3(.1f,0,0));
            tick();
            CHECK(app.footsteps->IsPlaying());
        };
        for (int i = 0; i < 30; ++i) tick();
        CHECK(app.gravity->IsGrounded());
        walk();
        tick();
        CHECK(!app.footsteps->IsPlaying());
        walk();
        app.gravity->Jump();
        tick();
        CHECK(!app.footsteps->IsPlaying() && app.gravity->GetVelocityY() > 0);
        const auto y = app.hero->GetPosition().y;
        app.TogglePause();
        CHECK(app.pauseMenu->GetItemCount() == 2);
        tick();
        CHECK(app.hero->GetPosition().y == y);
        app.pauseMenu->Cancel();
        for (int i = 0; i < 60; ++i) tick();
        CHECK(app.gravity->IsGrounded());
        walk();
        app.TogglePause();
        CHECK(!app.footsteps->IsPlaying());
        app.pauseMenu->SetSelectedIndex(1);
        app.pauseMenu->Decide();
        CHECK(!app.GetUIStack()->IsGamePaused() && app.gravity->GetVelocityY() == 0);

        app.round.Start();
        app.round.elapsed = 25;
        tick();
        app.timeoutMenu->Cancel();
        CHECK(app.timeoutMenu->IsOpen());
        app.timeoutMenu->Decide();
        CHECK(app.round.state == Round::State::Ready);
        app.round.state = Round::State::Clear;
        tick();
        CHECK(app.clearMenu->IsOpen());
        app.clearMenu->Decide();
        CHECK(!app.GetUIStack()->IsGamePaused());
    }
};
}

int main()
{
    game_entry::StarRelayRaw::Application app;
    if (!app.Initialize()) return 1;
    game_entry::StarRelayRaw::GameplaySmoke::Run(app);
    auto timer = SDL_AddTimer(1500, [](void*, SDL_TimerID, Uint32) -> Uint32 {
        SDL_Event quit{};
        quit.type = SDL_EVENT_QUIT;
        SDL_PushEvent(&quit);
        return 0;
    }, nullptr);
    if (timer) app.RunLoop();
    app.Shutdown();
    return timer ? 0 : 1;
}
