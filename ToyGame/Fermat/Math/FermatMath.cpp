#include "FermatMath.h"

#include <cmath>
#include <limits>

namespace fermat::math {
namespace {

constexpr auto MaxValue = std::numeric_limits<std::uint64_t>::max();

} // namespace

std::optional<std::uint64_t> IntPow(std::uint64_t base, unsigned exponent)
{
    if (exponent == 0)
    {
        return 1;
    }
    if (base < 2)
    {
        return base;
    }

    std::uint64_t value = 1;
    for (unsigned i = 0; i < exponent; ++i)
    {
        if (value > MaxValue / base)
        {
            return std::nullopt;
        }
        value *= base;
    }
    return value;
}

std::optional<std::uint64_t> SumOfPowers(std::uint64_t a, std::uint64_t b, unsigned exponent)
{
    const auto aPower = IntPow(a, exponent);
    const auto bPower = IntPow(b, exponent);
    if (!aPower || !bPower || *aPower > MaxValue - *bPower)
    {
        return std::nullopt;
    }
    return *aPower + *bPower;
}

std::optional<std::uint64_t> IntegerNthRoot(std::uint64_t value, unsigned exponent)
{
    if (exponent == 0)
    {
        return std::nullopt;
    }
    if (exponent == 1 || value < 2)
    {
        return value;
    }

    // n 乗が value 以下になる境界を二分探索する。積があふれる候補も上限側に除く。
    std::uint64_t lower = 1;
    std::uint64_t upper = value;
    while (lower < upper)
    {
        const auto span = upper - lower;
        const auto middle = lower + span / 2 + span % 2;
        const auto power = IntPow(middle, exponent);
        if (power && *power <= value)
        {
            lower = middle;
        }
        else
        {
            upper = middle - 1;
        }
    }
    return lower;
}

std::optional<FermatPoint> Evaluate(std::uint64_t a, std::uint64_t b, std::uint64_t c,
                                    unsigned exponent)
{
    if (a == 0 || b == 0 || c == 0 || exponent < MinExponent || exponent > MaxExponent)
    {
        return std::nullopt;
    }

    const auto sum = SumOfPowers(a, b, exponent);
    const auto cPower = IntPow(c, exponent);
    if (!sum || !cPower)
    {
        return std::nullopt;
    }

    // 完全一致は整数の累乗同士で判定し、表示に使う高さの差だけを浮動小数点で求める。
    FermatPoint point{a, b, c, 0.0, ResidualSign::Zero, *sum == *cPower};
    if (!point.exact)
    {
        const bool positive = *sum > *cPower;
        point.sign = positive ? ResidualSign::Positive : ResidualSign::Negative;
        const auto residual = positive ? *sum - *cPower : *cPower - *sum;
        const double relative = static_cast<double>(residual) / static_cast<double>(*cPower);
        if (relative < 0.5)
        {
            // 先に整数の残差を求め、log1p と expm1 で丸めによる微小な高さの差の消失を抑える。
            const double signedRelative = positive ? relative : -relative;
            point.distance = static_cast<double>(c) * std::abs(std::expm1(std::log1p(signedRelative) / exponent));
        }
        else
        {
            point.distance = CalculateDistance(static_cast<double>(c),
                CalculateIdealC(static_cast<double>(a), static_cast<double>(b), exponent));
        }
    }
    return point;
}

double CalculateIdealC(double a, double b, double exponent)
{
    return std::pow(std::pow(a, exponent) + std::pow(b, exponent), 1.0 / exponent);
}

double CalculateDistance(double c, double idealC)
{
    return std::abs(c - idealC);
}

double CalculateIntensity(double distance, double falloff)
{
    return std::exp(-falloff * distance);
}

} // namespace fermat::math
