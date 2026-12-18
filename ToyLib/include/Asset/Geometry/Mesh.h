#pragma once

#include "Utils/MathUtil.h"
#include "Asset/Animation/AnimationClip.h"

#include <vector>
#include <string>
#include <memory>
#include <unordered_map>
#include <cstdint>

namespace toy {

// アニメーション対応メッシュ
class Mesh
{
public:
    const auto& BoneIndices() const { return mBoneMapping; }
    bool BoneTransform(const std::string& name, const std::vector<Matrix4>& palette, Matrix4& out) const;

    Mesh();
    ~Mesh();

    // メッシュファイルを読み込む
    // isRightHanded = true のとき右手系 → 左手系などの変換を行う想定
    virtual bool Load(const std::string& fileName,
                      class AssetManager* assetMamager,
                      bool isRightHanded = false);

    // メッシュとリソースの解放
    void Unload();

    // 頂点配列（VAO）を取得
    // （1つのファイル内に複数のメッシュ がある場合に対応）
    const std::vector<std::shared_ptr<class VertexArray>>& GetVertexArray() const
    {
        return mVertexArray;
    }

    // 姿勢配列の先頭は通常のボーン群。固定パーツは後続のノード行列を1枚だけ使う。
    struct SkinPart
    {
        unsigned int meshIndex;
        size_t paletteOffset;
        size_t paletteCount;
    };
    const auto& SkinParts() const { return mSkinParts; }

    // マテリアルを取得（メッシュインデックスに対応）
    std::shared_ptr<class Material> GetMaterial(size_t index);

    // 使用するシェーダー名を取得（"Mesh", "Skinned" など）
    const std::string& GetShaderName() const { return mShaderName; }

    // スペキュラー強度
    float GetSpecPower() const { return mSpecPower; }

    // ボーン以外の中間ノードや固定パーツも含めて検索する。
    bool HasNode(const std::string& name) const;

    // 指定時刻のボーン姿勢（スキンメッシュ用）を計算
    void ComputePoseAtTime(float animationTime,
                           const AnimationClip& clip,
                           std::vector<Matrix4>& outTransforms);

    // アニメなしでバインドポーズ（defaultTransform）を計算してパレットを返す
    // ・clip=nullptr で ComputeBoneHierarchyCached を呼ぶことで
    //   各ノードの node.defaultTransform をそのまま使用する（＝ rest pose）
    // ・アニメ未再生時の初期姿勢として AnimationPlayer から呼ぶ
    void ComputeBindPose(std::vector<Matrix4>& outTransforms);

    // 読み込まれているアニメーションクリップ一覧
    const std::vector<AnimationClip>& GetAnimationClips() const
    {
        return mAnimationClips;
    }

    // アニメーションが1つ以上存在するか
    bool HasAnimation() const { return !mAnimationClips.empty(); }
    
    // ルートノードの移動をキャンセルするか
    void SetCancelRootTranslation(bool enabled) { mCancelRootTranslation = enabled; }
    void SetCancelNodeName(std::string name) { mCanselNodeName = name; }
private:
    struct AssimpLoader;
    struct GltfLoader;
    bool LoadGltf(const std::string& fileName, AssetManager& assets, bool isRightHanded);

    Mesh(const Mesh&) = delete;
    Mesh& operator=(const Mesh&) = delete;

    void ComputeBoneHierarchyCached(float animationTime,
                                    int evalNodeIndex,
                                    const Matrix4& parentTransform,
                                    const AnimationClip* clip,
                                    std::vector<Matrix4>& pose);

private:
    struct EvalNode
    {
        std::string name;
        int         parentIndex { -1 };
        int         attachmentIndex { -1 };
        std::vector<unsigned int> boneIndices; // 同じノードを複数のスキンが参照できる
        Matrix4     defaultTransform { Matrix4::Identity };
        Vector3 defaultPosition;
        Quaternion defaultRotation;
        Vector3 defaultScale;
        std::vector<int> children;
    };

private:
    std::unordered_map<std::string, uint32_t> mBoneMapping {};

    uint32_t mNumBones { 0 };
    std::vector<struct BoneInfo> mBoneInfo;

    Matrix4 mGlobalInverseTransform { Matrix4::Identity };

    std::vector<std::shared_ptr<class VertexArray>> mVertexArray;
    std::vector<std::shared_ptr<class Material>> mMaterials;
    std::vector<AnimationClip> mAnimationClips;

    std::vector<SkinPart> mSkinParts;
    size_t mAttachmentCount { 0 };
    std::vector<EvalNode> mEvalNodes;
    int mRootEvalNodeIndex { -1 };

    std::string mShaderName;
    float mSpecPower { 1.0f };

    float mMinBoneWeightThreshold { 0.01f };
    
    bool mCancelRootTranslation { false };
    std::string mCanselNodeName { "Root" };
};

} // namespace toy
