#pragma once

#include "Environment/SkyDomeComponent.h"

namespace toy {

// 星の密度・明るさと星雲の強さを調整する。rotationSpeed は背景の角速度（ラジアン毎秒）。
struct SpaceDomeSettings
{
    float starDensity    { 0.8f };
    float starBrightness { 1.2f };
    float nebulaStrength { 0.5f };
    float rotationSpeed  { 0.01f }; // radians per second
};

// 全天球の背景。シーンの時刻や照明は変更しない。
class SpaceDomeComponent final : public SkyDomeComponent
{
public:
    explicit SpaceDomeComponent(Actor* owner, int drawOrder = 0);
    void SetSettings(const SpaceDomeSettings& settings) { mSettings = settings; }
    void OnUpdate(float deltaTime) override;

private:
    void FillSkyPayload(SkyDomePayload& sky) const override;
    SpaceDomeSettings mSettings;
    float mAngle { 0 };
};

} // namespace toy
