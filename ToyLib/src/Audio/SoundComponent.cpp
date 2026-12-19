// Audio/SoundComponent.cpp
#include "Audio/SoundComponent.h"
#include "SourcePosition.h"

#include "Engine/Core/Actor.h"
#include "Engine/Core/Application.h"
#include "Asset/AssetManager.h"
#include "Asset/Audio/SoundEffect.h"
#include "Render/IRenderer.h"
#include "Utils/MathUtil.h"
#include <iostream>

namespace toy {

SoundComponent::SoundComponent(Actor* owner, int updateOrder)
    : Component(owner, updateOrder)
    , mVolume(1.0f)
    , mIsLoop(false)
    , mAutoPlay(false)
    , mUse3DSound(false)
    , mIsExclusive(false)
    , mHasPlayed(false)
    , mSource(0)
{
}

SoundComponent::~SoundComponent()
{
    // 自前のソースを停止・破棄
    Stop();
    if (mSource != 0)
    {
        alDeleteSources(1, &mSource);
        mSource = 0;
    }
}

//--------------------------------------
// 再生するサウンド（SE名）を指定
//--------------------------------------
void SoundComponent::SetSound(const std::string& fileName)
{
    mSoundName = fileName;
}

void SoundComponent::Enable3DSound(bool use3DSound)
{
    if (mUse3DSound == use3DSound)
    {
        return;
    }
    mUse3DSound = use3DSound;
    // 再生中に 2D と 3D を切り替えた場合も、既存の音源に新しい定位設定を反映する。
    if (mSource)
    {
        ApplySpatialMode();
    }
}

void SoundComponent::ApplySpatialMode()
{
    if (!mUse3DSound)
    {
        detail::SetSource2D(mSource);
        return;
    }
    const auto& pos = GetOwner()->GetPosition();
    detail::SetSource3D(mSource, pos.x, pos.y, pos.z);
}

//--------------------------------------
// 再生開始
//--------------------------------------
void SoundComponent::Play()
{
    if (mSoundName.empty())
    {
        return;
    }
    
    // 排他再生モードなら、すでに再生中のときは無視
    if (mIsExclusive && IsPlaying())
    {
        return;
    }
    
    if (!alcGetCurrentContext()) return;
    auto* app    = GetOwner()->GetApp();
    auto* assets = app->GetAssetManager();
    const auto [soundMount, soundRelative] = assets->SplitPath(mSoundName);
    auto sound   = assets->GetSoundEffect(soundMount, soundRelative);
    if (!sound)
    {
        return;
    }
    // ソース生成（初回のみ）
    if (mSource == 0)
    {
        alGenSources(1, &mSource);
        if (!mSource)
        {
            return;
        }
    }

    // バッファ・ボリューム・ループ設定
    // 再生中のソースはバッファを交換できない。前回の参照を外す前に停止する。
    if (mBoundSound) Stop();
    alSourcei(mSource, AL_BUFFER, sound->GetBuffer());
    mBoundSound = std::move(sound);
    alSourcef(mSource, AL_GAIN, mVolume);
    alSourcei(mSource, AL_LOOPING, mIsLoop ? AL_TRUE : AL_FALSE);

    ApplySpatialMode();

    // 再生開始
    alSourcePlay(mSource);
}

//--------------------------------------
// 再生停止
//--------------------------------------
void SoundComponent::Stop()
{
    if (mSource != 0)
    {
        alSourceStop(mSource);
        alSourcei(mSource, AL_BUFFER, 0);
        mBoundSound.reset();
    }
}

//--------------------------------------
// 再生中かどうか
//--------------------------------------
bool SoundComponent::IsPlaying() const
{
    if (mSource == 0)
    {
        return false;
    }
    
    ALint state = 0;
    alGetSourcei(mSource, AL_SOURCE_STATE, &state);
    return (state == AL_PLAYING);
}

//--------------------------------------
// 毎フレーム更新
//--------------------------------------
void SoundComponent::Update(float)
{
    // 自動再生フラグが立っていて、まだ未再生なら一度だけ再生
    if (mAutoPlay && !mHasPlayed)
    {
        Play();
        mHasPlayed = true;
    }

    if (mBoundSound && !IsPlaying()) Stop();
    if (mUse3DSound && mBoundSound)
    {
        const auto& pos = GetOwner()->GetPosition();
        alSource3f(mSource, AL_POSITION, pos.x, pos.y, pos.z);
    }
}

} // namespace toy
