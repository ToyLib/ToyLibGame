#include "Animation/AnimationPlayer.h"
#include "Asset/Geometry/Mesh.h"

#include <algorithm>
#include <cmath>     // std::fmod
#include <utility>
#include <limits>

namespace toy {

namespace
{
    // 再生秒数を 1 周の範囲 [0, duration) に収める。長さ 0 のクリップは常に先頭を評価する。
    float LoopTime(float seconds, float duration)
    {
        if (duration <= 0.0f || seconds <= 0.0f) return 0.0f;
        const float time = std::fmod(seconds, duration);
        // 例: 0.5 秒を 0.1 秒で割ると丸め誤差で終端直前になる。
        const float tolerance = duration * std::numeric_limits<float>::epsilon();
        return duration - time <= tolerance ? 0.0f : time;
    }

    inline float Clamp01(float x)
    {
        if (x < 0.0f)
        {
            return 0.0f;
        }
        if (x > 1.0f)
        {
            return 1.0f;
        }
        return x;
    }
}

AnimationPlayer::AnimationPlayer(std::shared_ptr<Mesh> mesh)
    : mMesh(std::move(mesh))
{
}

//-------------------------------------------------------------
// ID 妥当性
//-------------------------------------------------------------
bool AnimationPlayer::IsValidAnimID(int animID) const
{
    if (!mMesh)
    {
        return false;
    }
    const auto& clips = mMesh->GetAnimationClips();
    return (animID >= 0 && animID < static_cast<int>(clips.size()));
}

//-------------------------------------------------------------
// Play
//  - 同じアニメ＋同じループ状態で、停止中でなければ何もしない
//  - ここを「状態の正規化ポイント」にする（PlayOnce/Blend の残骸を消す）
//-------------------------------------------------------------
void AnimationPlayer::Play(int animID, bool loop, AnimFlags flags)
{
    if (!IsValidAnimID(animID))
    {
        return;
    }

    // 同じモーションの再指定でもフラグは反映する
    // （PlayOnce / Blend 中は下で再生し直すので、ここで更新してよい）
    mFlags = flags;

    if (mAnimID == animID && mIsLooping == loop && !mIsPaused && !mBlend.isBlending && mNextAnimID < 0)
    {
        return;
    }

    mAnimID      = animID;
    mNormalizedTime = 0.0f;
    mPlayTime    = 0.0f;
    mIsLooping   = loop;
    mIsPaused    = false;

    // PlayOnce 状態を必ずクリア
    mNextAnimID  = -1;
    mIsFinished  = false;

    // ブレンドも停止
    mBlend.Reset();
}

//-------------------------------------------------------------
// PlayOnce
//  - 非ループで animID を再生し、終わったら nextAnimID へ遷移
//-------------------------------------------------------------
void AnimationPlayer::PlayOnce(int animID, int nextAnimID, AnimFlags flags)
{
    if (!IsValidAnimID(animID))
    {
        return;
    }
    // nextAnimID は -1 なら「遷移なし」扱いでも良い
    if (nextAnimID >= 0 && !IsValidAnimID(nextAnimID))
    {
        // 遷移先が不正なら「遷移なし」に丸める
        nextAnimID = -1;
    }

    mAnimID      = animID;
    mNormalizedTime = 0.0f;
    mPlayTime    = 0.0f;
    mIsLooping   = false;
    mIsPaused    = false;
    mFlags       = flags;

    mNextAnimID  = nextAnimID;
    mIsFinished  = false;

    // ブレンド中なら解除（PlayOnce が優先）
    mBlend.Reset();
}

//-------------------------------------------------------------
// PlayBlend
//  - from → to へ duration 秒でブレンド
//  - ブレンド中は「見た目上」は補間結果を出力する
//-------------------------------------------------------------
void AnimationPlayer::PlayBlend(int fromAnimID, int toAnimID, float duration, AnimFlags flags)
{
    if (!IsValidAnimID(fromAnimID) || !IsValidAnimID(toAnimID))
    {
        return;
    }

    if (duration < 1e-4f)
    {
        // ほぼ瞬時なら普通に切り替え
        Play(toAnimID, true, flags);
        return;
    }

    // ブレンド開始
    mBlend.fromAnimID    = fromAnimID;
    mBlend.toAnimID      = toAnimID;
    mBlend.blendDuration = duration;
    mBlend.blendTime     = 0.0f;
    mBlend.isBlending    = true;
    mFlags               = flags;

    // 見た目上の「現在アニメ」は from にしておく（デバッグ用）
    mAnimID     = fromAnimID;
    mNormalizedTime = 0.0f;
    mPlayTime   = 0.0f;      // ブレンド開始時に再生時刻を先頭へ戻す。
    mIsPaused   = false;
    mIsFinished = false;

    // PlayOnce 状態を必ずクリア（状態が混ざるのを防ぐ）
    mNextAnimID = -1;

    // 遷移先はループ再生する。
    mIsLooping  = true;
}

//-------------------------------------------------------------
// Update
//  ブレンド中は UpdateBlend、そうでなければ UpdateNormal に委譲する。
//-------------------------------------------------------------
void AnimationPlayer::Update(float deltaTime)
{
    if (!mMesh || mIsPaused)
    {
        return;
    }

    if (mBlend.isBlending)
    {
        UpdateBlend(deltaTime);
    }
    else
    {
        UpdateNormal(deltaTime);
    }
}

//-------------------------------------------------------------
// ブレンド更新
//-------------------------------------------------------------
void AnimationPlayer::UpdateBlend(float deltaTime)
{
    // ブレンド係数（0→1）
    float t = (mBlend.blendDuration > 1e-6f) ? (mBlend.blendTime / mBlend.blendDuration) : 1.0f;
    t = Clamp01(t);

    const int fromID = mBlend.fromAnimID;
    const int toID   = mBlend.toAnimID;

    if (!IsValidAnimID(fromID) || !IsValidAnimID(toID))
    {
        // 不正になったらブレンド解除して安全側へ
        mBlend.Reset();
        return;
    }

    const auto& clips = mMesh->GetAnimationClips();
    const auto& fromAnim = clips[fromID];
    const auto& toAnim = clips[toID];
    // 両クリップに同じ再生秒数を渡し、それぞれの長さで折り返す。
    // ブレンド中に外部へ公開する正規化時刻は遷移元を基準にする。
    const float playSec = mPlayTime * mPlayRate;
    const float animTimeA = LoopTime(playSec, fromAnim.mDurationSeconds);
    const float animTimeB = LoopTime(playSec, toAnim.mDurationSeconds);
    mNormalizedTime = fromAnim.mDurationSeconds > 0.0f
        ? animTimeA / fromAnim.mDurationSeconds : 0.0f;

    std::vector<Matrix4> poseA;
    std::vector<Matrix4> poseB;

    mMesh->ComputePoseAtTime(animTimeA, fromAnim, poseA);
    mMesh->ComputePoseAtTime(animTimeB, toAnim,   poseB);

    // サイズ不一致の保険（基本は一致する想定）
    const size_t count = std::min(poseA.size(), poseB.size());
    mFinalMatrices.resize(count);

    for (size_t i = 0; i < count; ++i)
    {
        mFinalMatrices[i] = LerpMatrix(poseA[i], poseB[i], t);
    }

    // 時間更新
    mBlend.blendTime += deltaTime;
    mPlayTime        += deltaTime;

    // 完了判定
    if (mBlend.blendTime >= mBlend.blendDuration)
    {
        const int next = mBlend.toAnimID;
        mBlend.Reset();

        // ブレンド完了後は to を通常再生へ（フラグは引き継ぐ）
        Play(next, true, mFlags);
    }
}

//-------------------------------------------------------------
// 通常更新（ループ/非ループ/PlayOnce）
//-------------------------------------------------------------
void AnimationPlayer::UpdateNormal(float deltaTime)
{
    if (!IsValidAnimID(mAnimID))
    {
        // アニメ未設定ならバインドポーズにフォールバック
        if (mMesh)
        {
            mMesh->ComputeBindPose(mFinalMatrices);
        }
        return;
    }

    const auto& clips = mMesh->GetAnimationClips();
    const auto& anim = clips[mAnimID];
    const float duration = anim.mDurationSeconds;
    // 通常の姿勢は現在時刻で評価する。非ループ再生では次の更新で終端を越えるか先に調べ、
    // 先頭に折り返す前に最終姿勢の保持または次のクリップへの遷移を行う。
    const float curSeconds = mPlayTime * mPlayRate;
    const float nextSeconds = (mPlayTime + deltaTime) * mPlayRate;

    // 非ループ（PlayOnce含む）が終了したか
    if (!mIsLooping && duration > 0.0f && nextSeconds >= duration)
    {
        mIsFinished = true;

        // 次が指定されていれば遷移（遷移した瞬間に finished は Play() 内で false に戻る）
        if (mNextAnimID >= 0)
        {
            Play(mNextAnimID, true);
        }
        else
        {
            mNormalizedTime = 1.0f;
            mFlags = AnimFlags::None; // 止まった姿勢に残像を重ねない
            mMesh->ComputePoseAtTime(anim.mStopSeconds, anim, mFinalMatrices);
        }
        return;
    }

    // ループ/再生中：wrap して姿勢計算
    const float animTime = LoopTime(curSeconds, duration);
    mNormalizedTime = duration > 0.0f ? animTime / duration : 0.0f;
    mMesh->ComputePoseAtTime(animTime, anim, mFinalMatrices);

    // 時間更新
    mPlayTime += deltaTime;

    // ループの時は finished を立てない
    if (mIsLooping)
    {
        mIsFinished = false;
    }
}

//-------------------------------------------------------------
// 行列の線形補間（簡易）
//-------------------------------------------------------------
Matrix4 AnimationPlayer::LerpMatrix(const Matrix4& a, const Matrix4& b, float t)
{
    t = Clamp01(t);

    Matrix4 r;
    for (int i = 0; i < 4; ++i)
    {
        for (int j = 0; j < 4; ++j)
        {
            r.mat[i][j] = a.mat[i][j] * (1.0f - t) + b.mat[i][j] * t;
        }
    }
    return r;
}

} // namespace toy
