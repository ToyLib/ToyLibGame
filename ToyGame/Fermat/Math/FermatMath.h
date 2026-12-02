#pragma once

#include <cstdint>
#include <optional>

namespace fermat {

enum class ResidualSign
{
    Negative = -1,
    Zero = 0,
    Positive = 1
};

struct FermatPoint
{
    std::uint64_t a;
    std::uint64_t b;
    std::uint64_t c;
    double distance; // 格子点の c と理論値の高さとの差の絶対値。
    ResidualSign sign; // 整数で計算した a^n + b^n - c^n の符号。
    bool exact;
};

namespace math {

constexpr unsigned MinExponent = 2;
constexpr unsigned MaxExponent = 8;
constexpr double DefaultFalloff = 12.0;

// 計算結果が uint64_t の範囲を超えた場合は std::nullopt を返す。
std::optional<std::uint64_t> IntPow(std::uint64_t base, unsigned exponent);
std::optional<std::uint64_t> SumOfPowers(std::uint64_t a, std::uint64_t b, unsigned exponent);

// n 乗して value 以下になる最大の整数を返す。指数0の場合は std::nullopt。
std::optional<std::uint64_t> IntegerNthRoot(std::uint64_t value, unsigned exponent);

// 正の整数座標を評価する。範囲外の指数やオーバーフローでは std::nullopt を返す。
std::optional<FermatPoint> Evaluate(std::uint64_t a, std::uint64_t b, std::uint64_t c,
                                    unsigned exponent);

// 描画用の浮動小数点計算。座標は正、指数は対応範囲内の実数を想定する。
double CalculateIdealC(double a, double b, double exponent);
double CalculateDistance(double c, double idealC);
double CalculateIntensity(double distance, double falloff = DefaultFalloff);

} // namespace math
} // namespace fermat
