#include "SearchWorker.h"

#include <chrono>

namespace fermat {
namespace {

using namespace std::chrono_literals;
using Clock = std::chrono::steady_clock;
constexpr auto BatchInterval = 50ms;
constexpr std::uint64_t PairsPerBatch = 64;

} // namespace

SearchWorker::SearchWorker(unsigned exponent)
    : mEngine(exponent)
    , mThread([this](std::stop_token stop) { Run(stop); })
{
}

void SearchWorker::Reset(unsigned exponent)
{
    {
        const std::scoped_lock lock(mMutex);
        mEngine.Reset(exponent);
        mRate = 0;
        ++mRevision;
    }
    mChanged.notify_all();
}

void SearchWorker::TogglePause()
{
    {
        const std::scoped_lock lock(mMutex);
        mEngine.TogglePause();
        mRate = 0;
        ++mRevision;
    }
    mChanged.notify_all();
}

SearchSnapshot SearchWorker::GetSnapshot() const
{
    const std::scoped_lock lock(mMutex);
    auto snapshot = mEngine.GetSnapshot();
    snapshot.testsPerSecond = mRate;
    return snapshot;
}

std::vector<FermatPoint> SearchWorker::TakeDiscoveries()
{
    const std::scoped_lock lock(mMutex);
    return mEngine.TakeDiscoveries();
}

void SearchWorker::Run(std::stop_token stop)
{
    std::unique_lock lock(mMutex);
    auto sampleStarted = Clock::now();
    auto sampleTested = mEngine.GetSnapshot().tested;
    while (!stop.stop_requested())
    {
        const auto revision = mRevision;
        const auto changed = [&] { return mRevision != revision; };
        // 探索中は一定間隔でバッチを進め、停止中は操作や終了通知が来るまで待つ。
        if (mEngine.GetSnapshot().status == SearchStatus::Running)
        {
            mChanged.wait_for(lock, stop, BatchInterval, changed);
        }
        else
        {
            mChanged.wait(lock, stop, changed);
        }
        if (stop.stop_requested())
        {
            break;
        }
        // リセットや一時停止で状態が変わった場合は、探索速度の計測も仕切り直す。
        if (changed())
        {
            sampleStarted = Clock::now();
            sampleTested = mEngine.GetSnapshot().tested;
            continue;
        }

        mEngine.Advance(PairsPerBatch);
        const auto& snapshot = mEngine.GetSnapshot();
        const auto now = Clock::now();
        if (snapshot.status != SearchStatus::Running)
        {
            mRate = 0;
        }
        else if (now - sampleStarted >= 500ms)
        {
            const std::chrono::duration<double> seconds = now - sampleStarted;
            mRate = static_cast<std::uint64_t>((snapshot.tested - sampleTested) / seconds.count());
            sampleStarted = now;
            sampleTested = snapshot.tested;
        }
    }
}

} // namespace fermat
