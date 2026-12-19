#include "Audio/SoundComponent.h"
#include "Audio/SoundMixer.h"
#include "SoundEffectPlayer.h"
#include "Engine/Core/Actor.h"
#include "Engine/Core/Application.h"

namespace toy {

SoundComponent::SoundComponent(Actor* owner, int updateOrder)
    : Component(owner, updateOrder)
{
}

SoundComponent::~SoundComponent() { Stop(); }

void SoundComponent::SetSound(const std::string& fileName)
{
    mSoundName = fileName;
}

void SoundComponent::SetVolume(float volume)
{
    mVolume = std::clamp(volume, 0.f, 1.f);
    if (auto voice = mVoice.lock()) voice->SetVolume(mVolume);
}

void SoundComponent::SetLoop(bool loop)
{
    mIsLoop = loop;
    if (auto voice = mVoice.lock()) voice->SetLoop(loop);
}

const Vector3* SoundComponent::SpatialPosition() const
{
    return mUse3DSound ? &GetOwner()->GetPosition() : nullptr;
}

void SoundComponent::Enable3DSound(bool use3DSound)
{
    mUse3DSound = use3DSound;
    if (auto voice = mVoice.lock()) voice->SetSpatial(SpatialPosition());
}

void SoundComponent::Play()
{
    if (mSoundName.empty() || (mIsExclusive && IsPlaying())) return;
    if (auto* mixer = GetOwner()->GetApp()->GetSoundMixer())
        mixer->mEffects->Play(mSoundName, mVolume, SpatialPosition(), &mVoice, mIsLoop);
}

void SoundComponent::Stop()
{
    if (auto voice = mVoice.lock()) voice->Stop();
    mVoice.reset();
}

bool SoundComponent::IsPlaying() const
{
    auto voice = mVoice.lock();
    return voice && voice->Playing();
}

void SoundComponent::Update(float)
{
    if (mAutoPlay && !mHasPlayed)
    {
        Play();
        mHasPlayed = true;
    }
    if (mUse3DSound)
    {
        if (auto voice = mVoice.lock()) voice->Move(GetOwner()->GetPosition());
    }
}

} // namespace toy
