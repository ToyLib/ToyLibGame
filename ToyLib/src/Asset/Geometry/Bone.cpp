#include "Asset/Geometry/Bone.h"
#include <algorithm>
#include <array>

namespace toy {

void VertexBoneData::NormalizeWeights(float minWeightThreshold)
{
    // 並べ替えてもジョイントと重みの対応を保つ。除外した枠は ID も 0 に揃え、
    // 描画に影響しない ID の違いで頂点の共有が妨げられないようにする。
    struct Influence
    {
        unsigned int id;
        float weight;
    };

    std::array<Influence, NUM_BONES_PER_VERTEX> influences {};

    for (unsigned int i = 0; i < NUM_BONES_PER_VERTEX; ++i)
    {
        influences[i].id     = IDs[i];
        influences[i].weight = Weights[i];

        if (influences[i].weight < minWeightThreshold)
        {
            influences[i].id     = 0;
            influences[i].weight = 0.0f;
        }
    }

    std::sort(
        influences.begin(),
        influences.end(),
        [](const Influence& a, const Influence& b)
        {
            return a.weight > b.weight;
        });

    float sum = 0.0f;
    for (const auto& inf : influences)
    {
        sum += inf.weight;
    }

    if (sum > 0.0f)
    {
        const float inv = 1.0f / sum;
        for (auto& inf : influences)
        {
            inf.weight *= inv;
        }
    }

    for (unsigned int i = 0; i < NUM_BONES_PER_VERTEX; ++i)
    {
        IDs[i]     = influences[i].id;
        Weights[i] = influences[i].weight;
    }
}

} // namespace toy
