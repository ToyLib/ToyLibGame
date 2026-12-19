#include "Animation/AnimationPlayer.h"
#include "Asset/Geometry/Mesh.h"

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

} // namespace

void PoseBlender::Mix(LocalPose& pose, const LocalPose& target, float weight)
{
    if (pose.size() != target.size() || weight <= 0.f) return;
    if (weight >= 1.f)
    {
        pose = target;
        return;
    }
    for (size_t i = 0; i < pose.size(); ++i)
    {
        auto& a = pose[i];
        const auto& b = target[i];
        if (!a.animated && !b.animated) continue;
        a.position = Vector3::Lerp(a.position, b.position, weight);
        a.rotation = Quaternion::Slerp(a.rotation, b.rotation, weight);
        a.scale = Vector3::Lerp(a.scale, b.scale, weight);
        a.animated = true;
    }
}

AnimationPlayer::AnimationPlayer(std::shared_ptr<Mesh> mesh)
    : mMesh(std::move(mesh))
{
}

bool AnimationPlayer::Valid(int clip) const
{
    return mMesh && clip >= 0 && size_t(clip) < mMesh->GetAnimationClips().size();
}

int AnimationPlayer::Find(std::string_view name) const
{
    if (!mMesh || name.empty()) return -1;
    const auto& clips = mMesh->GetAnimationClips();
    for (size_t i = 0; i < clips.size(); ++i)
        if (clips[i].mName == name) return static_cast<int>(i);
    return -1;
}

void AnimationPlayer::SetSpeed(float speed)
{
    if (std::isfinite(speed) && speed >= 0.f) mSpeed = speed;
}

void AnimationPlayer::Start(int clip, bool loop, int next, AnimFlags flags)
{
    mState = {};
    mState.clip = clip;
    mState.loop = loop;
    mState.next = next;
    mState.flags = flags;
    mPaused = false;
    mFade = {};
}

void AnimationPlayer::Play(int clip, AnimFlags flags)
{
    if (!Valid(clip)) return;
    if (mState.clip == clip && mState.loop && !mPaused && mFade.source < 0)
    {
        mState.flags = flags;
        return;
    }
    Start(clip, true, -1, flags);
}

void AnimationPlayer::PlayOnce(int clip, int next, AnimFlags flags)
{
    if (Valid(clip)) Start(clip, false, Valid(next) ? next : -1, flags);
}

void AnimationPlayer::CrossFade(int clip, float duration, AnimFlags flags)
{
    if (!Valid(clip) || !std::isfinite(duration)) return;
    if (duration < .0001f || !Valid(mState.clip))
    {
        Play(clip, flags);
        return;
    }
    if (clip == mState.clip && mState.loop)
    {
        mState.flags = flags;
        Resume();
        return;
    }
    // 割り込み時は直前に描画した混合姿勢を固定し、遷移を重ねてもバッファ数を一定にする。
    Fade fade;
    fade.source = mState.clip;
    fade.sourceTime = mState.time;
    fade.duration = duration;
    fade.frozen = (mFade.source >= 0 || !mState.loop) && !mPose.empty()
                  && mRevision == mMesh->GetPoseRevision();
    if (fade.frozen) mSource = mPose;
    Start(clip, true, -1, flags);
    mFade = fade;
}

void AnimationPlayer::Update(float dt)
{
    if (!mMesh || mPaused || !std::isfinite(dt) || dt < 0.f) return;
    const auto revision = mMesh->GetPoseRevision();
    if (mRevision && mRevision != revision) mFade = {};
    if (mRevision == revision && (mState.finished || !Valid(mState.clip))) return;
    mRevision = revision;
    const auto& rig = mMesh->Rig();
    if (!Valid(mState.clip))
    {
        mPose.clear();
        SkeletonEvaluator::Evaluate(rig, mPose, mPalette);
        return;
    }

    const auto& clips = mMesh->GetAnimationClips();
    float step = dt * mSpeed;
    const float duration = clips[mState.clip].mDurationSeconds;
    if (!mState.loop && (mState.finished || mState.time + step >= duration))
    {
        if (Valid(mState.next))
        {
            Start(mState.next, true, -1, AnimFlags::None);
            step = 0.f; // 復帰先の先頭を評価し、直前の単発再生の時間を持ち越さない。
        }
        else
        {
            mState.time = duration;
            mState.finished = true;
            mState.flags = AnimFlags::None;
        }
    }
    // 通常再生はフレーム開始時刻を評価する。速度は今回の増分だけに適用する。
    const auto& clip = clips[mState.clip];
    const float length = clip.mDurationSeconds;
    const float time = mState.loop ? LoopTime(mState.time, length) : mState.time;
    mState.progress = mState.finished ? 1.f : (length > 0.f ? time / length : 0.f);
    const auto* fixed = mFixedNode.empty() ? nullptr : &mFixedNode;
    AnimationSampler::SampleClip(rig, clip, time, fixed, mPose);
    // 表示中の姿勢と診断値を同じ時刻に揃える。最後の混合フレームでの
    // 割り込みにも、直前に描画した姿勢を使えるようにする。
    if (mFade.source >= 0 && mFade.elapsed >= mFade.duration) mFade = {};
    if (Valid(mFade.source))
    {
        if (!mFade.frozen)
        {
            const auto& source = clips[mFade.source];
            AnimationSampler::SampleClip(rig, source, LoopTime(mFade.sourceTime, source.mDurationSeconds),
                                         fixed, mSource);
            mFade.sourceTime += step;
        }
        mFade.weight = mFade.elapsed / mFade.duration;
        PoseBlender::Mix(mPose, mSource, 1.f - mFade.weight);
        mFade.elapsed += dt;
    }
    SkeletonEvaluator::Evaluate(rig, mPose, mPalette);
    if (!mState.finished) mState.time = mState.loop ? LoopTime(time + step, length) : time + step;
}
} // namespace toy
