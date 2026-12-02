#include "SearchEngine.h"

#include <limits>
#include <utility>

namespace fermat {
namespace {

constexpr std::size_t MaxQueuedDiscoveries = 64;

} // namespace

SearchEngine::SearchEngine(unsigned exponent)
{
    Reset(exponent);
}

void SearchEngine::Reset(unsigned exponent)
{
    mSnapshot = {};
    mDiscoveries.clear();
    mSnapshot.exponent = exponent;
    mLimit = 0;
    if (exponent < math::MinExponent || exponent > math::MaxExponent)
    {
        mSnapshot.status = SearchStatus::LimitReached;
        return;
    }

    const auto maxC = *math::IntegerNthRoot(std::numeric_limits<std::uint64_t>::max(), exponent);
    const auto maxPower = *math::IntPow(maxC, exponent);
    // 行内で和が最大になるのは a == b。理論値の切り下げが maxC 未満になるように
    // b の上限を決め、隣の候補 c + 1 の累乗まで uint64_t に収める。
    mLimit = *math::IntegerNthRoot((maxPower - 1) / 2, exponent);
}

void SearchEngine::TogglePause()
{
    if (mSnapshot.status == SearchStatus::LimitReached)
    {
        return;
    }
    mSnapshot.status = mSnapshot.status == SearchStatus::Running ? SearchStatus::Paused : SearchStatus::Running;
}

std::vector<FermatPoint> SearchEngine::TakeDiscoveries()
{
    return std::exchange(mDiscoveries, {});
}

void SearchEngine::RecordDiscovery(const FermatPoint& point)
{
    if (mDiscoveries.size() == MaxQueuedDiscoveries)
    {
        mDiscoveries.erase(mDiscoveries.begin());
    }
    mDiscoveries.push_back(point);
}

void SearchEngine::Advance(std::uint64_t pairBudget)
{
    if (mSnapshot.status != SearchStatus::Running)
    {
        return;
    }

    // a と b の対称性を使い、b を1つずつ増やしながら各行の a = 1..b を調べる。
    const auto exponent = mSnapshot.exponent;
    while (pairBudget > 0 && mSnapshot.completedRange < mLimit)
    {
        const auto a = mSnapshot.completedInRow + 1;
        const auto b = mSnapshot.completedRange + 1;
        const auto sum = *math::SumOfPowers(a, b, exponent);
        const auto lower = *math::IntegerNthRoot(sum, exponent);

        // 理論上の高さの切り下げと、その次の整数を評価する。
        for (auto c = lower; c <= lower + 1; ++c)
        {
            const auto point = math::Evaluate(a, b, c, exponent);
            if (!point)
            {
                mSnapshot.status = SearchStatus::LimitReached;
                return;
            }

            ++mSnapshot.tested;
            if (point->exact)
            {
                ++mSnapshot.exact;
                RecordDiscovery(*point);
            }
            else if (!mSnapshot.closest || point->distance < mSnapshot.closest->distance)
            {
                mSnapshot.closest = point;
                RecordDiscovery(*point);
            }
        }

        ++mSnapshot.completedInRow;
        if (a == b)
        {
            ++mSnapshot.completedRange;
            mSnapshot.completedInRow = 0;
        }
        --pairBudget;
    }

    if (mSnapshot.completedRange == mLimit)
    {
        mSnapshot.status = SearchStatus::LimitReached;
    }
}

} // namespace fermat
