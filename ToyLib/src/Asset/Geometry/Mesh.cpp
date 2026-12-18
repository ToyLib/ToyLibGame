#include "Asset/Geometry/Mesh.h"
#include "Asset/Material/Texture.h"
#include "Asset/AssetManager.h"
#include "Asset/Geometry/VertexArray.h"
#include "Asset/Geometry/Bone.h"
#include "Asset/Geometry/Polygon.h"
#include "Asset/Material/Material.h"
#include "Utils/StringUtil.h"

#include <assimp/scene.h>
#include <assimp/Importer.hpp>
#include <assimp/postprocess.h>

#include <filesystem>
#include <vector>
#include <memory>
#include <iostream>
#include <cassert>
#include <string>
#include <algorithm>
#include <array>
#include <cstdlib>

static void MatrixAi2Gl(Matrix4& mat, const aiMatrix4x4 aim)
{
    mat.mat[0][0] = aim.a1;
    mat.mat[0][1] = aim.b1;
    mat.mat[0][2] = aim.c1;
    mat.mat[0][3] = aim.d1;

    mat.mat[1][0] = aim.a2;
    mat.mat[1][1] = aim.b2;
    mat.mat[1][2] = aim.c2;
    mat.mat[1][3] = aim.d2;

    mat.mat[2][0] = aim.a3;
    mat.mat[2][1] = aim.b3;
    mat.mat[2][2] = aim.c3;
    mat.mat[2][3] = aim.d3;

    mat.mat[3][0] = aim.a4;
    mat.mat[3][1] = aim.b4;
    mat.mat[3][2] = aim.c4;
    mat.mat[3][3] = aim.d4;
}

namespace
{
    struct Influence
    {
        unsigned int id;
        float weight;
    };

    // しきい値未満の影響を除き、残ったウェイトの合計が正なら 1 になるように揃える。
    static void NormalizeBoneWeights(toy::VertexBoneData& boneData, float minWeightThreshold)
    {
        std::array<Influence, toy::NUM_BONES_PER_VERTEX> influences {};

        for (unsigned int i = 0; i < toy::NUM_BONES_PER_VERTEX; ++i)
        {
            influences[i].id     = boneData.IDs[i];
            influences[i].weight = boneData.Weights[i];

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

        for (unsigned int i = 0; i < toy::NUM_BONES_PER_VERTEX; ++i)
        {
            boneData.IDs[i]     = influences[i].id;
            boneData.Weights[i] = influences[i].weight;
        }
    }
}

namespace toy {

Mesh::Mesh()
{
}

Mesh::~Mesh()
{
    Unload();
}

void Mesh::BuildEvalNodes()
{
    mEvalNodes.clear();
    mRootEvalNodeIndex = -1;

    if (!mScene || !mScene->mRootNode)
    {
        return;
    }

    mEvalNodes.reserve(128);
    mRootEvalNodeIndex = BuildEvalNodeRecursive(mScene->mRootNode, -1);
}

int Mesh::BuildEvalNodeRecursive(const aiNode* node, int parentIndex)
{
    if (!node)
    {
        return -1;
    }

    EvalNode evalNode;
    evalNode.name = node->mName.C_Str();
    evalNode.parentIndex = parentIndex;
    MatrixAi2Gl(evalNode.defaultTransform, node->mTransformation);

    // 部分的なチャンネルで省略された成分は初期姿勢から補う。
    aiVector3D scale, position;
    aiQuaternion rotation;
    node->mTransformation.Decompose(scale, rotation, position);
    evalNode.defaultScale.Set(scale.x, scale.y, scale.z);
    evalNode.defaultRotation.Set(rotation.x, rotation.y, rotation.z, rotation.w);
    evalNode.defaultPosition.Set(position.x, position.y, position.z);

    auto it = mBoneMapping.find(evalNode.name);
    if (it != mBoneMapping.end())
    {
        evalNode.boneIndex = static_cast<int>(it->second);
    }

    // 同じ形状が複数のノードから参照される場合も、配置はノードごとに保持する。
    for (unsigned int i = 0; mNumBones && i < node->mNumMeshes; ++i)
    {
        const auto meshIndex = node->mMeshes[i];
        if (mScene->mMeshes[meshIndex]->HasBones()) continue;
        if (evalNode.attachmentIndex < 0)
            evalNode.attachmentIndex = static_cast<int>(mNumBones + mAttachmentCount++);
        mSkinParts.push_back({meshIndex, static_cast<size_t>(evalNode.attachmentIndex), 1});
    }

    const int myIndex = static_cast<int>(mEvalNodes.size());
    mEvalNodes.emplace_back(std::move(evalNode));

    mEvalNodes[myIndex].children.reserve(node->mNumChildren);
    for (unsigned int i = 0; i < node->mNumChildren; ++i)
    {
        const int childIndex = BuildEvalNodeRecursive(node->mChildren[i], myIndex);
        if (childIndex >= 0)
        {
            mEvalNodes[myIndex].children.emplace_back(childIndex);
        }
    }

    return myIndex;
}

namespace
{
template<class T, class Interpolate>
T Sample(const std::vector<AnimationClip::Key<T>>& keys, float seconds,
         const T& fallback, Interpolate interpolate)
{
    if (keys.empty()) return fallback;
    const auto next = std::upper_bound(keys.begin(), keys.end(), seconds,
        [](float t, const auto& key) { return t < key.seconds; });
    if (next == keys.begin()) return keys.front().value;
    if (next == keys.end()) return keys.back().value;

    const auto& prev = *(next - 1);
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
        const auto translation = Sample(channel.positions, positionTime, node.defaultPosition, Vector3::Lerp);
        const auto rotation = Sample(channel.rotations, animationTime, node.defaultRotation, Quaternion::Slerp);
        const auto scale = Sample(channel.scales, animationTime, node.defaultScale, Vector3::Lerp);

        // 行ベクトル規約。非等方スケールは回転・移動の前に適用する。
        nodeTransformation = Matrix4::CreateScale(scale) *
                             Matrix4::CreateFromQuaternion(rotation) *
                             Matrix4::CreateTranslation(translation);
    }

    const Matrix4 globalTransformation = nodeTransformation * parentTransform;

    if (node.boneIndex >= 0)
    {
        const unsigned int boneIndex = static_cast<unsigned int>(node.boneIndex);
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

void Mesh::LoadBones(const aiMesh* m, std::vector<VertexBoneData>& bones)
{
    for (unsigned int i = 0; i < m->mNumBones; ++i)
    {
        unsigned int boneIndex = 0;
        std::string boneName(m->mBones[i]->mName.C_Str());

        auto it = mBoneMapping.find(boneName);
        if (it == mBoneMapping.end())
        {
            boneIndex = mNumBones;
            ++mNumBones;

            BoneInfo bi;
            mBoneInfo.push_back(bi);

            Matrix4 mat;
            MatrixAi2Gl(mat, m->mBones[i]->mOffsetMatrix);
            mBoneInfo[boneIndex].BoneOffset = mat;

            mBoneMapping.emplace(boneName, boneIndex);
        }
        else
        {
            boneIndex = it->second;
        }

        for (unsigned int j = 0; j < m->mBones[i]->mNumWeights; ++j)
        {
            const unsigned int vertexID = m->mBones[i]->mWeights[j].mVertexId;
            const float        weight   = m->mBones[i]->mWeights[j].mWeight;

            if (vertexID >= bones.size())
            {
                continue;
            }
            if (weight < mMinBoneWeightThreshold)
            {
                continue;
            }

            bones[vertexID].AddBoneData(boneIndex, weight);
        }
    }
}

void Mesh::CreateMeshBone(const aiMesh* m)
{
    std::vector<float>         vertexBuffer;
    std::vector<float>         normalBuffer;
    std::vector<float>         uvBuffer;
    std::vector<unsigned int>  boneIDs;
    std::vector<float>         boneWeights;
    std::vector<unsigned int>  indexBuffer;

    vertexBuffer.reserve(static_cast<size_t>(m->mNumVertices) * 3);
    normalBuffer.reserve(static_cast<size_t>(m->mNumVertices) * 3);
    uvBuffer.reserve(static_cast<size_t>(m->mNumVertices) * 2);
    boneIDs.reserve(static_cast<size_t>(m->mNumVertices) * NUM_BONES_PER_VERTEX);
    boneWeights.reserve(static_cast<size_t>(m->mNumVertices) * NUM_BONES_PER_VERTEX);
    indexBuffer.reserve(static_cast<size_t>(m->mNumFaces) * 3);

    std::vector<VertexBoneData> bones;
    bones.resize(m->mNumVertices);

    if (m->HasBones()) LoadBones(m, bones);

    for (unsigned int i = 0; i < m->mNumVertices; ++i)
    {
        if (m->HasBones())
            NormalizeBoneWeights(bones[i], mMinBoneWeightThreshold);
        else
            bones[i].AddBoneData(0, 1.0f); // このパーツ専用の1枚の行列に全頂点を固定

        vertexBuffer.push_back(m->mVertices[i].x);
        vertexBuffer.push_back(m->mVertices[i].y);
        vertexBuffer.push_back(m->mVertices[i].z);

        if (m->HasNormals())
        {
            normalBuffer.push_back(m->mNormals[i].x);
            normalBuffer.push_back(m->mNormals[i].y);
            normalBuffer.push_back(m->mNormals[i].z);
        }
        else
        {
            normalBuffer.push_back(0.0f);
            normalBuffer.push_back(0.0f);
            normalBuffer.push_back(1.0f);
        }

        if (m->HasTextureCoords(0))
        {
            uvBuffer.push_back(m->mTextureCoords[0][i].x);
            uvBuffer.push_back(m->mTextureCoords[0][i].y);
        }
        else
        {
            uvBuffer.push_back(0.0f);
            uvBuffer.push_back(0.0f);
        }

        for (unsigned int b = 0; b < NUM_BONES_PER_VERTEX; ++b)
        {
            boneIDs.push_back(bones[i].IDs[b]);
            boneWeights.push_back(bones[i].Weights[b]);
        }
    }

    for (unsigned int i = 0; i < m->mNumFaces; ++i)
    {
        const aiFace& face = m->mFaces[i];
        assert(face.mNumIndices == 3);
        indexBuffer.push_back(face.mIndices[0]);
        indexBuffer.push_back(face.mIndices[1]);
        indexBuffer.push_back(face.mIndices[2]);
    }

    mVertexArray.push_back(
        std::make_shared<VertexArray>(
            static_cast<unsigned int>(vertexBuffer.size()) / 3,
            vertexBuffer.data(),
            normalBuffer.data(),
            uvBuffer.data(),
            boneIDs.data(),
            boneWeights.data(),
            static_cast<unsigned int>(indexBuffer.size()),
            indexBuffer.data()));

    mVertexArray.back()->SetTextureID(m->mMaterialIndex);
}

void Mesh::CreateMesh(const aiMesh* m)
{
    std::vector<float>         vertexBuffer;
    std::vector<float>         normalBuffer;
    std::vector<float>         uvBuffer;
    std::vector<unsigned int>  indexBuffer;

    vertexBuffer.reserve(static_cast<size_t>(m->mNumVertices) * 3);
    normalBuffer.reserve(static_cast<size_t>(m->mNumVertices) * 3);
    uvBuffer.reserve(static_cast<size_t>(m->mNumVertices) * 2);
    indexBuffer.reserve(static_cast<size_t>(m->mNumFaces) * 3);

    for (unsigned int i = 0; i < m->mNumVertices; ++i)
    {
        vertexBuffer.push_back(m->mVertices[i].x);
        vertexBuffer.push_back(m->mVertices[i].y);
        vertexBuffer.push_back(m->mVertices[i].z);

        if (m->HasNormals())
        {
            normalBuffer.push_back(m->mNormals[i].x);
            normalBuffer.push_back(m->mNormals[i].y);
            normalBuffer.push_back(m->mNormals[i].z);
        }
        else
        {
            normalBuffer.push_back(0.0f);
            normalBuffer.push_back(0.0f);
            normalBuffer.push_back(1.0f);
        }

        if (m->HasTextureCoords(0))
        {
            uvBuffer.push_back(m->mTextureCoords[0][i].x);
            uvBuffer.push_back(m->mTextureCoords[0][i].y);
        }
        else
        {
            uvBuffer.push_back(0.0f);
            uvBuffer.push_back(0.0f);
        }
    }

    for (unsigned int i = 0; i < m->mNumFaces; ++i)
    {
        const aiFace& face = m->mFaces[i];
        assert(face.mNumIndices == 3);
        indexBuffer.push_back(face.mIndices[0]);
        indexBuffer.push_back(face.mIndices[1]);
        indexBuffer.push_back(face.mIndices[2]);
    }

    mVertexArray.push_back(
        std::make_shared<VertexArray>(
            static_cast<unsigned int>(vertexBuffer.size()) / 3,
            vertexBuffer.data(),
            normalBuffer.data(),
            uvBuffer.data(),
            static_cast<unsigned int>(indexBuffer.size()),
            indexBuffer.data()));

    mVertexArray.back()->SetTextureID(m->mMaterialIndex);
}

bool Mesh::Load(const std::string& fileName,
                AssetManager* assetMamager,
                bool isRightHanded)
{
    Unload();

    unsigned int ASSIMP_LOAD_FLAGS =
        aiProcess_Triangulate |
        aiProcess_GenSmoothNormals |
        aiProcess_FlipUVs |
        aiProcess_JoinIdenticalVertices |
        aiProcess_OptimizeMeshes;

    if (isRightHanded)
    {
        ASSIMP_LOAD_FLAGS |= aiProcess_FlipWindingOrder;
    }
    else
    {
        ASSIMP_LOAD_FLAGS |= aiProcess_MakeLeftHanded;
    }

    const std::string fullName = assetMamager->ResolvePath(fileName).string();
    mScene = mImporter.ReadFile(fullName, ASSIMP_LOAD_FLAGS);
    if (!mScene)
    {
        std::cerr << "Assimp Load Error: " << mImporter.GetErrorString() << std::endl;
        return false;
    }

    aiMatrix4x4 inv = mScene->mRootNode->mTransformation;
    inv = inv.Inverse();
    MatrixAi2Gl(mGlobalInverseTransform, inv);

    mVertexArray.reserve(mScene->mNumMeshes);
    mMaterials.reserve(mScene->mNumMaterials);
    mAnimationClips.reserve(mScene->mNumAnimations);

    LoadMeshData();
    BuildEvalNodes();
    FixBrokenChainBoneOffsets(); // face ボーン等の IBM を正しく再計算
    LoadMaterials(assetMamager, fileName);
    LoadAnimations();

    return true;
}

void Mesh::LoadMeshData()
{
    if (!mScene)
    {
        return;
    }

    const auto meshes = mScene->mMeshes;
    const bool hasSkinnedMesh = std::any_of(meshes, meshes + mScene->mNumMeshes,
                                            [](const aiMesh* m) { return m->HasBones(); });
    for (unsigned int i = 0; i < mScene->mNumMeshes; ++i)
    {
        if (hasSkinnedMesh)
            CreateMeshBone(meshes[i]);
        else
            CreateMesh(meshes[i]);
    }

    // 全メッシュのボーン登録後に共有パレットの長さが確定する。
    for (unsigned int i = 0; i < mScene->mNumMeshes; ++i)
        if (meshes[i]->HasBones()) mSkinParts.push_back({i, 0, mNumBones});

    mShaderName = hasSkinnedMesh ? "Skinned" : "Mesh";
}

void Mesh::LoadMaterials(AssetManager* assetManager, const std::string& meshFilename)
{
    if (!mScene)
    {
        return;
    }

    for (unsigned int i = 0; i < mScene->mNumMaterials; ++i)
    {
        aiMaterial* pMaterial = mScene->mMaterials[i];
        std::shared_ptr<Material> mat = std::make_shared<Material>();

        aiColor3D color(0.0f, 0.0f, 0.0f);

        if (AI_SUCCESS == pMaterial->Get(AI_MATKEY_COLOR_AMBIENT, color))
        {
            mat->SetAmbientColor(Vector3(color.r, color.g, color.b));
        }
        if (AI_SUCCESS == pMaterial->Get(AI_MATKEY_COLOR_DIFFUSE, color))
        {
            mat->SetDiffuseColor(Vector3(color.r, color.g, color.b));
        }
        if (AI_SUCCESS == pMaterial->Get(AI_MATKEY_COLOR_SPECULAR, color))
        {
            mat->SetSpecularColor(Vector3(color.r, color.g, color.b));
        }

        float shininess = 32.0f;
        if (AI_SUCCESS == pMaterial->Get(AI_MATKEY_SHININESS, shininess))
        {
            mat->SetSpecPower(shininess);
        }

        aiString path;
        if (pMaterial->GetTexture(aiTextureType_DIFFUSE, 0, &path) == AI_SUCCESS)
        {
            const std::string texPath = path.C_Str();

            if (!texPath.empty() && texPath[0] == '*')
            {
                const int index = std::atoi(texPath.c_str() + 1);
                if (index >= 0 && index < static_cast<int>(mScene->mNumTextures))
                {
                    aiTexture* aiTex = mScene->mTextures[index];
                    const std::string key = meshFilename +  "_EMBED_" + std::to_string(index);

                    const uint8_t* imageData =
                        reinterpret_cast<const uint8_t*>(aiTex->pcData);
                    const size_t imageSize = (aiTex->mHeight == 0)
                        ? aiTex->mWidth
                        : static_cast<size_t>(aiTex->mWidth) *
                          static_cast<size_t>(aiTex->mHeight) * 4;

                    auto tex = assetManager->GetEmbeddedTexture(key, imageData, imageSize);
                    if (tex)
                    {
                        mat->SetDiffuseMap(tex);
                    }
                }
            }
            else
            {
                const std::string meshPath = StringUtil::GetDirectory(meshFilename);
                auto tex = assetManager->GetTexture(meshPath + texPath);
                if (tex)
                {
                    mat->SetDiffuseMap(tex);
                }
            }

            mat->SetUseTexture(true);
        }
        else
        {
            auto tex = assetManager->GetWhite1x1Texture();
            if (tex)
            {
                mat->SetDiffuseMap(tex);
                mat->SetUseTexture(false);
            }
        }

        mMaterials.push_back(mat);
    }
}

void Mesh::LoadAnimations()
{
    mAnimationClips.clear();
    if (!mScene) return;

    for (unsigned int i = 0; i < mScene->mNumAnimations; ++i)
    {
        const auto& anim = *mScene->mAnimations[i];
        const double rate = anim.mTicksPerSecond > 1e-4 ? anim.mTicksPerSecond : 25.0;
        const auto seconds = [rate](double ticks) { return static_cast<float>(ticks / rate); };

        auto& clip = mAnimationClips.emplace_back();
        clip.mName = anim.mName.C_Str();
        clip.mDurationSeconds = seconds(anim.mDuration);
        // 従来の非ループ再生は終端の 0.001 tick 手前で停止する。
        clip.mStopSeconds = seconds(std::max(0.0, anim.mDuration - 0.001));
        clip.mChannels.reserve(anim.mNumChannels);
        std::unordered_map<std::string, int> channelMap;
        channelMap.reserve(anim.mNumChannels);

        const auto copyVectors = [&](const aiVectorKey* keys, unsigned int count, auto& out)
        {
            out.reserve(count);
            for (unsigned int k = 0; k < count; ++k)
            {
                const auto& v = keys[k].mValue;
                out.push_back({seconds(keys[k].mTime), Vector3(v.x, v.y, v.z)});
            }
        };

        for (unsigned int ch = 0; ch < anim.mNumChannels; ++ch)
        {
            const auto& src = *anim.mChannels[ch];
            channelMap.emplace(src.mNodeName.C_Str(), static_cast<int>(ch));
            auto& dst = clip.mChannels.emplace_back();
            copyVectors(src.mPositionKeys, src.mNumPositionKeys, dst.positions);
            copyVectors(src.mScalingKeys, src.mNumScalingKeys, dst.scales);
            dst.rotations.reserve(src.mNumRotationKeys);
            for (unsigned int k = 0; k < src.mNumRotationKeys; ++k)
            {
                const auto& key = src.mRotationKeys[k];
                const auto& q = key.mValue;
                Quaternion rotation(q.x, q.y, q.z, q.w);
                rotation.Normalize();
                dst.rotations.push_back({seconds(key.mTime), rotation});
            }
        }

        clip.mChannelByEvalNode.reserve(mEvalNodes.size());
        for (const auto& node : mEvalNodes)
        {
            const auto it = channelMap.find(node.name);
            clip.mChannelByEvalNode.push_back(it == channelMap.end() ? -1 : it->second);
        }
    }
}

//-------------------------------------------------------------
// FixBrokenChainBoneOffsets
//
// 問題の原因:
//   Blender の DEF-only エクスポートでは face DEF ボーンの GLTF 親
//   ('rig' armature root) がスキンのジョイントセット外になる。
//   Assimp は aiProcess_MakeLeftHanded で ノード変換 (aiNode::mTransformation)
//   を正しく変換するが、mOffsetMatrix (IBM) の変換はバージョンによって
//   不整合になる場合がある。
//   → body ボーン (階層が閉じている) ではエラーが相殺されるが、
//     face ボーンはされないため歪みが残る。
//
// 修正:
//   ロード後に Assimp の aiNode ツリーを走査してボーンのワールド変換を
//   自前で積算し、BoneOffset = inverse(world_Assimp) で上書きする。
//   ノード変換 (aiNode::mTransformation) は MakeLeftHanded で常に正しく
//   変換されているので、ここから算出した IBM は一貫性が保証される。
//
// 数学的背景 (行ベクトル規約 v' = v × M):
//   world_ToyLib = MatrixAi2Gl(world_Assimp) = transpose(world_Assimp)
//   ComputeBoneHierarchyCached で累積される globalTransformation = world_ToyLib
//   BoneOffset を正しく設定すると:
//     FinalTransformation = BoneOffset × globalTransformation × mGlobalInverseTransform = I
//   GLTF は root = identity なので mGlobalInverseTransform = I であり:
//     BoneOffset = inverse(globalTransformation) = MatrixAi2Gl(inverse(world_Assimp))
//-------------------------------------------------------------
void Mesh::FixBrokenChainBoneOffsets()
{
    if (!mScene || !mScene->mRootNode || mBoneMapping.empty())
    {
        return;
    }

    // aiMatrix4x4() はデフォルトで単位行列に初期化される
    // 修正対象: 親がジョイントセット外 (parentIsBone=false) のボーンのみ
    FixBoneOffsetsRecursiveAi(mScene->mRootNode, aiMatrix4x4(), /*parentIsBone=*/false);
}

void Mesh::FixBoneOffsetsRecursiveAi(const aiNode* node,
                                     const aiMatrix4x4& parentWorldAi,
                                     bool parentIsBone)
{
    if (!node)
    {
        return;
    }

    // Assimp の列ベクトル規約: world = parent * local
    const aiMatrix4x4 worldAi = parentWorldAi * node->mTransformation;

    const std::string name = node->mName.C_Str();
    const auto it = mBoneMapping.find(name);
    const bool isBone = (it != mBoneMapping.end());

    if (isBone && !parentIsBone)
    {
        // このボーンは「broken-chain」: 親がスキンのジョイントセット外。
        // body ボーン (親もボーン) は IBM とワールド変換の誤差が相殺されるため
        // 触らない。face DEF ボーン等の broken-chain だけ再計算する。
        const unsigned int boneIndex = it->second;
        if (boneIndex < static_cast<unsigned int>(mBoneInfo.size()))
        {
            // BoneOffset = MatrixAi2Gl( inverse(world_Assimp) )
            // ・world_Assimp は MakeLeftHanded 適用済みのノード変換から積算
            // ・GLTF root ('rig') = identity なので mGlobalInverseTransform は無視
            aiMatrix4x4 inv = worldAi;
            inv = inv.Inverse();
            MatrixAi2Gl(mBoneInfo[boneIndex].BoneOffset, inv);
        }
    }

    for (unsigned int i = 0; i < node->mNumChildren; ++i)
    {
        FixBoneOffsetsRecursiveAi(node->mChildren[i], worldAi, isBone);
    }
}

void Mesh::Unload()
{
    mScene = nullptr;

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
