#include "FieldEnemies.h"
#include "Ninja.h"
#include "Bunny.h"
#include "SkirmisherBehaviorPresets.h"

namespace onitaiji {
namespace {

toy::kit::HumanoidDesc FieldEnemyBody(const char* model, const char* name)
{
    auto body = MakeSkirmisherBody(model, name);
    body.maxHp = 30;
    return body;
}

toy::kit::HumanoidDesc NinjaBody()
{
    return FieldEnemyBody("Monsters/Big/Ninja.gltf", "忍者");
}

toy::kit::HumanoidDesc BunnyBody()
{
    auto body = FieldEnemyBody("Monsters/Big/Bunny.gltf", "ウサギ団");
    body.toonRender = true;
    body.contourFactor = 1.001f;
    return body;
}

} // namespace

std::unique_ptr<Skirmisher> MakeNinja(toy::Application* app, const Vector3& pos, toy::kit::Prefab* target)
{
    auto body = NinjaBody();
    EnableSkirmisherPunch(body);

    // 発見したら追跡し、視界から外れても戦闘終了距離までは追い続ける。
    SkirmisherBehaviorDesc ai;
    ai.combat.trigger = CombatTrigger::OnSight;
    ai.combat.disengageDistance = 37.5f;
    return MakeSkirmisher(app, pos, target, body, ai);
}

std::unique_ptr<Skirmisher> MakeBunny(toy::Application* app, const Vector3& pos, toy::kit::Prefab* target)
{
    auto body = BunnyBody();
    EnableSkirmisherPunch(body);

    // 普段は逃げ、被弾した個体だけが反撃する。戦闘終了後は出現位置に帰る。
    SkirmisherBehaviorDesc ai;
    ai.roaming = MakeSkirmisherFleeDesc();
    ai.combat.trigger = CombatTrigger::OnDamage;
    ai.combat.disengageDistance = 30.0f;
    return MakeSkirmisher(app, pos, target, body, ai);
}

// 従来の行動指定にも対応する。追跡のみ・逃走のみの場合は攻撃判定を作らない。
std::unique_ptr<Skirmisher> MakeNinja(toy::Application* app, const Vector3& pos, toy::kit::Prefab* target,
                                     NinjaBehaviorType type)
{
    if (type == NinjaBehaviorType::ChaseAttack) return MakeNinja(app, pos, target);
    if (type == NinjaBehaviorType::Chase)
        return MakeSkirmisher(app, pos, target, NinjaBody(), MakeSkirmisherChaseDesc());

    SkirmisherBehaviorDesc ai;
    ai.roaming = MakeSkirmisherFleeDesc();
    return MakeSkirmisher(app, pos, target, NinjaBody(), ai);
}

std::unique_ptr<Skirmisher> MakeBunny(toy::Application* app, const Vector3& pos, toy::kit::Prefab* target,
                                     BunnyBehaviorType type)
{
    if (type == BunnyBehaviorType::Chase)
        return MakeSkirmisher(app, pos, target, BunnyBody(), MakeSkirmisherChaseDesc());
    return MakeBunny(app, pos, target);
}

} // namespace onitaiji
