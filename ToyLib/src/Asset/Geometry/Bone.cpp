#include "Asset/Geometry/Bone.h"
#include <algorithm>
#include <array>
#include <iostream>
#include <cassert>

namespace toy {

//---------------------------------------------------------------
// VertexBoneData::AddBoneData
//   - ボーンを最大 NUM_BONES_PER_VERTEX（4本）まで登録
//   - 空いているスロットに BoneID と Weight を追加
//   - 全枠が埋まっていれば、登録済みのウェイトを維持して追加分を無視する。
//---------------------------------------------------------------
void VertexBoneData::AddBoneData(unsigned int boneID, float weight)
{
    // 空きスロットを探す
    for (unsigned int i = 0; i < NUM_BONES_PER_VERTEX; ++i)
    {
        // 空きスロットは weight = 0.0 で判定
        if (Weights[i] == 0.0f)
        {
            IDs[i]     = boneID;
            Weights[i] = weight;
            return;
        }
    }

}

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
