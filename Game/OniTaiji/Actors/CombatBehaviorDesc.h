#pragma once

namespace onitaiji {

enum class CombatTrigger { None, OnSight, OnDamage };

// 戦闘中の間合い・テンポ・行動選択。距離はXZ平面、時間は秒、確率は0～1。
struct CombatPersonality
{
    float attackRange = 4.0f;
    float moveSpeed = 8.0f;
    float attackCooldownSec = 1.0f; // 追跡開始から攻撃を許可するまで
    float retreatSpeed = 6.0f;
    float retreatSec = 1.5f;
    float observeSec = 1.0f;
    float strafeSec = 0.8f;
    float strafeSpeed = 3.0f;

    float retreatChance = 0.55f;
    float lowHpRetreatChance = 0.90f;
    float lowHpRatio = 0.40f;
    float strafeAfterObserveChance = 0.60f;
};

struct CombatBehaviorDesc
{
    CombatTrigger trigger = CombatTrigger::None;
    float disengageDistance = 30.0f;
    CombatPersonality personality;

    // Ninja / Bunny 共通のクリップ番号
    int idleAnim = 3;
    int chaseAnim = 9;
    int attackAnim = 8;
    int strafeAnim = 10;
    float animBlendSec = 0.5f;
};

} // namespace onitaiji
