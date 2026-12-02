#pragma once

#include "SearchEngine.h"

#include <condition_variable>
#include <mutex>
#include <thread>

namespace fermat {

// 探索を別スレッドで進め、描画側には進捗のコピーと発見済みの点を渡す。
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
    // 最初に破棄される位置に置き、探索状態や同期オブジェクトの破棄前にスレッドを停止する。
    std::jthread mThread;
};

} // namespace fermat
