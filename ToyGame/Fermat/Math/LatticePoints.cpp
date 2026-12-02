#include "LatticePoints.h"

#include <utility>

namespace fermat {

std::vector<FermatPoint> CollectNearSurfacePoints(unsigned exponent)
{
    std::vector<FermatPoint> points;
    if (exponent < math::MinExponent || exponent > math::MaxExponent)
    {
        return points;
    }

    // a と b を交換しても式は同じなので、a <= b の側で評価してから表示用に対称点を足す。
    for (std::uint64_t b = 1; b <= DisplayRange; ++b)
    {
        for (std::uint64_t a = 1; a <= b; ++a)
        {
            const auto sum = math::SumOfPowers(a, b, exponent);
            if (!sum)
            {
                continue;
            }
            const auto lower = math::IntegerNthRoot(*sum, exponent);
            if (!lower || *lower > DisplayRange)
            {
                continue;
            }
            // 理論上の高さの切り下げと、その次の整数だけを調べる。
            for (auto c = *lower; c <= *lower + 1 && c <= DisplayRange; ++c)
            {
                const auto point = math::Evaluate(a, b, c, exponent);
                if (!point || (!point->exact && point->distance > NearSurfaceDistance))
                {
                    continue;
                }
                points.push_back(*point);
                if (a != b)
                {
                    auto mirrored = *point;
                    std::swap(mirrored.a, mirrored.b);
                    points.push_back(mirrored);
                }
            }
        }
    }
    return points;
}

std::vector<FermatPoint> CollectAllLatticePoints(unsigned exponent)
{
    std::vector<FermatPoint> points;
    if (exponent < math::MinExponent || exponent > math::MaxExponent)
    {
        return points;
    }

    points.reserve(DisplayRange * DisplayRange * DisplayRange);
    for (std::uint64_t a = 1; a <= DisplayRange; ++a)
    {
        for (std::uint64_t b = 1; b <= DisplayRange; ++b)
        {
            for (std::uint64_t c = 1; c <= DisplayRange; ++c)
            {
                if (const auto point = math::Evaluate(a, b, c, exponent))
                {
                    points.push_back(*point);
                }
            }
        }
    }
    return points;
}

} // namespace fermat
