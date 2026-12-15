#include "TestSupport.h"
#include "TestBody.h"
#include "KitBehavior/Actions/ChaseAction.h"
#include "KitCharacter/CharacterFile.h"
#include "KitCharacter/CharacterFactory.h"
#include "KitCharacter/CombatBehavior.h"
#include "KitPrefab/Character.h"
#include "KitPrefab/CharacterCombat.h"

namespace tests {
namespace {
using namespace toy::kit;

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
} // namespace

void RunCharacterTests()
{
    MeleeApproach();
    CharacterGroundPose();
    CharacterFootsteps();
    HitStopTiming();
    KnockbackMotion();
    AttackKnockback();
    DespawnOnDeath();
}
} // namespace tests
