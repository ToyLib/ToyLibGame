#include "Utils/Log.h"
#include "Asset/Geometry/Mesh.h"
#include "Asset/Geometry/VertexArray.h"
#include "Utils/StringUtil.h"

#include <vector>
#include <memory>
#include <string>
#include <algorithm>
#include <utility>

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
// 移動・回転・拡縮のうち 1 成分を評価する。キーが空のときだけ初期値を使う。
// upper_bound で指定時刻より後のキーを探すため、STEP でもキー時刻ちょうどで新しい値に切り替わる。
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

// 親から子へローカル変換を累積する。子には階層上の変換をそのまま渡し、
// 逆バインドやルートの初期配置の補正はパレットへ書き出す時点でのみ適用する。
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
        // 移動キャンセル時は指定ノードの位置だけを 0 秒の値に固定し、回転と拡縮は再生を続ける。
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

    // 複数のスキンが同じノードを参照する場合、共通の姿勢にスキンごとの逆バインドを掛ける。
    for (const auto boneIndex : node.boneIndices)
    {
        pose[boneIndex] =
            mInverseBindMatrices[boneIndex] *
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
        toy::LogError("Mesh: unsupported format (expected .gltf or .glb): %s", fileName.c_str());
        return false;
    }

    if (LoadGltf(fileName, *assetManager, isRightHanded)) return true;
    Unload();
    return false;
}

void Mesh::SetCancelRootTranslation(bool enabled)
{
    if (mCancelRootTranslation == enabled) return;
    mCancelRootTranslation = enabled;
    ++mPoseRevision;
}

void Mesh::SetCancelNodeName(std::string name)
{
    if (mCanselNodeName == name) return;
    mCanselNodeName = std::move(name);
    ++mPoseRevision;
}

void Mesh::Unload()
{
    // Load もここを通る。同じ数のボーンを持つ別モデルへの差し替えも検出する。
    ++mPoseRevision;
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
    mInverseBindMatrices.clear();
    mBoneMapping.clear();

    mRootEvalNodeIndex = -1;
    mShaderName.clear();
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
    outTransforms.resize(mInverseBindMatrices.size() + mAttachmentCount);
    ComputeBoneHierarchyCached(animationTime, mRootEvalNodeIndex, identity, &clip, outTransforms);
}

bool Mesh::BoneTransform(const std::string& name, const std::vector<Matrix4>& palette, Matrix4& out) const
{
    auto it = mBoneMapping.find(name);
    if (it == mBoneMapping.end() || it->second >= palette.size()) return false;
    // 共有メッシュの直近の姿勢ではなく、この個体のスキニング行列から逆バインドを取り除く。
    auto bind = mInverseBindMatrices.at(it->second);
    bind.Invert();
    out = bind * palette[it->second];
    return true;
}

// クリップの 0 秒にすでに動きが付いている場合もある。clip を渡さず、
// ファイルに保存された各ノードの初期行列から姿勢を組み立てる。
void Mesh::ComputeBindPose(std::vector<Matrix4>& outTransforms)
{
    if (mRootEvalNodeIndex < 0)
    {
        outTransforms.clear();
        return;
    }

    const Matrix4 identity = Matrix4::Identity;
    outTransforms.resize(mInverseBindMatrices.size() + mAttachmentCount);
    ComputeBoneHierarchyCached(0.0f, mRootEvalNodeIndex, identity, nullptr, outTransforms);
}

} // namespace toy
