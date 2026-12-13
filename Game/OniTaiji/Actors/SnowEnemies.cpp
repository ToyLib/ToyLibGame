#include "SnowEnemies.h"
#include "SkirmisherBehaviorPresets.h"

namespace onitaiji {

namespace {

toy::kit::HumanoidDesc SnowEnemyBody(const char* model, const char* name)
{
    auto body = MakeSkirmisherBody(model, name);
    body.nameYOffset = 4.2f;
    body.visionFovDeg = 90.0f;
    EnableSkirmisherPunch(body);
    return body;
}

} // namespace

std::unique_ptr<Skirmisher> MakeDino(toy::Application* app, const Vector3& pos, toy::kit::Prefab* target)
{
    auto body = SnowEnemyBody("Monsters/Big/Dino.gltf", "ディノ");
    body.maxHp = 30;
    body.visionMaxDist = 20.0f;

    // 早めにプレイヤーを発見し、攻撃後は距離を取って再接近する。
    SkirmisherBehaviorDesc ai;
    ai.combat.trigger = CombatTrigger::OnSight;
    ai.combat.disengageDistance = 40.0f;
    auto& style = ai.combat.personality;
    style.moveSpeed = 9.0f;
    style.retreatChance = 0.75f;
    style.retreatSec = 1.0f;
    return MakeSkirmisher(app, pos, target, body, ai);
}

std::unique_ptr<Skirmisher> MakeOrc(toy::Application* app, const Vector3& pos, toy::kit::Prefab* target)
{
    auto body = SnowEnemyBody("Monsters/Big/Orc.gltf", "オーク");
    body.maxHp = 50;
    body.attackDamage = 15;
    body.visionMaxDist = 15.0f;

    // 接近は遅いが、間合いに入ると退かずに圧力をかける。
    SkirmisherBehaviorDesc ai;
    ai.combat.trigger = CombatTrigger::OnSight;
    auto& style = ai.combat.personality;
    style.moveSpeed = 5.0f;
    style.attackCooldownSec = 1.6f;
    style.retreatChance = 0.15f;
    style.lowHpRetreatChance = 0.3f;
    style.strafeSpeed = 2.0f;
    return MakeSkirmisher(app, pos, target, body, ai);
}

} // namespace onitaiji
