#pragma once

#include "Utils/MathUtil.h"
#include <string>
#include <vector>

namespace toy {

struct AnimationClip
{
    template<class T>
    struct Key
    {
        float seconds;
        T value;
    };

    struct Channel
    {
        std::vector<Key<Vector3>> positions;
        std::vector<Key<Quaternion>> rotations;
        std::vector<Key<Vector3>> scales;
        bool stepPosition { false };
        bool stepRotation { false };
        bool stepScale { false };
    };

    std::string mName;
    float mDurationSeconds { 0.0f };
    float mStopSeconds { 0.0f }; // 非ループ再生で保持する最終姿勢の時刻
    std::vector<Channel> mChannels;
    std::vector<int> mChannelByEvalNode; // -1 は初期姿勢
};

} // namespace toy
