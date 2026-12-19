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

// 1 曲分のデコーダとキュー。試聴中も元の曲のキューには触らない。
struct SoundMixer::Stream
{
    std::shared_ptr<Music> music;
    detail::AudioSource source;
    static constexpr int bufferCount { 4 };
    ALuint buffers[bufferCount]{};
    alignas(short) unsigned char pcm[32 * 1024]{};
    float volume    { 1 };
    float fadeInSec { 0 };
    float elapsed   { 0 };

    ~Stream()
    {
        source.Reset();
        if (buffers[0])
        {
            alDeleteBuffers(bufferCount, buffers);
        }
    }

    bool Queue(ALuint buffer)
    {
        auto bytes = music->ReadChunk(pcm, sizeof(pcm));
        if (!bytes)
        {
            music->Rewind();
            bytes = music->ReadChunk(pcm, sizeof(pcm));
        }
        // 先頭に戻してもデータがなければ、空のバッファをキューに積まずに終了する。
        if (!bytes)
        {
            return false;
        }
        const ALenum format = music->GetChannels() == 2 ? AL_FORMAT_STEREO16 : AL_FORMAT_MONO16;
        alBufferData(buffer, format, pcm, static_cast<ALsizei>(bytes), static_cast<ALsizei>(music->GetRate()));
        alSourceQueueBuffers(source.Id(), 1, &buffer);
        return true;
    }

    bool Init(std::shared_ptr<Music> track, float gain, float fade)
    {
        if (!track || (track->GetChannels() != 1 && track->GetChannels() != 2))
        {
            return false;
        }
        music = std::move(track);
        volume = std::clamp(gain, 0.f, 1.f);
        fadeInSec = fade;
        if (!source.Create()) return false;
        alGenBuffers(bufferCount, buffers);
        if (!buffers[0])
        {
            return false;
        }
        detail::SetSource2D(source.Id());
        music->Rewind();
        for (auto buffer : buffers)
        {
            if (!Queue(buffer))
            {
                return false;
            }
        }
        ALint queued = 0;
        alGetSourcei(source.Id(), AL_BUFFERS_QUEUED, &queued);
        return queued > 0;
    }

    void Gain(float global) const
    {
        const float fade = fadeInSec > 0 ? std::min(1.f, elapsed / fadeInSec) : 1.f;
        alSourcef(source.Id(), AL_GAIN, global * volume * fade);
    }

    void Update(float dt, float global)
    {
        if (elapsed < fadeInSec)
        {
            elapsed += dt;
            Gain(global);
        }
        ALint processed = 0;
        alGetSourcei(source.Id(), AL_BUFFERS_PROCESSED, &processed);
        while (processed-- > 0)
        {
            ALuint buffer = 0;
            alSourceUnqueueBuffers(source.Id(), 1, &buffer);
            Queue(buffer);
        }
        ALint state = 0;
        alGetSourcei(source.Id(), AL_SOURCE_STATE, &state);
        if (state != AL_PLAYING)
        {
            alSourcePlay(source.Id());
        }
    }
};

SoundMixer::SoundMixer(AssetManager* assetManager) : mAssetManager(assetManager),
    mDevice(std::make_unique<detail::AudioDevice>()) {}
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
    StopBGM();
    mLoadedBGM.reset();
    mOneShotSources.clear();
    mDevice->Close();
}

//--------------------------------------
// 全体設定
//--------------------------------------
void SoundMixer::SetBGMEnable(bool enable)
{
    mBgmEnabled = enable;
    if (!mBgmEnabled)
    {
        StopBGM();
    }
}

void SoundMixer::SetSoundEnable(bool enable)
{
    mSoundEnabled = enable;
}

void SoundMixer::SetBgmVolume(float volume)
{
    mBgmVolume = std::clamp(volume, 0.0f, 1.0f);

    if (auto* stream = ActiveStream())
    {
        stream->Gain(mBgmVolume);
    }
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
SoundMixer::Stream* SoundMixer::ActiveStream() const
{
    if (mPreview)
    {
        return mPreview.get();
    }
    return mOverride ? mOverride.get() : mSceneMusic.get();
}

void SoundMixer::ReplaceStream(std::unique_ptr<Stream>& slot, std::unique_ptr<Stream> next)
{
    auto* previous = ActiveStream();
    slot.swap(next); // 切り替えが終わるまで旧ストリームを保持する。
    auto* current = ActiveStream();
    if (current == previous)
    {
        return;
    }
    if (previous)
    {
        alSourcePause(previous->source.Id());
    }
    if (current)
    {
        current->Gain(mBgmVolume);
        current->Update(0, mBgmVolume);
    }
}

bool SoundMixer::LoadBGM(const std::string& fileName)
{
    const auto [musicMount, musicRelative] = mAssetManager->SplitPath(fileName);
    mLoadedBGM = mAssetManager->GetMusic(musicMount, musicRelative);
    return bool(mLoadedBGM);
}

void SoundMixer::PlayBGM()
{
    if (!mBgmEnabled || !mDevice->Ready() || !mLoadedBGM)
    {
        return;
    }
    auto stream = std::make_unique<Stream>();
    if (stream->Init(mLoadedBGM, 1, 0))
    {
        ReplaceStream(mSceneMusic, std::move(stream));
    }
}

bool SoundMixer::PlaySceneBGM(const std::string& file, float volume, float fadeInSec)
{
    if (!mBgmEnabled || !mDevice->Ready())
    {
        return false;
    }
    const auto [musicMount, musicRelative] = mAssetManager->SplitPath(file);
    auto music = mAssetManager->GetMusic(musicMount, musicRelative);
    if (!music)
    {
        return false;
    }
    if (mSceneMusic && mSceneMusic->music == music)
    {
        mSceneMusic->volume = std::clamp(volume, 0.f, 1.f);
        mSceneMusic->Gain(mBgmVolume);
        return true;
    }
    auto stream = std::make_unique<Stream>();
    if (!stream->Init(music, volume, fadeInSec))
    {
        return false;
    }
    ReplaceStream(mSceneMusic, std::move(stream));
    return true;
}

bool SoundMixer::StartTemporary(std::unique_ptr<Stream>& slot, const std::string& file, float volume, float fadeInSec)
{
    if (!mBgmEnabled || !mDevice->Ready())
    {
        return false;
    }
    // キャッシュ内の Music は再生位置を持つ。同じファイルを重ねる場合もデコーダを分ける。
    auto music = std::make_shared<Music>();
    auto stream = std::make_unique<Stream>();
    if (!music->Load(file, mAssetManager) || !stream->Init(music, volume, fadeInSec))
    {
        return false;
    }
    ReplaceStream(slot, std::move(stream));
    return true;
}

bool SoundMixer::PlayBGMOverride(const std::string& file, float volume, float fadeInSec)
{
    return StartTemporary(mOverride, file, volume, fadeInSec);
}

void SoundMixer::StopSceneBGM() { ReplaceStream(mSceneMusic, nullptr); }

void SoundMixer::ClearBGMOverride() { ReplaceStream(mOverride, nullptr); }

bool SoundMixer::PreviewBGM(const std::string& file, float volume, float fadeInSec)
{
    return StartTemporary(mPreview, file, volume, fadeInSec);
}

void SoundMixer::SetPreviewVolume(float volume)
{
    if (!mPreview)
    {
        return;
    }
    mPreview->volume = std::clamp(volume, 0.f, 1.f);
    mPreview->Gain(mBgmVolume);
}

void SoundMixer::StopBGMPreview() { ReplaceStream(mPreview, nullptr); }

void SoundMixer::StopBGM()
{
    mPreview.reset();
    mOverride.reset();
    mSceneMusic.reset();
}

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

    // BGM ストリーミング
    //====================
    if (auto* stream = ActiveStream())
    {
        stream->Update(deltaTime, mBgmVolume);
    }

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
