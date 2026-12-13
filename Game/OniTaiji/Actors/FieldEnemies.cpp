#include "FieldEnemies.h"
#include "SkirmisherBehaviorPresets.h"

namespace onitaiji {
namespace {

toy::kit::HumanoidDesc FieldEnemyBody(const char* model, const char* name)
{
    auto body = MakeSkirmisherBody(model, name);
    body.maxHp = 30;
    EnableSkirmisherPunch(body);
    return body;
}

} // namespace

std::unique_ptr<Skirmisher> MakeNinja(toy::Application* app, const Vector3& pos, toy::kit::Prefab* target)
{
    auto body = FieldEnemyBody("Monsters/Big/Ninja.gltf", "忍者");

    // 発見したら追跡し、視界から外れても戦闘終了距離までは追い続ける。
    SkirmisherBehaviorDesc ai;
    ai.wanderRadius = 4.0f;
    ai.combat.trigger = CombatTrigger::OnSight;
    ai.combat.disengageDistance = 37.5f;
    return MakeSkirmisher(app, pos, target, body, ai);
}

std::unique_ptr<Skirmisher> MakeBunny(toy::Application* app, const Vector3& pos, toy::kit::Prefab* target)
{
    auto body = FieldEnemyBody("Monsters/Big/Bunny.gltf", "ウサギ団");
    body.toonRender = true;
    body.contourFactor = 1.001f;

    // 普段は逃げ、被弾した個体だけが反撃する。戦闘終了後は出現位置に帰る。
    SkirmisherBehaviorDesc ai;
    ai.roaming = MakeSkirmisherFleeDesc();
    ai.combat.trigger = CombatTrigger::OnDamage;
    ai.combat.disengageDistance = 30.0f;
    return MakeSkirmisher(app, pos, target, body, ai);
}

} // namespace onitaiji
