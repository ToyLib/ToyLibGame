#include "Asset/Geometry/Bone.h"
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

} // namespace toy
