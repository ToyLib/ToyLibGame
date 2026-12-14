#pragma once

#include "CombatBehaviorDesc.h"
#include "KitBehavior/FleeBehaviorDesc.h"

namespace toy::kit::character {

// 平常時の行動と戦闘開始条件はプログラムで選ぶ。NPC は待機・逃走のみ。
enum class Routine { Idle, Wander, Flee };

// 逃走パターンの距離と時間。クリップは CharacterMotions から各 Action に渡す。
inline toy::kit::FleeBehaviorDesc MakeSkirmisherFleeDesc()
{
    toy::kit::FleeBehaviorDesc desc;
    desc.loseDistance = 30.0f;
    desc.moveSpeed    = 6.0f;
    desc.stopRange    = 4.0f;
    desc.fleeDurationMax = 2.5f;
    return desc;
}

// 敵の動き方。キャラクターJSONには保存せず、生成するコードで指定する。
struct EnemyBehavior
{
    Routine routine = Routine::Idle;
    CombatTrigger trigger = CombatTrigger::None;
};

// 標準の行動で使う数値。キャラクターJSONに保存し、Character Designer で調整する。
struct CharacterBehavior
{
    float wander = 4;
    float disengage = 37.5f;
    toy::kit::FleeBehaviorDesc flee = MakeSkirmisherFleeDesc();
    CombatPersonality personality;
};

inline constexpr const char* RoutineNames[] = {"Idle", "Wander", "Flee"};
inline constexpr const char* TriggerNames[] = {"None", "OnSight", "OnDamage"};

// JSON とスライダーが同じ項目と範囲を使うようにする。
// クリップ番号は CharacterMotions を正とし、ここでは行動の調整値だけを扱う。
template<class T>
struct BehaviorParameter
{
    const char* key;
    const char* label;
    float T::* member;
    float min;
    float max;
};

inline constexpr BehaviorParameter<toy::kit::FleeBehaviorDesc> FleeParameters[] = {
    {"moveSpeed", "Flee speed", &toy::kit::FleeBehaviorDesc::moveSpeed, .1f, 20},
    {"loseDistance", "Lose distance", &toy::kit::FleeBehaviorDesc::loseDistance, 1, 120},
    {"stopRange", "Stop range", &toy::kit::FleeBehaviorDesc::stopRange, 0, 25},
    {"resumeFleeDistance", "Resume distance", &toy::kit::FleeBehaviorDesc::resumeFleeDistance, 0, 60},
    {"fleeDurationMin", "Flee min (s)", &toy::kit::FleeBehaviorDesc::fleeDurationMin, .1f, 10},
    {"fleeDurationMax", "Flee max (s)", &toy::kit::FleeBehaviorDesc::fleeDurationMax, .1f, 10},
    {"observeDurationMin", "Watch min (s)", &toy::kit::FleeBehaviorDesc::observeDurationMin, .1f, 10},
    {"observeDurationMax", "Watch max (s)", &toy::kit::FleeBehaviorDesc::observeDurationMax, .1f, 10},
};

inline constexpr BehaviorParameter<CombatPersonality> CombatParameters[] = {
    {"moveSpeed", "Chase speed", &CombatPersonality::moveSpeed, .1f, 20},
    {"attackRange", "Attack range", &CombatPersonality::attackRange, .1f, 20},
    {"attackCooldownSec", "Cooldown (s)", &CombatPersonality::attackCooldownSec, 0, 10},
    {"retreatSpeed", "Retreat speed", &CombatPersonality::retreatSpeed, .1f, 20},
    {"retreatSec", "Retreat (s)", &CombatPersonality::retreatSec, .1f, 10},
    {"observeSec", "Watch (s)", &CombatPersonality::observeSec, .1f, 10},
    {"strafeSpeed", "Strafe speed", &CombatPersonality::strafeSpeed, .1f, 20},
    {"strafeSec", "Strafe (s)", &CombatPersonality::strafeSec, .1f, 10},
    {"retreatChance", "Retreat chance", &CombatPersonality::retreatChance, 0, 1},
    {"lowHpRatio", "Low HP threshold", &CombatPersonality::lowHpRatio, 0, 1},
    {"lowHpRetreatChance", "Low HP retreat", &CombatPersonality::lowHpRetreatChance, 0, 1},
    {"strafeAfterObserveChance", "Watch to strafe", &CombatPersonality::strafeAfterObserveChance, 0, 1},
};

} // namespace toy::kit::character
