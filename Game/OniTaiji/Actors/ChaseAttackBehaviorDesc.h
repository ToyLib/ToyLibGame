#pragma once

namespace onitaiji {

//=============================================================================
// ChaseAttackBehaviorDesc
//  追跡・攻撃・離脱・観察を組み合わせるための設定。
//=============================================================================
struct ChaseAttackBehaviorDesc
{
    float loseDistance        = 30.0f; // 見失い判定の基準距離（XZ距離）
    float moveSpeed           = 8.0f;  // 追跡速度
    float loseRangeMultiplier = 1.5f;  // 見失い判定のヒステリシス（loseDistance * この倍率で見失う）

    float attackRange = 4.0f; // この距離まで詰めたら Attack へ移行する
                               // （小さすぎるとコライダー同士の物理的な押し返しで到達できず
                               //   永久にAttackへ移行しない。ChaseBehaviorDescのstopRangeと同程度が目安）

    // 追跡開始から攻撃を許可するまでの時間（秒）。
    float attackCooldownSec = 1.0f;
    float retreatSpeed = 6.0f;
    float retreatSec = 1.5f;
    float observeSec = 1.0f;
    float strafeSec = 0.8f;
    float strafeSpeed = 3.0f;
    int strafeAnim = 10; // Walk

    // 攻撃後の離脱確率。離脱しない場合は横移動して再接近する。
    float retreatChance = 0.55f;
    float lowHpRetreatChance = 0.90f;
    float lowHpRatio = 0.40f;
    float strafeAfterObserveChance = 0.60f;

    int idleAnim   = 0; // 索敵中/待機中に再生するアニメーションクリップ
    int chaseAnim  = 0; // 追跡中に再生するアニメーションクリップ
    int attackAnim = 0; // 攻撃時に再生するアニメーションクリップ

    float animBlendSec = 0.5f; // Idle/Chase切換え時のアニメーションブレンド時間
};

} // namespace onitaiji
