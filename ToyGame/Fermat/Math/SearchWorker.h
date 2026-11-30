#pragma once

#include "SearchEngine.h"

#include <condition_variable>
#include <mutex>
#include <thread>

namespace fermat {

class SearchWorker
{
public:
    explicit SearchWorker(unsigned exponent);
    void Reset(unsigned exponent);
    void TogglePause();
    SearchSnapshot GetSnapshot() const;
    std::vector<FermatPoint> TakeDiscoveries();

private:
    void Run(std::stop_token stop);

    mutable std::mutex mMutex;
    std::condition_variable_any mChanged;
    SearchEngine mEngine;
    std::uint64_t mRevision = 0;
    std::uint64_t mRate = 0;
    std::jthread mThread;
};

} // namespace fermat
