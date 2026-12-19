#include "MusicPlayer.h"
#include "AudioDevice.h"
#include "AudioSource.h"
// Audio/SoundMixer.cpp
#include "Utils/Log.h"
#include "Audio/SoundMixer.h"
#include "SourcePosition.h"

#include "Asset/AssetManager.h"
#include "Asset/Audio/Music.h"
#include "Asset/Audio/SoundEffect.h"

#include <cstdio>
#include <algorithm>

namespace toy {

SoundMixer::SoundMixer(AssetManager* assetManager) : mAssetManager(assetManager),
    mDevice(std::make_unique<detail::AudioDevice>()),
    mMusic(std::make_unique<detail::MusicPlayer>(assetManager, *mDevice)) {}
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
    mOneShotSources.clear();
    mDevice->Close();
}

//--------------------------------------
// 全体設定
//--------------------------------------
void SoundMixer::SetSoundEnable(bool enable)
{
    mSoundEnabled = enable;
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
    PlayOneShot(fileName, volumeScale, nullptr);
}

void SoundMixer::PlaySoundEffect3D(const std::string& fileName, const Vector3& position, float volumeScale)
{
    PlayOneShot(fileName, volumeScale, &position);
}

void SoundMixer::PlayOneShot(const std::string& fileName, float volumeScale, const Vector3* position)
{
    if (!mDevice->Ready() || !mSoundEnabled)
    {
        return;
    }

    const auto [soundMount, soundRelative] = mAssetManager->SplitPath(fileName);
    auto se = mAssetManager->GetSoundEffect(soundMount, soundRelative);
    if (!se)
    {
        return;
    }

    auto source = std::make_unique<detail::AudioSource>();
    if (!source->Create()) return;
    const auto src = source->Id();
    alSourcei(src, AL_BUFFER, se->GetBuffer());
    alSourcef(src, AL_GAIN, std::clamp(volumeScale, 0.0f, 1.0f));
    if (position)
    {
        detail::SetSource3D(src, position->x, position->y, position->z);
    }
    else
    {
        detail::SetSource2D(src);
    }

    alSourcePlay(src);
    mOneShotSources.push_back({std::move(se), std::move(source)});
}

//--------------------------------------
// 毎フレーム更新
//  - リスナー位置更新（カメラの invViewMatrix ベース）
//  - BGM ストリーミング
//  - 再生終了した SE ソースの削除
//--------------------------------------
void SoundMixer::Update(float deltaTime,
                        const Matrix4& invViewMatrix)
{
    if (!mDevice->Ready())
    {
        return;
    }
    detail::UpdateListener(invViewMatrix);

    mMusic->Update(deltaTime);

    //====================
    // SE ソースの掃除
    //====================
    std::erase_if(mOneShotSources, [](const OneShot& shot) {
        if (shot.source->State() != AL_STOPPED) return false;
        shot.source->Reset();
        return true;
    });
}

} // namespace toy
