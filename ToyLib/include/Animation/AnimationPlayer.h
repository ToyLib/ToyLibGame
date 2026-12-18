#pragma once

#include "Animation/AnimFlags.h"
#include "Utils/MathUtil.h"

#include <cstdint>
#include <vector>
#include <memory>

namespace toy {

//-------------------------------------------------------------
// BlendInfo
//  - fromAnim → 現在のアニメーション（ブレンド元）
//  - toAnim   → 遷移先のアニメーション（ブレンド先）
//  - blendDuration 秒かけて遷移先の重みを 0 から 1 まで増やす。
//-------------------------------------------------------------
struct BlendInfo
{
    int   fromAnimID     { -1 };     // ブレンド元クリップID
    int   toAnimID       { -1 };     // ブレンド先クリップID
    float blendDuration  { 0.30f };  // ブレンド時間（秒）
    float blendTime      { 0.0f };   // 経過時間（秒）
    bool  isBlending     { false };  // ブレンド中か

    void Reset()
    {
        fromAnimID    = -1;
        toAnimID      = -1;
        blendDuration = 0.30f;
        blendTime     = 0.0f;
        isBlending    = false;
    }
};

//-------------------------------------------------------------
// AnimationPlayer
//  - Mesh に紐づいたスケルトンアニメーションの再生制御
//  - ループ / 一回再生(PlayOnce) / クリップ間ブレンド(PlayBlend)
//-------------------------------------------------------------
class AnimationPlayer
{
public:
    explicit AnimationPlayer(std::shared_ptr<class Mesh> mesh);

    //---------------------------------------------------------
    // 更新
    //---------------------------------------------------------
    void Update(float deltaTime);

    //---------------------------------------------------------
    // 再生制御
    //---------------------------------------------------------
    void Play(int animID, bool loop = true, AnimFlags flags = AnimFlags::None);
    void PlayOnce(int animID, int nextAnimID, AnimFlags flags = AnimFlags::None);
    void PlayBlend(int fromAnimID, int toAnimID, float duration, AnimFlags flags = AnimFlags::None);

    void SetPlayRate(float rate) { mPlayRate = rate; }
    void Pause(bool paused) { mIsPaused = paused; }

    //---------------------------------------------------------
    // 状態問い合わせ
    //---------------------------------------------------------
    bool IsFinished() const { return mIsFinished; }     // PlayOnce の終了フラグ（or 非ループの終了）
    bool IsLooping()  const { return mIsLooping; }
    bool IsPaused()   const { return mIsPaused; }

    // 直近の姿勢を評価したクリップ上の位置（0～1、ブレンド中は遷移元）
    float GetNormalizedTime() const { return mNormalizedTime; }
    int  GetAnimID() const { return mAnimID; }
    AnimFlags GetFlags() const { return mFlags; }
    int GetLoopAnimID() const
    {
        if (mBlend.isBlending)
        {
            return mBlend.toAnimID;
        }
        if (mNextAnimID >= 0)
        {
            return mNextAnimID;
        }
        return mAnimID;
    }

    // PlayOnce が走っているか（nextAnimID が有効なら true）
    bool IsPlayingOnce() const { return mNextAnimID >= 0; }

    //---------------------------------------------------------
    // 出力
    //---------------------------------------------------------
    const std::vector<Matrix4>& GetFinalMatrices() const { return mFinalMatrices; }

private:
    // Mesh/Clip 参照ヘルパ
    bool IsValidAnimID(int animID) const;

    // ブレンド更新
    void UpdateBlend(float deltaTime);

    // 通常更新
    void UpdateNormal(float deltaTime);

    // 行列の簡易補間（要素Lerp）
    Matrix4 LerpMatrix(const Matrix4& a, const Matrix4& b, float t);

private:
    std::shared_ptr<class Mesh> mMesh {};

    int   mAnimID      { 0 };
    float mPlayTime    { 0.0f };   // 秒
    float mNormalizedTime { 0.0f };
    float mPlayRate    { 1.0f };

    bool  mIsLooping   { true };
    bool  mIsPaused    { false };
    bool  mIsFinished  { false };
    AnimFlags mFlags   { AnimFlags::None };

    // PlayOnce 用
    int   mNextAnimID  { -1 };     // >=0 なら PlayOnce 中

    // 初期姿勢・終端姿勢を評価したときの Mesh の世代。0 は未評価。
    uint32_t mHeldPoseRevision { 0 };
    std::vector<Matrix4> mFinalMatrices {};
    // ブレンド元は出力に直接評価し、遷移先だけ作業領域を確保して再利用する。
    std::vector<Matrix4> mBlendTarget {};

    BlendInfo mBlend {};
};

} // namespace toy
