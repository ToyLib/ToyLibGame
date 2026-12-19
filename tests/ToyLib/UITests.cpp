#include "TestSupport.h"
#include "ToyLib.h"
#include "UI/UIScreen.h"
#include "UI/UIStack.h"
#include <functional>

namespace tests {
namespace {
using namespace toy;

struct Screen : UIScreen
{
    using UIScreen::UIScreen;
    std::function<void()> input, lost;
    int inputs{}, hidden{}, layouts{};
    std::string events;
    void OnShow() override { events += '+'; }
    void OnShown() override { events += 's'; }
    void OnHide() override { events += '-'; }
    void OnInput(const InputState&) override
    {
        ++inputs;
        if (input) input();
    }
    void OnFocusLost() override { if (lost) lost(); }
    void OnHidden() override { ++hidden; events += 'h'; }
    void OnLayoutChanged(const UIRect&) override { ++layouts; }
};

void StackAndInput()
{
    Application app;
    auto& stack = *app.GetUIStack();
    Screen pause(&app), dialog(&app);
    pause.SetPausesGame(true);
    pause.Show();
    dialog.Show();
    CHECK(stack.IsGamePaused() && dialog.HasFocus() && !pause.HasFocus());
    dialog.input = [&] { dialog.Hide(); };
    CHECK(stack.ProcessInput({}));
    CHECK(dialog.inputs == 1 && pause.inputs == 0 && pause.HasFocus());
    pause.SetModal(false);
    CHECK(!stack.ProcessInput({}) && stack.IsGamePaused());
    pause.input = [&] { dialog.Show(); };
    CHECK(stack.ProcessInput({}));
    CHECK(dialog.inputs == 1 && dialog.HasFocus());
    stack.Clear();
    CHECK(stack.IsEmpty() && !dialog.HasFocus() && !stack.IsGamePaused());
    {
        Screen temporary(&app);
        temporary.Show();
    }
    CHECK(stack.IsEmpty());
}

void StackMutation()
{
    Application app;
    auto& stack = *app.GetUIStack();
    Screen base(&app), front(&app), dialog(&app);
    base.SetModal(false);
    front.SetModal(false);
    base.Show();
    front.Show();
    front.input = [&] { dialog.Show(); };
    CHECK(stack.ProcessInput({}));
    CHECK(base.inputs == 0 && dialog.inputs == 0 && dialog.HasFocus());
    dialog.DestroyActor();
    CHECK(stack.GetTop() == &front);
    front.input = {};
    CHECK(!stack.ProcessInput({}));
    CHECK(front.HasFocus() && front.inputs == 2 && base.inputs == 1);
    front.lost = [&] { stack.Clear(); };
    base.Show();
    CHECK(stack.IsEmpty() && !base.HasFocus() && !front.HasFocus());
}

void TransitionAndLayout()
{
    Application app;
    auto* actors = app.GetActorManager();
    auto* screen = actors->Create<Screen>();
    screen->SetTransition({.duration = 1.f});
    screen->Show();
    actors->Update(.5f, true);
    CHECK(screen->IsTransitioning());
    screen->Hide();
    actors->Update(.5f, true);
    CHECK(!screen->IsTransitioning() && screen->hidden == 1);
    CHECK(!screen->IsOpen() && !screen->IsVisible());
    screen->Show();
    actors->Update(.5f, true);
    screen->Hide();
    CHECK(screen->IsVisible() && !screen->IsOpen() && !screen->HasFocus());
    actors->Update(.25f, true);
    screen->Show();
    CHECK(screen->GetTransitionProgress() == .25f);
    actors->Update(.75f, true);
    CHECK(screen->GetScreenState() == UIScreenState::Visible);
    screen->SetTransition({.duration = 0.f});
    screen->Hide();
    screen->Hide();
    CHECK(screen->hidden == 2);
    screen->Show();
    CHECK(screen->IsOpen() && !screen->IsTransitioning());
    CHECK(screen->events == "+-h+-+s-h+s");
    UILayout layout;
    layout.size = Vector2(100, 50);
    layout.anchor = UIAnchor::Center;
    screen->SetLayout(layout);
    CHECK(screen->layouts == 1);
    CHECK(layout.Resolve({Vector2(10,20), Vector2(300,150)}).pos.x == 110);
    CHECK(layout.Resolve({Vector2(10,20), Vector2(500,150)}).pos.x == 210);
}
} // namespace

void RunUITests()
{
    StackAndInput();
    StackMutation();
    TransitionAndLayout();
}
} // namespace tests
