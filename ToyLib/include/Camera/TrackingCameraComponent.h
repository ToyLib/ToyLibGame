#pragma once
#include "Camera/CameraComponent.h"
#include "Camera/CameraAirYController.h"

namespace toy {
// 追従カメラ共通の設定。補正の適用順と壁から離れるときの補間は派生側で決める。
class TrackingCameraComponent : public CameraComponent
{
public:
    void SetWallCollisionEnabled(bool enabled) { mWallCollisionEnabled = enabled; }
    bool IsWallCollisionEnabled() const { return mWallCollisionEnabled; }
    void SetFreezeYInAir(bool enabled) { mAirY.SetEnabled(enabled); }
    bool GetFreezeYInAir() const { return mAirY.IsEnabled(); }
    void SetRecoverSeconds(float target, float camera) { mAirY.SetRecoverSeconds(target, camera); }
    void SetFallAssistSeconds(float target, float camera) { mAirY.SetFallAssistSeconds(target, camera); }
    void SetFallOutOfViewThreshold(float y, float hysteresis)
    {
        mAirY.SetFallOutOfViewThreshold(y, hysteresis);
    }

protected:
    TrackingCameraComponent(Actor* owner, bool walls)
        : CameraComponent(owner), mWallCollisionEnabled(walls) {}

    CameraAirYController mAirY;
    bool mWallCollisionEnabled;
};
} // namespace toy
