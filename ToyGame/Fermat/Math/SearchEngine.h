#pragma once

#include "FermatMath.h"

#include <vector>

namespace fermat {

enum class SearchStatus { Running, Paused, LimitReached };

struct SearchSnapshot
{
    unsigned exponent = math::MinExponent;
    SearchStatus status = SearchStatus::Running;
    std::uint64_t completedRange = 0;
    std::uint64_t completedInRow = 0;
    std::uint64_t tested = 0;
    std::uint64_t exact = 0;
    std::uint64_t testsPerSecond = 0;
    std::optional<FermatPoint> closest;
};

class SearchEngine
{
public:
    explicit SearchEngine(unsigned exponent = math::MinExponent);
    void Reset(unsigned exponent);
    void TogglePause();
    void Advance(std::uint64_t pairBudget);
    const SearchSnapshot& GetSnapshot() const { return mSnapshot; }
    std::vector<FermatPoint> TakeDiscoveries();

private:
    void RecordDiscovery(const FermatPoint& point);

    SearchSnapshot mSnapshot;
    std::vector<FermatPoint> mDiscoveries;
    std::uint64_t mLimit = 0;
};

} // namespace fermat
