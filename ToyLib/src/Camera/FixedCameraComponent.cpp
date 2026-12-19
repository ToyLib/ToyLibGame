//======================================================================
// FixedCameraComponent.cpp
//======================================================================
#include "Camera/FixedCameraComponent.h"

#include <cmath>

namespace toy {

//======================================================================
// Constructor
//======================================================================
FixedCameraComponent::FixedCameraComponent(Actor* owner, int updateOrder)
    : CameraComponent(owner, updateOrder)
{
    // 初期値：原点から +Z 方向を見る
    mCameraPosition = Vector3::Zero;
    mCameraTarget   = Vector3::UnitZ;
}


//======================================================================
// LookAt
//======================================================================
void FixedCameraComponent::LookAt(const Vector3& eye,
                                  const Vector3& target)
{
    mCameraPosition = eye;
    mCameraTarget   = target;
}


//======================================================================
// UpdateCamera
//
//  ・セットされた位置 / 注視点から View 行列を作って登録するだけ
//======================================================================
void FixedCameraComponent::UpdateCamera(float /*deltaTime*/)
{
    SubmitPose({mCameraPosition, mCameraTarget, mUpVector});
}

} // namespace toy
