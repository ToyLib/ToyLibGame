#include "Audio/SoundMixer.h"
#include "MusicPlayer.h"
#include "SoundEffectPlayer.h"
#include <algorithm>

namespace toy {

SoundMixer::SoundMixer(AssetManager* assetManager)
    : mDevice(std::make_unique<detail::AudioDevice>())
    , mMusic(std::make_unique<detail::MusicPlayer>(assetManager, *mDevice))
    , mEffects(std::make_unique<detail::SoundEffectPlayer>(assetManager, *mDevice))
{
}

SoundMixer::~SoundMixer() = default;

//--------------------------------------
// OpenAL 初期化 / 後始末
//--------------------------------------
void SoundMixer::InitOpenAL()
{
    mDevice->Open(mMasterVolume);
}

void SoundMixer::ShutdownOpenAL()
{
    mMusic->Shutdown();
    mEffects->Clear();
    mDevice->Close();
}

//--------------------------------------
// 全体設定
//--------------------------------------
void SoundMixer::SetSoundEnable(bool enable)
{
    mEffects->SetEnabled(enable);
}

void SoundMixer::SetMasterVolume(float volume)
{
    mMasterVolume = std::clamp(volume, 0.0f, 1.0f);

    // 再生中の SE、ループ音、BGM にも一度だけ適用する。
    mDevice->SetVolume(mMasterVolume);
}

//--------------------------------------
// BGM ロード / 再生制御
//--------------------------------------
void SoundMixer::SetBGMEnable(bool enable) { mMusic->SetBGMEnable(enable); }
void SoundMixer::SetBgmVolume(float volume) { mMusic->SetBgmVolume(volume); }
float SoundMixer::GetBgmVolume() const { return mMusic->GetBgmVolume(); }
bool SoundMixer::LoadBGM(const std::string& file) { return mMusic->LoadBGM(file); }
void SoundMixer::PlayBGM() { mMusic->PlayBGM(); }
void SoundMixer::StopBGM() { mMusic->StopBGM(); }
bool SoundMixer::PlaySceneBGM(const std::string& file, float volume, float fade)
{
    return mMusic->PlaySceneBGM(file, volume, fade);
}
void SoundMixer::StopSceneBGM() { mMusic->StopSceneBGM(); }
bool SoundMixer::PlayBGMOverride(const std::string& file, float volume, float fade)
{
    return mMusic->PlayBGMOverride(file, volume, fade);
}
void SoundMixer::ClearBGMOverride() { mMusic->ClearBGMOverride(); }
bool SoundMixer::PreviewBGM(const std::string& file, float volume, float fade)
{
    return mMusic->PreviewBGM(file, volume, fade);
}
void SoundMixer::SetPreviewVolume(float volume) { mMusic->SetPreviewVolume(volume); }
void SoundMixer::StopBGMPreview() { mMusic->StopBGMPreview(); }
bool SoundMixer::IsPreviewingBGM() const { return mMusic->IsPreviewingBGM(); }

//--------------------------------------
// 効果音（ワンショット）
//--------------------------------------
void SoundMixer::PlaySoundEffect2D(const std::string& fileName, float volumeScale)
{
    mEffects->Play(fileName, volumeScale, nullptr);
}

void SoundMixer::PlaySoundEffect3D(const std::string& fileName, const Vector3& position, float volumeScale)
{
    mEffects->Play(fileName, volumeScale, &position);
}

AudioStats SoundMixer::GetStats() const
{
    AudioStats stats;
    stats.ready = mDevice->Ready();
    stats.masterVolume = mMasterVolume;
    mMusic->FillStats(stats);
    mEffects->FillStats(stats);
    return stats;
}

void SoundMixer::Update(float deltaTime, const Matrix4& invViewMatrix)
{
    if (!mDevice->Ready()) return;
    detail::UpdateListener(invViewMatrix);
    mMusic->Update(deltaTime);
    mEffects->Update();
}

} // namespace toy
