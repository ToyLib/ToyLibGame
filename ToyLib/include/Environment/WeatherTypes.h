// Environment/WeatherTypes.h
#pragma once

namespace toy {

//======================================================================
// 天候タイプ
//======================================================================
enum class WeatherType
{
    SIMPLE = 0,  // 最低限の空。雲/太陽/月なし。夜は星のみ
    CLEAR,       // 快晴
    CLOUDY,      // 曇り
    RAIN,        // 雨
    STORM,       // 嵐（雷雨などを含む）
    SNOW         // 雪
};

// 快晴の視程を 1 とした距離倍率。画面オーバーレイの霧量とは独立。
constexpr float WeatherFogFactor(WeatherType type)
{
    switch (type)
    {
    case WeatherType::SIMPLE: return 1.2f;
    case WeatherType::CLEAR:  return 1.f;
    case WeatherType::CLOUDY: return .8f;
    case WeatherType::RAIN:   return .6f;
    case WeatherType::STORM:  return .3f;
    case WeatherType::SNOW:   return .4f;
    }
    return 1.f;
}

//======================================================================
// 雨量や霧の濃さなど、天候を個別の効果量で表した値。
//======================================================================
struct WeatherState
{
    WeatherType type      { WeatherType::SIMPLE };
    float rainAmount      { 0.0f };
    float fogAmount       { 0.0f };
    float snowAmount      { 0.0f };
};

} // namespace toy
