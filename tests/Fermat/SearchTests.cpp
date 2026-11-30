// Standalone test. Link with FermatMath.cpp, SearchEngine.cpp, and SearchWorker.cpp.
#include "../../ToyGame/Fermat/Math/SearchWorker.h"
#include "../../ToyGame/Fermat/FermatCinematic.h"

#include <algorithm>
#include <cassert>
#include <chrono>
#include <thread>

namespace {

using namespace fermat;
using namespace std::chrono_literals;

void TestSearch()
{
    SearchEngine engine(2);
    engine.Advance(10);
    auto snapshot = engine.GetSnapshot();
    assert(snapshot.tested == 20 && snapshot.completedRange == 4 && snapshot.exact == 1);
    assert(snapshot.closest && !snapshot.closest->exact && snapshot.closest->distance > 0);
    const auto discoveries = engine.TakeDiscoveries();
    assert(std::count_if(discoveries.begin(), discoveries.end(), [](const FermatPoint& point)
    {
        return point.exact && point.a == 3 && point.b == 4 && point.c == 5;
    }) == 1);
    assert(engine.TakeDiscoveries().empty());

    engine.Advance(528 - 10);
    snapshot = engine.GetSnapshot();
    assert(snapshot.completedRange == 32 && snapshot.completedInRow == 0 && snapshot.tested == 1056);
    engine.Advance(1);
    snapshot = engine.GetSnapshot();
    assert(snapshot.completedRange == 32 && snapshot.completedInRow == 1 && snapshot.tested == 1058);
    engine.TogglePause();
    engine.Advance(32);
    assert(engine.GetSnapshot().tested == 1058);
    engine.TogglePause();
    engine.Advance(32);
    assert(engine.GetSnapshot().tested == 1122 && engine.GetSnapshot().completedRange == 33);

    engine.Reset(3);
    assert(engine.TakeDiscoveries().empty());
    assert(engine.GetSnapshot().tested == 0 && !engine.GetSnapshot().closest);
    engine.Advance(528);
    snapshot = engine.GetSnapshot();
    assert(snapshot.tested == 1056 && snapshot.exact == 0 && snapshot.closest);
    const auto nearDiscoveries = engine.TakeDiscoveries();
    assert(!nearDiscoveries.empty());
    assert(std::none_of(nearDiscoveries.begin(), nearDiscoveries.end(),
        [](const FermatPoint& point) { return point.exact; }));
    assert(nearDiscoveries.back().distance == snapshot.closest->distance);

    engine.Reset(2);
    engine.Advance(25'000);
    assert(engine.GetSnapshot().exact > 64);
    assert(engine.TakeDiscoveries().size() == 64);

    engine.Reset(8);
    engine.Advance(100'000);
    snapshot = engine.GetSnapshot();
    assert(snapshot.status == SearchStatus::LimitReached);
    assert(snapshot.completedRange == 233 && snapshot.completedInRow == 0);
    assert(snapshot.tested == 233 * 234 && snapshot.exact == 0);
    engine.TogglePause();
    engine.Advance(10);
    assert(engine.GetSnapshot().status == SearchStatus::LimitReached);
    assert(engine.GetSnapshot().tested == snapshot.tested);

    const auto smallResidual = math::Evaluate(1, std::uint64_t{1} << 31, std::uint64_t{1} << 31, 2);
    assert(smallResidual && !smallResidual->exact && smallResidual->distance > 0);
}

void WaitForProgress(SearchWorker& worker, std::uint64_t previousTested)
{
    const auto deadline = std::chrono::steady_clock::now() + 3s;
    while (worker.GetSnapshot().tested <= previousTested && std::chrono::steady_clock::now() < deadline)
    {
        std::this_thread::sleep_for(5ms);
    }
    assert(worker.GetSnapshot().tested > previousTested);
}

void TestWorker()
{
    SearchWorker worker(2);
    WaitForProgress(worker, 0);
    worker.TogglePause();
    const auto paused = worker.GetSnapshot();
    assert(paused.status == SearchStatus::Paused && paused.testsPerSecond == 0);
    std::this_thread::sleep_for(120ms);
    assert(worker.GetSnapshot().tested == paused.tested);

    worker.TogglePause();
    WaitForProgress(worker, paused.tested);
    worker.Reset(3);
    const auto reset = worker.GetSnapshot();
    assert(reset.exponent == 3 && reset.status == SearchStatus::Running && reset.exact == 0);
    WaitForProgress(worker, 0);
    assert(worker.GetSnapshot().exponent == 3 && worker.GetSnapshot().exact == 0);
    const auto discoveries = worker.TakeDiscoveries();
    assert(!discoveries.empty());
    assert(std::none_of(discoveries.begin(), discoveries.end(),
        [](const FermatPoint& point) { return point.exact; }));
    worker.TogglePause();
}

void TestCinematic()
{
    const auto opening = SampleCinematic(0);
    assert(opening.phase == CinematicPhase::Harmony && opening.exponent == 2 && opening.titleOpacity < 1);
    assert(SampleCinematic(19'999).phase == CinematicPhase::Harmony);
    const auto transition = SampleCinematic(25'000);
    assert(transition.phase == CinematicPhase::Transition && transition.exponent == 2);
    assert(transition.surfaceMorph == 0.5f && transition.exactOpacity == 0.5f);
    assert(transition.latticeOpacity == 0.0f);
    const auto ideal = math::CalculateIdealC(3.0, 4.0, 2.0 + transition.surfaceMorph);
    assert(ideal < 5.0 && ideal > math::CalculateIdealC(3.0, 4.0, 3.0));
    assert(SampleCinematic(29'999).exponent == 2);

    const auto search = SampleCinematic(30'000);
    assert(search.phase == CinematicPhase::Search && search.exponent == 3 && search.exactOpacity == 0.0f);
    assert(SampleCinematic(89'999).phase == CinematicPhase::Search);
    const auto eternity = SampleCinematic(90'000);
    const auto late = SampleCinematic(900'000);
    assert(eternity.phase == CinematicPhase::Eternity && late.phase == CinematicPhase::Eternity);
    assert(late.exponent == 3 && late.distance > eternity.distance);
}

} // namespace

int main()
{
    TestSearch();
    TestWorker();
    TestCinematic();
}
