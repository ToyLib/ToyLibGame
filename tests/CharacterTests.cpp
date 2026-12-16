#include "TestSupport.h"
#include "KitCharacter/Control/PlayerControls.h"
#include "../Game/OniTaiji/Actors/PlayerActions.h"
#include "../tools/Studio/CharacterDesigner/Project.h"
#include "../tools/Studio/CharacterDesigner/MarkerPanel.h"
#include "TestBody.h"
#include "KitBehavior/Actions/ChaseAction.h"
#include "KitCharacter/CharacterFile.h"
#include "KitCharacter/CharacterFactory.h"
#include "KitCharacter/Behavior/CombatBehavior.h"
#include "KitCharacter/Character.h"
#include "KitCharacter/CharacterCombat.h"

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

void EventTriggers()
{
    toy::Application app;
    Body player(app);
    auto* death = player.CreateEventTrigger({.eventID = "PlayerDeath", .once = true});
    int count = 0;
    death->OnTriggered().Connect([&](const EventTriggeredEvent& event)
    {
        CHECK(event.source == player.GetActor());
        CHECK(event.eventID == "PlayerDeath");
        ++count;
        CHECK(!death->Fire());
    });
    death->SetEnabled(false);
    CHECK(!death->Fire());
    death->SetEnabled(true);
    CHECK(death->Fire());
    CHECK(!death->Fire() && count == 1);
    death->Reset();
    CHECK(death->Fire() && count == 2);

    auto* repeat = player.CreateEventTrigger({.eventID = "Talk", .cooldown = 1.0f});
    CHECK(repeat->Fire());
    player.GetActor()->Update(0.5f);
    CHECK(!repeat->Fire());
    player.GetActor()->Update(0.5f);
    CHECK(repeat->Fire());
}

void MarkerEditing()
{
    character_designer::MarkerPanel panel;
    character_designer::MarkerPanel::Markers markers;
    panel.Add(markers, {0, 2.3f, 0});
    panel.Add(markers, markers.front().position);
    CHECK(panel.selected == 1 && markers.size() == 2 && panel.Valid(markers));
    CHECK(markers[1].position == markers[0].position);
    markers[1].id = markers[0].id;
    CHECK(!panel.Valid(markers));
    markers[1].id = "  ";
    CHECK(!panel.Valid(markers));
    markers[1].id = "Head";
    markers[1].position[1] = 2.5f;
    CHECK(panel.Valid(markers) && markers[0].position[1] == 2.3f);
    panel.Remove(markers);
    CHECK(panel.selected == 0 && markers.size() == 1);
    panel.Remove(markers);
    CHECK(markers.empty() && panel.selected == 0);
}

void CharacterFileFormat()
{
    using namespace toy::kit::character;
    CharacterData c;
    c.id = "Guide";
    c.model = "Guide.gltf";
    c.role = CharacterRole::NPC;
    c.hasCombat = false;
    c.appearance.toon = true;
    c.appearance.contour = 1.001f;
    CHECK(!nlohmann::json::parse(CharacterJson(c)).contains("markers"));
    c.markers.push_back({"Head", {0, 2.5f, 1}});
    const auto saved = nlohmann::json::parse(CharacterJson(c));
    const auto body = MakeCharacterDesc(ParseCharacter(saved.dump()));
    CHECK(body.toonRender && body.contourFactor == 1.001f);
    CHECK(body.markers.size() == 1 && body.markers.front().id == "Head");
    CHECK(body.markers.front().position[1] == 2.5f);
    CHECK(character_designer::CharacterCpp(c).find("c.markers.push_back") != std::string::npos);
    toy::Application app;
    Body actor(app);
    actor.SetScale(2.f);
    actor.SetPosition(Vector3(5, 1, 0));
    actor.SetRotation(Quaternion(Vector3::UnitY, Math::Pi));
    CHECK((actor.LocalToWorldPoint(Vector3(0, 2.5f, 1)) - Vector3(5, 6, -2)).Length() < .001f);
    CHECK(saved.at("version") == 8);
    CHECK(CharacterJson(ParseCharacter(saved.dump())) == CharacterJson(c));

    auto rejected = [](const nlohmann::json& data) {
        try { ParseCharacter(data.dump()); }
        catch (const std::exception&) { return true; }
        return false;
    };
    auto bad = saved;
    bad["markers"].push_back(saved.at("markers").at(0));
    CHECK(rejected(bad));
    bad = saved;
    bad["markers"][0]["id"] = " ";
    CHECK(rejected(bad));
    bad = saved;
    bad["markers"][0]["position"] = {0, 1};
    CHECK(rejected(bad));
    for (int version : {1, 2, 3, 4, 5, 6, 7, 9})
    {
        auto data = saved;
        data["version"] = version;
        CHECK(rejected(data));
    }
    for (const auto* key : {"version", "enableGroundPose", "chase", "footstepVolume", "footstepSound"})
    {
        auto data = saved;
        data.erase(key);
        CHECK(rejected(data));
    }
    auto data = saved;
    data["motions"].erase("wander");
    CHECK(rejected(data));

    c.hasCombat = true;
    for (const auto* key : {"knockback", "approachOnAttack", "maxApproach", "despawnOnDeath"})
    {
        auto combat = nlohmann::json::parse(CharacterJson(c));
        combat["combat"].erase(key);
        CHECK(rejected(combat));
    }
}

void PlayerCameraSettings()
{
    using namespace toy::kit::character;
    CharacterData player;
    player.id = "Hero";
    player.model = "Hero.gltf";
    player.role = CharacterRole::Player;
    auto json = nlohmann::json::parse(CharacterJson(player));
    json["player"].erase("orbitWallCollision");
    json["player"].erase("followWallCollision");
    const auto defaults = MakePlayerDesc(ParseCharacter(json.dump()));
    CHECK(defaults.orbitWallCollision && !defaults.followWallCollision);
    for (bool orbit : {false, true})
        for (bool follow : {false, true})
        {
            player.player.orbitWallCollision = orbit;
            player.player.followWallCollision = follow;
            const auto loaded = ParseCharacter(CharacterJson(player));
            const auto desc = MakePlayerDesc(loaded);
            CHECK(desc.orbitWallCollision == orbit && desc.followWallCollision == follow);
            const auto code = character_designer::CharacterCpp(loaded);
            CHECK((code.find("player.orbitWallCollision") != std::string::npos) == !orbit);
            CHECK((code.find("player.followWallCollision") != std::string::npos) == follow);
        }
}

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
}

void CharacterGroundPose()
{
    using namespace toy::kit::character;
    CharacterData c;
    c.id = "Slope";
    c.model = "Slope.gltf";
    c.motions.idle = 3;
    c.player.motions.idle = 7;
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
            CHECK(body.idleClip == (role == CharacterRole::NPC ? 3 : 7));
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
    }
}

void HitStopTiming()
{
    toy::kit::detail::CharacterCombat combat;
    CHECK(!combat.IsHitStopping());
    combat.StartHitStop(0.25f);
    combat.StartHitStop(0.5f);
    combat.StartHitStop(0.125f);
    CHECK(combat.ConsumeHitStop(0.25f) == 0.0f);
    CHECK(combat.IsHitStopping());
    CHECK(combat.ConsumeHitStop(0.375f) == 0.125f);
    CHECK(!combat.IsHitStopping());
    combat.StartHitStop(0.25f);
    CHECK(combat.ConsumeHitStop(0.25f) == 0.0f);
    CHECK(!combat.IsHitStopping());
}

void KnockbackMotion()
{
    toy::kit::detail::CharacterCombat combat;
    combat.StartKnockback(Vector3(0, 1, 0), 4, 1);
    CHECK(!combat.IsKnockedBack());
    combat.StartKnockback(Vector3(2, 5, 0), 4, 1);
    CHECK(combat.AdvanceKnockback(0).LengthSq() == 0);
    const auto first = combat.AdvanceKnockback(0.5f);
    CHECK(first.x == 3 && first.y == 0 && first.z == 0);
    CHECK(combat.IsKnockedBack());
    CHECK(combat.AdvanceKnockback(1).x == 1);
    CHECK(!combat.IsKnockedBack());

    combat.StartKnockback(Vector3::UnitZ, 4, 1);
    combat.StopKnockback();
    CHECK(combat.AdvanceKnockback(1).LengthSq() == 0);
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

    data["combat"]["despawnOnDeath"] = true;
    Body removed(app);
    removed.BeginDying(ParseCharacter(data.dump()).despawnOnDeath);
    removed.GetActor()->Update(1.0f);
    removed.GetActor()->Update(1.0f);
    CHECK(removed.IsDespawned() && removed.CanCollect());
}
} // namespace

void RunCharacterTests()
{
    PlayerControls();
    SpellCancellation();
    EventTriggers();
    MarkerEditing();
    CharacterFileFormat();
    PlayerCameraSettings();
    MeleeApproach();
    CharacterGroundPose();
    CharacterFootsteps();
    HitStopTiming();
    KnockbackMotion();
    AttackKnockback();
    DespawnOnDeath();
}
} // namespace tests
