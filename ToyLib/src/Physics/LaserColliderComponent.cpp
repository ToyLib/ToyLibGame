#include "Physics/LaserColliderComponent.h"
#include "Engine/Core/Actor.h"

namespace toy {

//------------------------------------------------------------------------------
// コンストラクタ
//------------------------------------------------------------------------------
// 判定用のレイは GetRay() で取得する。初期フラグには C_HURTBOX を設定する。
//------------------------------------------------------------------------------
LaserColliderComponent::LaserColliderComponent(Actor* a)
    : ColliderComponent(a)
{
    SetFlags(C_HURTBOX);
}

//------------------------------------------------------------------------------
// GetRay
//------------------------------------------------------------------------------
// 始点と方向は呼び出し時点の Actor から取得する。長さは Ray に含めない。
//------------------------------------------------------------------------------
Ray LaserColliderComponent::GetRay() const
{
    Vector3 start = GetOwner()->GetPosition();  // レーザーの発射点
    Vector3 dir   = GetOwner()->GetForward();   // Actor の前方方向に飛ばす
    return Ray(start, dir);
}

} // namespace toy
