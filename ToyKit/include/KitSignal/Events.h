#pragma once

#include "Utils/MathUtil.h"
#include "KitPrefab/TargetHandle.h"

namespace toy {
class Actor;
class ColliderComponent;
} // namespace toy

namespace toy::kit {

//=============================================================================
// CollisionEvent
//  Prefab のコライダーが何かと接触している「事実」を通知する（設計方針 7）。
//  接触が何を意味するか（攻撃か/障害物か等）は Game Logic が
//  other->GetFlags() を見て判断する。
//=============================================================================
struct CollisionEvent
{
    toy::ColliderComponent* other = nullptr;
};

//=============================================================================
// GroundedEvent
//  接地状態が変化した「事実」を通知する（IsGrounded の立ち上がり/立ち下がり）。
//=============================================================================
struct GroundedEvent
{
    bool grounded = false;
};

// 攻撃モーションが判定開始位置（AttackTiming::hitStart）に達した事実を一度だけ通知する。
// 飛び道具や魔法の発動タイミングに使う。
struct AttackActiveEvent
{
    int clipIndex = -1;
};

// HPが減った後に通知する。amount は実際に減ったHP。
struct DamageEvent
{
    int amount;
    int remainingHp;
    Vector3 hitDirection = Vector3::Zero; // 攻撃者から被弾者への水平単位ベクトル。方向不明ならゼロ
    TargetHandle attacker{}; // HP を減らした本人。直接の TakeDamage では空。
};

// 敵の攻撃との接触開始時に、HPの有無にかかわらず被弾側に通知する。
struct AttackReceivedEvent
{
    toy::Actor* attacker; // 通知中のみ参照
    Vector3 position;
    int attackDamage; // HPによる上限適用前の攻撃値
};

// 相手のHPを減らした攻撃側に通知する。
struct AttackHitEvent
{
    toy::Actor* target; // 通知中のみ参照
    Vector3 position;   // 両コライダーのワールドAABBの重なりの中心（近似）
    int damage;
    int remainingHp;
};

//=============================================================================
// PlayModeEvent
//  ロックオン機能の Free/Locked（ターゲットをロックしているか）モードが
//  切り替わった「事実」だけを通知する（設計方針 7）。Character はこれが
//  「カメラ切換え」を意味することを知らない——「どのカメラを有効化するか」の
//  対応付けと実行（CameraManager::SetActiveCamera）は Game Logic 側の判断・
//  責務とする。バトルの有無を問わないゲームでも通用するよう、状態名は
//  「戦闘中か」ではなく「ターゲットをロックしているか」で表す。
//=============================================================================
struct PlayModeEvent
{
    bool locked = false;
};

} // namespace toy::kit
