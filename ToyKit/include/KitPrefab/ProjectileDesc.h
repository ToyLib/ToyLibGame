#pragma once

#include "Physics/Knockback.h"
#include "Graphics/Effect/ParticleDesc.h"
#include "Utils/MathUtil.h"

#include <cstdint>
#include <optional>
#include <string>

namespace toy::kit {

//=============================================================================
// ProjectileDesc
//  Projectile Prefab の構築情報（設計方針 5/16）。
//  弾・魔法・飛翔物・一時エフェクトなど「パーティクル+ライトで一定時間だけ
//  存在する」ものの見た目と寿命を表す。動き方（直進・螺旋等）はゲーム固有の
//  意味づけなので Game Logic 側が Interface（SetPosition 等）越しに行う。
//=============================================================================
struct ProjectileDesc
{
    // パーティクル
    std::string particleTexture;
    std::string particleConfigPath; // ParticleComponent::InitFromFile に渡すJSON
    std::optional<toy::ParticleDesc> particle; // コードで直接指定する場合。指定時は JSON より優先

    // ライト
    Vector3 lightColor = Vector3::One;

    // 寿命（秒）。経過したら IsExpired() が true になる。
    // 実際に破棄するかどうか（Scene側で回収するか等）は Game Logic が判断する。
    float lifeTime = 1.0f;

    // 当たり判定（任意）。colliderHalfSize が 0 なら当たり判定を持たない。
    // colliderFlags には発射側のチームと C_HITBOX を指定する。
    float    colliderHalfSize = 0.0f;
    uint32_t colliderFlags    = 0;
    toy::Knockback knockback;
    int      damage           = 0;
};

} // namespace toy::kit
