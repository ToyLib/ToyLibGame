#pragma once

#include "Utils/MathUtil.h"

namespace toy {

// 1頂点あたり影響を持つボーン数（最大4本）
constexpr unsigned int NUM_BONES_PER_VERTEX = 4;

// glTF の JOINTS_0 と WEIGHTS_0 を同じ添字のまま受け取り、描画用に正規化する。
struct VertexBoneData
{
    unsigned int IDs[NUM_BONES_PER_VERTEX] {};     // ボーンID
    float        Weights[NUM_BONES_PER_VERTEX] {}; // 各ボーンのウェイト

    // しきい値未満の影響を除き、ID と重みの組を重みの降順に並べる。
    // 残った重みの合計を 1 に揃える。すべて 0 ならそのまま残す。
    void NormalizeWeights(float minWeightThreshold);
};

// スキンごとに保持する逆バインド行列。再生中の姿勢は各 AnimationPlayer が持つ。
struct BoneInfo
{
    Matrix4 BoneOffset { Matrix4::Identity };
};

} // namespace toy
