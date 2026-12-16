#include "TestSupport.h"
#include "KitCharacter/Control/PlayerControls.h"
#include "../../Game/OniTaiji/Actors/PlayerActions.h"
#include "TestBody.h"
#include "KitCharacter/Character.h"

namespace tests {
namespace {
using namespace toy::kit;

// 描画環境なしで、入力の順序と移動モーションを実際の処理に通す。
void PlayerControls()
{
    using toy::GameButton;
    using onitaiji::PlayerAction;
    using namespace toy::kit::character;
    struct Buttons
    {
        std::vector<GameButton> pressed;
        bool held = false;
        bool IsButtonPressed(GameButton b) const { return std::ranges::find(pressed, b) != pressed.end(); }
        bool IsButtonDown(GameButton b) const { return b == GameButton::L2 && held; }
    };
    struct Player
    {
        bool locked = true, stopped = false, defeated = false, once = false;
        float velocity = 0;
        int clip = -1;
        bool IsDefeated() const { return defeated; }
        bool IsMovable() const { return !stopped && !defeated; }
        bool IsHitStopping() const { return stopped; }
        bool IsPlayingAnimationOnce() const { return once; }
        bool IsMoving() const { return true; }
        bool IsTargetLocked() const { return locked; }
        float GetVerticalVelocity() const { return velocity; }
        void Jump() { velocity = 1; }
        void PlayAnimation(int id) { clip = id; }
        void PlayAnimationOnce(int id, int) { clip = id; }
        void SetAnimPlayRate(float) {}
        void ReleaseTarget() { locked = false; }
        void TryLockOnTarget() { locked = true; }
        void SelectPrevTarget() { locked = true; }
        void SelectNextTarget() { locked = true; }
    } body;
    PlayerMotions motions{.idle = 1, .run = 2, .jump = 3, .lockOnMove = 4};
    int actions = 0;
    auto action = [&] { ++actions; return true; };
    const Buttons b{{GameButton::B}}, attack{{GameButton::B}, true};
    StandardPlayerInput(body, attack, motions, [] { return false; });
    CHECK(!body.locked && body.clip == motions.run);
    body.locked = true;
    auto oni = [&](const Buttons& keys) { return onitaiji::HandlePlayerInput(body, keys, motions); };
    CHECK(oni(attack) == PlayerAction::Slash);
    CHECK(body.locked && body.clip == motions.lockOnMove);
    CHECK(oni({{GameButton::B, GameButton::X, GameButton::Y}, true}) == PlayerAction::Heal);
    CHECK(oni({{GameButton::B, GameButton::Y}, true}) == PlayerAction::Slash);
    CHECK(oni({{GameButton::Y}, true}) == PlayerAction::Fire);
    CHECK(oni({{GameButton::Y}}) == PlayerAction::None);
    body.stopped = true;
    CHECK(oni(attack) == PlayerAction::None);
    CHECK(body.locked && actions == 0);
    CHECK(oni(b) == PlayerAction::None);
    CHECK(!body.locked);
    body.locked = true;
    StandardPlayerInput(body, b, motions, action);
    CHECK(!body.locked && actions == 0);
    body.stopped = false;
    StandardPlayerInput(body, Buttons{{GameButton::R1, GameButton::A}}, motions, action);
    CHECK(body.locked && body.clip == motions.jump && actions == 0);
    body.velocity = 0;
    StandardPlayerInput(body, Buttons{}, motions, action);
    CHECK(actions == 1 && body.clip == motions.jump); // 独自技の開始後に移動で上書きしない
    body.defeated = true;
    CHECK(oni(attack) == PlayerAction::None);
    StandardPlayerInput(body, b, motions, action);
    CHECK(body.locked && actions == 1);
}

void SpellCancellation()
{
    using namespace onitaiji;
    SpellRequests spells;
    spells.Begin(Spell::Fire);
    spells.Cancel();
    spells.Activate(SpellRequests::FireClip);
    CHECK(!spells.TakeFire());
    spells.Begin(Spell::Heal);
    spells.Activate(SpellRequests::HealClip);
    spells.Cancel();
    CHECK(!spells.TakeHeal());
    spells.Begin(Spell::Heal);
    spells.Activate(SpellRequests::FireClip);
    CHECK(!spells.TakeFire() && !spells.TakeHeal());
    spells.Begin(Spell::Fire);
    spells.Activate(SpellRequests::FireClip);
    CHECK(spells.TakeFire() && !spells.TakeFire());
}
} // namespace

void RunOniTaijiTests()
{
    PlayerControls();
    SpellCancellation();
}
} // namespace tests
