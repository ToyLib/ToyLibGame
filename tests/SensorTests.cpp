#include "ToyLib.h"
#include "KitBehavior/TargetSelector.h"
#include "KitCharacter/CharacterFactory.h"
#include "KitBehavior/FleeBehavior.h"
#include "Physics/BoundingVolumeComponent.h"
#include "Physics/SensorComponent.h"
#include <iostream>
#include <optional>
#include <stdexcept>

namespace {
using namespace toy::kit;

#define CHECK(expr) do { if (!(expr)) throw std::runtime_error(#expr); } while (false)

// Application::Initialize を呼ばず、物理ワールドと Actor のみを使う。
struct Body final : Prefab
{
    explicit Body(toy::Application& app) : Prefab(&app) {}
    void SetVisible(bool) override {}
    void SetCollisionEnabled(bool) override {}
    void PlayAnimation(int, toy::AnimFlags) override {}
    void PlayAnimationBlend(int, float, toy::AnimFlags) override {}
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

    void Scan() { GetActor()->GetComponent<toy::SensorComponent>()->Update(0); }
};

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
    desc.updateTargetState = false;
    auto* sensor = eye.GetActor()->CreateComponent<SensorComponent>(desc);

    // 同一 Actor でも別 Collider のフラグは合算しない。
    split.AddCollider(1, C_BODY | C_ENEMY_TEAM);
    split.AddCollider(1, C_BODY | C_HURTBOX);
    const auto target = C_ENEMY_TEAM | C_HURTBOX;
    enemy.AddCollider(1, target);
    enemy.AddCollider(1, target | C_BODY | C_HITBOX);
    auto* valid = enemy.AddCollider(0, target | C_BODY, 8);
    eye.Scan();
    CHECK(sensor->GetHits().size() == 1 && sensor->GetHits().front().collider == valid);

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
}

void IndependentObservers()
{
    toy::Application app;
    Body player(app), ally(app), enemy(app);
    const auto flags = toy::C_ENEMY_TEAM | toy::C_HURTBOX;
    auto* collider = enemy.AddCollider(1, flags);
    ally.SetupSensor(90, 10, character::EnemyBodyFilter(), false, 3);
    player.SetupSensor(90, 10, character::MakePlayerDesc({}).visionFilter, false, 3, true);
    ally.Scan();
    CHECK(ally.CanSee(enemy) && collider->GetTargetState() == toy::TargetState::None);
    auto* attack = enemy.AddCollider(1, flags | toy::C_HITBOX);
    player.Scan();
    CHECK(player.GetSensorHits().size() == 1 && attack->GetTargetState() == toy::TargetState::None);
    CHECK(collider->GetTargetState() == toy::TargetState::Candidate);
    collider->SetTargetState(toy::TargetState::Locked);
    collider->SetEnabled(false);
    ally.Scan();
    CHECK(!ally.CanSee(enemy) && collider->GetTargetState() == toy::TargetState::Locked);
    collider->SetEnabled(true);
    ally.Scan();
    CHECK(ally.CanSee(enemy) && collider->GetTargetState() == toy::TargetState::Locked);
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
        FilterConditions();
        SensorFilterAndOcclusion();
        LegacyMask();
        Visibility();
        EnemySelection();
        PlayerTeamSelection();
        FixedTargetFlee();
        IndependentObservers();
        TargetLifetime();
    }
    catch (const std::exception& error)
    {
        std::cerr << "SensorTests failed: " << error.what() << '\n';
        return 1;
    }
}
