#pragma once

#include "Utils/MathUtil.h"
#include "Asset/Animation/AnimationClip.h"

#include <vector>
#include <string>
#include <memory>
#include <unordered_map>
#include <cstdint>

namespace toy {

// 描画用の形状と、初期姿勢・クリップなど姿勢評価に必要なデータを共有する。
// 評価結果は呼び出し元の行列パレットへ書き出すため、個体ごとに異なる時刻を再生できる。
class Mesh
{
public:
    // 名前から姿勢パレットの添字を引く。同名ジョイントが複数ある場合は最初に登録されたものを返す。
    const auto& BoneIndices() const { return mBoneMapping; }
    // 指定した個体のパレットからボーンのモデル空間変換を復元する。
    // 名前が未登録の場合やパレットに該当する行列がない場合は false を返す。
    bool BoneTransform(const std::string& name, const std::vector<Matrix4>& palette, Matrix4& out) const;

    Mesh();
    ~Mesh();

    // glTF 2.0（.gltf / .glb）を読み込む
    // 既定では Z を反転して左手系に変換する。isRightHanded が true なら右手系を保つ。
    // 再読み込み時は先に旧データを解放する。失敗時は空の状態で false を返す。
    virtual bool Load(const std::string& fileName,
                      class AssetManager* assetManager,
                      bool isRightHanded = false);

    // メッシュとリソースの解放
    void Unload();

    // 頂点配列（VAO）を取得
    // （1つのファイル内に複数のメッシュ がある場合に対応）
    const std::vector<std::shared_ptr<class VertexArray>>& GetVertexArray() const
    {
        return mVertexArray;
    }

    // 描画単位と、姿勢パレットから取り出す行列の範囲を対応付ける。
    // meshIndex は GetVertexArray() の添字。頂点のジョイント番号 0 は paletteOffset に対応する。
    // 固定パーツは全ボーンの後ろに確保したノード行列を 1 枚だけ使う。
    struct SkinPart
    {
        unsigned int meshIndex;
        size_t paletteOffset;
        size_t paletteCount;
    };
    const auto& SkinParts() const { return mSkinParts; }

    // VertexArray の TextureID を添字として指定する。複数の描画単位が同じ材質を共有できる。
    std::shared_ptr<class Material> GetMaterial(size_t index);

    // 使用するシェーダー名を取得（"Mesh", "Skinned" など）
    const std::string& GetShaderName() const { return mShaderName; }

    // 互換用に従来の固定値を返す。描画に使う値は材質ごとに Material::GetSpecPower() から取得する。
    float GetSpecPower() const { return 1.0f; }

    // ボーン以外の中間ノードや固定パーツも含めて検索する。
    bool HasNode(const std::string& name) const;

    // この Mesh のクリップを指定時刻（秒）で評価し、ボーンと固定パーツの行列を返す。
    // ループ時刻への変換は呼び出し側で行う。キーの範囲外では最寄りの端の値を使う。
    void ComputePoseAtTime(float animationTime,
                           const AnimationClip& clip,
                           std::vector<Matrix4>& outTransforms);

    // アニメーション未再生時の初期姿勢を ComputePoseAtTime と同じパレット配置で返す。
    void ComputeBindPose(std::vector<Matrix4>& outTransforms);

    // 読み込まれているアニメーションクリップ一覧
    const std::vector<AnimationClip>& GetAnimationClips() const
    {
        return mAnimationClips;
    }

    // アニメーションが1つ以上存在するか
    bool HasAnimation() const { return !mAnimationClips.empty(); }
    
    // ルートノードの移動をキャンセルするか
    void SetCancelRootTranslation(bool enabled);
    void SetCancelNodeName(std::string name);

    // 同じ Mesh を共有する各プレイヤーが、保持中の姿勢を再評価すべきか判断する。
    uint32_t GetPoseRevision() const { return mPoseRevision; }

private:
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
    // 姿勢評価用の階層。ジョイント以外の親ノードも子の位置に影響するため保持する。
    // children は mEvalNodes の添字、boneIndices と attachmentIndex は
    // 出力パレットの添字。固定パーツを持たないノードでは attachmentIndex は -1。
    struct EvalNode
    {
        std::string name;
        int         attachmentIndex { -1 };
        std::vector<unsigned int> boneIndices; // 同じノードを複数のスキンが参照できる
        // チャンネルがない場合は行列をそのまま使い、部分的なアニメーションでは下の成分別初期値を使う。
        Matrix4     defaultTransform { Matrix4::Identity };
        Vector3 defaultPosition;
        Quaternion defaultRotation;
        Vector3 defaultScale;
        std::vector<int> children;
    };

private:
    std::unordered_map<std::string, uint32_t> mBoneMapping {};

    // 各ボーンの姿勢評価で参照する。逆バインド行列の配列より前に置くと、
    // Apple M4 Pro の Release ビルドで行列のペアロードが生成されることを確認した。
    Matrix4 mGlobalInverseTransform { Matrix4::Identity };

    // スキンごとの joints 順に格納する。同名のボーンも含め、この配列長が固定パーツの開始位置になる。
    std::vector<Matrix4> mInverseBindMatrices;

    std::vector<std::shared_ptr<class VertexArray>> mVertexArray;
    std::vector<std::shared_ptr<class Material>> mMaterials;
    std::vector<AnimationClip> mAnimationClips;

    std::vector<SkinPart> mSkinParts;
    size_t mAttachmentCount { 0 };
    std::vector<EvalNode> mEvalNodes;
    int mRootEvalNodeIndex { -1 };
    uint32_t mPoseRevision { 1 };

    std::string mShaderName;

    float mMinBoneWeightThreshold { 0.01f };
    
    bool mCancelRootTranslation { false };
    std::string mCanselNodeName { "Root" };
};

} // namespace toy
