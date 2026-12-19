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
    using UIScreen::BeginShow;
    using UIScreen::BeginHide;
    std::function<void()> input, lost;
    int inputs{}, hidden{}, layouts{};
    void OnInput(const InputState&) override
    {
        ++inputs;
        if (input) input();
    }
    void OnFocusLost() override { if (lost) lost(); }
    void OnHidden() override { ++hidden; }
    void OnLayoutChanged(const UIRect&) override { ++layouts; }
};

void StackAndInput()
{
    Application app;
    auto& stack = *app.GetUIStack();
    Screen pause(&app), dialog(&app);
    pause.SetPausesGame(true);
    pause.PushToUIStack();
    dialog.PushToUIStack();
    CHECK(stack.IsGamePaused() && dialog.HasFocus() && !pause.HasFocus());
    dialog.input = [&] { dialog.RemoveFromUIStack(); };
    CHECK(stack.ProcessInput({}));
    CHECK(dialog.inputs == 1 && pause.inputs == 0 && pause.HasFocus());
    pause.SetModal(false);
    CHECK(!stack.ProcessInput({}) && stack.IsGamePaused());
    pause.input = [&] { dialog.PushToUIStack(); };
    CHECK(stack.ProcessInput({}));
    CHECK(dialog.inputs == 1 && dialog.HasFocus());
    stack.Clear();
    CHECK(stack.IsEmpty() && !dialog.HasFocus() && !stack.IsGamePaused());
    {
        Screen temporary(&app);
        temporary.PushToUIStack();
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
    base.PushToUIStack();
    front.PushToUIStack();
    front.input = [&] { dialog.PushToUIStack(); };
    CHECK(stack.ProcessInput({}));
    CHECK(base.inputs == 0 && dialog.inputs == 0 && dialog.HasFocus());
    dialog.DestroyActor();
    CHECK(stack.GetTop() == &front);
    front.input = {};
    CHECK(!stack.ProcessInput({}));
    CHECK(front.HasFocus() && front.inputs == 2 && base.inputs == 1);
    front.lost = [&] { stack.Clear(); };
    base.PushToUIStack();
    CHECK(stack.IsEmpty() && !base.HasFocus() && !front.HasFocus());
}

void TransitionAndLayout()
{
    Application app;
    auto* actors = app.GetActorManager();
    auto* screen = actors->Create<Screen>();
    screen->SetTransition({.duration = 1.f});
    screen->BeginShow();
    actors->Update(.5f, true);
    CHECK(screen->IsTransitioning());
    screen->BeginHide();
    actors->Update(.5f, true);
    CHECK(!screen->IsTransitioning() && screen->hidden == 1);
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
