#pragma once

#include "Environment/SkyDomeComponent.h"
#include "Environment/WeatherTypes.h"
#include "Utils/MathUtil.h"

namespace toy {

//==============================================
// WeatherDomeComponent
//  TimeOfDaySystem の時刻と天候に合わせて空と照明を更新する。
//  描画に必要な値は GatherRenderItems() を通じてレンダラーに渡す。
//==============================================
class WeatherDomeComponent : public SkyDomeComponent
{
public:
    WeatherDomeComponent(class Actor* owner, int drawOrder = 0);

    ~WeatherDomeComponent() override;

    // 天候の反映を切り替える。時刻は Update() で TimeOfDaySystem から取得する。
    void SetWeatherEnabled(bool enabled);
    void Update(float deltaTime) override;


    // WeatherManager から次の更新で使う天候を受け取る。
    WeatherType GetWeatherType() const { return mWeatherType; }
    void SetWeatherType(WeatherType weather) { mWeatherType = weather; }

    const Vector3& GetSunDir()  const { return mSunDir; }
    const Vector3& GetMoonDir() const { return mMoonDir; }

private:
    void FillSkyPayload(SkyDomePayload& sky) const override;
    bool mWeatherEnabled { true };
    //==============================================================
    // 元の内部状態（そのまま）
    //==============================================================
    float      mTime { 0.5f };                    // 0..1
    Vector3    mSunDir  { Vector3::UnitY };
    Vector3    mMoonDir { Vector3::NegUnitY };
    WeatherType mWeatherType { WeatherType::CLEAR };

    Vector3 mRawSkyColor   { Vector3::Zero };
    Vector3 mRawCloudColor { Vector3::Zero };
    Vector3 mFogColor      { Vector3::Zero };
    float   mFogDensity    { 0.0f };

private:
    //==============================================================
    // 元の計算関数（内容は cpp にそのまま移植）
    //==============================================================
    float SmoothStep(float edge0, float edge1, float x);

    void   ApplyTime();
    void   ComputeFogFromSky(float timeOfDay);

    Vector3 GetCloudColor(float time);
    Vector3 GetSkyColor(float time);
};

} // namespace toy
