#include "Asset/Geometry/Mesh.h"
#include "Asset/Geometry/Bone.h"
#include "Asset/Geometry/VertexArray.h"
#include "Utils/StringUtil.h"

#include <vector>
#include <memory>
#include <iostream>
#include <string>
#include <algorithm>

namespace toy {

Mesh::Mesh()
{
}

Mesh::~Mesh()
{
    Unload();
}

bool Mesh::HasNode(const std::string& name) const
{
    return std::any_of(mEvalNodes.begin(), mEvalNodes.end(),
                       [&](const EvalNode& node) { return node.name == name; });
}

namespace
{
template<class T, class Interpolate>
T Sample(const std::vector<AnimationClip::Key<T>>& keys, float seconds,
         const T& fallback, bool step, Interpolate interpolate)
{
    if (keys.empty()) return fallback;
    const auto next = std::upper_bound(keys.begin(), keys.end(), seconds,
        [](float t, const auto& key) { return t < key.seconds; });
    if (next == keys.begin()) return keys.front().value;
    if (next == keys.end()) return keys.back().value;

    const auto& prev = *(next - 1);
    if (step) return prev.value;
    const float factor = (seconds - prev.seconds) / (next->seconds - prev.seconds);
    return interpolate(prev.value, next->value, factor);
}
}

void Mesh::ComputeBoneHierarchyCached(float animationTime,
                                      int evalNodeIndex,
                                      const Matrix4& parentTransform,
                                      const AnimationClip* clip,
                                      std::vector<Matrix4>& pose)
{
    const EvalNode& node = mEvalNodes[evalNodeIndex];

    Matrix4 nodeTransformation = node.defaultTransform;

    const int channelIndex = clip ? clip->mChannelByEvalNode[evalNodeIndex] : -1;
    if (channelIndex >= 0 && static_cast<size_t>(channelIndex) < clip->mChannels.size())
    {
        const auto& channel = clip->mChannels[channelIndex];
        const float positionTime = mCancelRootTranslation && node.name == mCanselNodeName
            ? 0.0f : animationTime;
        const auto translation = Sample(channel.positions, positionTime, node.defaultPosition, channel.stepPosition, Vector3::Lerp);
        const auto rotation = Sample(channel.rotations, animationTime, node.defaultRotation, channel.stepRotation, Quaternion::Slerp);
        const auto scale = Sample(channel.scales, animationTime, node.defaultScale, channel.stepScale, Vector3::Lerp);

        // 行ベクトル規約。非等方スケールは回転・移動の前に適用する。
        nodeTransformation = Matrix4::CreateScale(scale) *
                             Matrix4::CreateFromQuaternion(rotation) *
                             Matrix4::CreateTranslation(translation);
    }

    const Matrix4 globalTransformation = nodeTransformation * parentTransform;

    for (const auto boneIndex : node.boneIndices)
    {
        pose[boneIndex] =
            mBoneInfo[boneIndex].BoneOffset *
            globalTransformation *
            mGlobalInverseTransform;
    }

    // 固定パーツの頂点はノードローカル。逆バインドを掛けず親階層と自身の動きを反映する。
    if (node.attachmentIndex >= 0)
        pose[node.attachmentIndex] = globalTransformation * mGlobalInverseTransform;

    for (int childIndex : node.children)
    {
        ComputeBoneHierarchyCached(animationTime, childIndex, globalTransformation, clip, pose);
    }
}

bool Mesh::Load(const std::string& fileName,
                AssetManager* assetManager,
                bool isRightHanded)
{
    Unload();

    const auto ext = StringUtil::ToLower(StringUtil::GetExtension(fileName));
    if (ext != "gltf" && ext != "glb")
    {
        std::cerr << "Mesh: unsupported format (expected .gltf or .glb): " << fileName << '\n';
        return false;
    }

    if (LoadGltf(fileName, *assetManager, isRightHanded)) return true;
    Unload();
    return false;
}

void Mesh::Unload()
{
    for (auto& v : mVertexArray)
    {
        if (v)
        {
            v->Unload();
        }
    }

    mVertexArray.clear();
    mSkinParts.clear();
    mAttachmentCount = 0;
    mMaterials.clear();
    mAnimationClips.clear();
    mEvalNodes.clear();
    mBoneInfo.clear();
    mBoneMapping.clear();

    mNumBones = 0;
    mRootEvalNodeIndex = -1;
    mShaderName.clear();
    mSpecPower = 1.0f;
    mGlobalInverseTransform = Matrix4::Identity;
}

std::shared_ptr<Material> Mesh::GetMaterial(size_t index)
{
    if (index < mMaterials.size())
    {
        return mMaterials[index];
    }
    return nullptr;
}

void Mesh::ComputePoseAtTime(
    float animationTime,
    const AnimationClip& clip,
    std::vector<Matrix4>& outTransforms)
{
    if (mRootEvalNodeIndex < 0 || clip.mChannelByEvalNode.size() != mEvalNodes.size())
    {
        outTransforms.clear();
        return;
    }

    const Matrix4 identity = Matrix4::Identity;
    outTransforms.resize(mNumBones + mAttachmentCount);
    ComputeBoneHierarchyCached(animationTime, mRootEvalNodeIndex, identity, &clip, outTransforms);
}

bool Mesh::BoneTransform(const std::string& name, const std::vector<Matrix4>& palette, Matrix4& out) const
{
    auto it = mBoneMapping.find(name);
    if (it == mBoneMapping.end() || it->second >= palette.size()) return false;
    // 共有メッシュの直近の姿勢ではなく、この個体のスキニング行列から逆バインドを取り除く。
    auto bind = mBoneInfo.at(it->second).BoneOffset;
    bind.Invert();
    out = bind * palette[it->second];
    return true;
}

//-------------------------------------------------------------
// ComputeBindPose
//  clip = nullptr で ComputeBoneHierarchyCached を呼ぶと
//  各ノードが node.defaultTransform（rest-pose の
//  ローカル変換）を使うため、アニメーションとは独立した
//  バインドポーズ（T-ポーズ等）が得られる。
//
//  GLB/FBX の場合「アニメ t=0 ≠ バインドポーズ」になることが
//  あるため（Blender rigify DEF-only エクスポート等）、
//  アニメ未再生時はこちらで初期姿勢を出力する。
//-------------------------------------------------------------
void Mesh::ComputeBindPose(std::vector<Matrix4>& outTransforms)
{
    if (mRootEvalNodeIndex < 0)
    {
        outTransforms.clear();
        return;
    }

    const Matrix4 identity = Matrix4::Identity;
    outTransforms.resize(mNumBones + mAttachmentCount);
    ComputeBoneHierarchyCached(0.0f, mRootEvalNodeIndex, identity, nullptr, outTransforms);
}

} // namespace toy
