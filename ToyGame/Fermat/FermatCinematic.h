#pragma once

#include <algorithm>
#include <cstdint>
#include <string_view>

namespace fermat {

enum class CinematicPhase { Harmony, Transition, Search, Eternity };

struct CinematicFrame
{
    CinematicPhase phase;
    std::string_view title;
    unsigned exponent;
    float surfaceMorph;
    float latticeOpacity;
    float exactOpacity;
    float orbitSpeed;
    float pitch;
    float distance;
    float titleOpacity = 1.0f;
};

// 自動演出の開始からの経過ミリ秒を、表示とカメラの目標値に変換する。
inline CinematicFrame SampleCinematic(std::uint64_t elapsed)
{
    // 区間の端で変化が滑らかに始まり、滑らかに止まるように補間する。
    const auto ramp = [elapsed](std::uint64_t start, std::uint64_t end)
    {
        const float t = static_cast<float>(std::clamp(elapsed, start, end) - start) /
                        static_cast<float>(end - start);
        return t * t * (3.0f - 2.0f * t);
    };

    if (elapsed < 20'000)
    {
        const float approach = ramp(0, 20'000);
        return {CinematicPhase::Harmony, "HARMONY", 2, 0.0f, ramp(0, 5'000),
                1.0f, 0.16f, 0.42f, 94.0f - 27.0f * approach,
                0.22f + 0.78f * ramp(0, 2'500)};
    }
    // 整数探索は指数2のまま進め、表示する曲面だけを指数3へ変形させる。
    if (elapsed < 30'000)
    {
        const float morph = ramp(20'000, 30'000);
        return {CinematicPhase::Transition, "TRANSITION / SURFACE 2 TO 3", 2, morph,
                1.0f - ramp(20'000, 23'000), 1.0f - morph,
                0.16f - 0.085f * ramp(20'000, 23'000), 0.42f + 0.10f * morph, 67.0f + 5.0f * morph};
    }
    if (elapsed < 90'000)
    {
        const float drift = ramp(30'000, 90'000);
        return {CinematicPhase::Search, "SEARCH", 3, 0.0f, ramp(30'000, 32'000),
                0.0f, 0.075f + 0.055f * ramp(30'000, 34'000),
                0.52f - 0.08f * drift, 72.0f + 12.0f * drift};
    }

    const float retreat = ramp(90'000, 116'000);
    return {CinematicPhase::Eternity, "ETERNITY", 3, 0.0f, 1.0f, 0.0f,
            0.13f - 0.085f * retreat, 0.44f + 0.10f * retreat, 84.0f + 74.0f * retreat};
}

} // namespace fermat
