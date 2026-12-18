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
    ALuint source                    { 0 };
    static constexpr int bufferCount { 4 };
    ALuint buffers[bufferCount]{};
    alignas(short) unsigned char pcm[32 * 1024]{};
    float volume    { 1 };
    float fadeInSec { 0 };
    float elapsed   { 0 };

    ~Stream()
    {
        if (source)
        {
            alDeleteSources(1, &source);
        }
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
        alSourceQueueBuffers(source, 1, &buffer);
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
        alGenSources(1, &source);
        if (!source)
        {
            return false;
        }
        alGenBuffers(bufferCount, buffers);
        if (!buffers[0])
        {
            return false;
        }
        detail::SetSource2D(source);
        music->Rewind();
        for (auto buffer : buffers)
        {
            if (!Queue(buffer))
            {
                return false;
            }
        }
        ALint queued = 0;
        alGetSourcei(source, AL_BUFFERS_QUEUED, &queued);
        return queued > 0;
    }

    void Gain(float global) const
    {
        const float fade = fadeInSec > 0 ? std::min(1.f, elapsed / fadeInSec) : 1.f;
        alSourcef(source, AL_GAIN, global * volume * fade);
    }

    void Update(float dt, float global)
    {
        if (elapsed < fadeInSec)
        {
            elapsed += dt;
            Gain(global);
        }
        ALint processed = 0;
        alGetSourcei(source, AL_BUFFERS_PROCESSED, &processed);
        while (processed-- > 0)
        {
            ALuint buffer = 0;
            alSourceUnqueueBuffers(source, 1, &buffer);
            Queue(buffer);
        }
        ALint state = 0;
        alGetSourcei(source, AL_SOURCE_STATE, &state);
        if (state != AL_PLAYING)
        {
            alSourcePlay(source);
        }
    }
};

SoundMixer::SoundMixer(AssetManager* assetManager) : mAssetManager(assetManager) {}
SoundMixer::~SoundMixer() = default;

//--------------------------------------
// OpenAL 初期化 / 後始末
//--------------------------------------
void SoundMixer::InitOpenAL()
{
    // 既定のデバイスを開く
    mDevice = alcOpenDevice(nullptr);
    if (!mDevice)
    {
        toy::LogError("[SoundMixer] Failed to open device");
        return;
    }

    // コンテキスト作成
    mContext = alcCreateContext(mDevice, nullptr);
    if (!mContext)
    {
        toy::LogError("[SoundMixer] Failed to create context");
        alcCloseDevice(mDevice);
        mDevice = nullptr;
        return;
    }

    alcMakeContextCurrent(mContext);
    alListenerf(AL_GAIN, mMasterVolume);

    // 距離減衰モデル（デフォルト: 逆数距離 + クランプ）
    alDistanceModel(AL_INVERSE_DISTANCE_CLAMPED);

    ALenum err = alGetError();
    if (err != AL_NO_ERROR)
    {
        toy::LogError("[SoundMixer] OpenAL error after init: 0x%x", static_cast<unsigned>(err));
    }
}

void SoundMixer::ShutdownOpenAL()
{
    
    // BGM ソース・バッファ片付け
    StopBGM();
    mLoadedBGM.reset();

    // SE 用ワンショットソースの片付け
    for (ALuint src : mOneShotSources)
    {
        alSourceStop(src);
        alDeleteSources(1, &src);
    }
    mOneShotSources.clear();

    
    if (mContext)
    {
        alcMakeContextCurrent(nullptr);
        alcDestroyContext(mContext);
        mContext = nullptr;
    }
    if (mDevice)
    {
        alcCloseDevice(mDevice);
        mDevice = nullptr;
    }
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
    if (mContext)
    {
        alListenerf(AL_GAIN, mMasterVolume);
    }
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
        alSourcePause(previous->source);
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
    if (!mBgmEnabled || !mContext || !mLoadedBGM)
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
    if (!mBgmEnabled || !mContext)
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
    if (!mBgmEnabled || !mContext)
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
    if (!mSoundEnabled)
    {
        return;
    }

    const auto [soundMount, soundRelative] = mAssetManager->SplitPath(fileName);
    auto se = mAssetManager->GetSoundEffect(soundMount, soundRelative);
    if (!se)
    {
        return;
    }
    
    // 1 回使い捨てソースを生成
    ALuint src = 0;
    alGenSources(1, &src);
    if (!src)
    {
        return;
    }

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
    mOneShotSources.push_back(src);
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
    if (!mContext)
    {
        return;
    }
    //====================
    // リスナー更新
    //====================
    Vector3 pos      = invViewMatrix.GetTranslation();
    Vector3 up       = invViewMatrix.GetYAxis();
    Vector3 forward  = invViewMatrix.GetZAxis();   // 左手系: +Z が奥 → 手前が前向きなので -Z を前とみなす
    forward = forward * -1.0f;

    alListener3f(AL_POSITION, pos.x, pos.y, pos.z);

    float ori[6] = {
        forward.x, forward.y, forward.z,
        up.x,      up.y,      up.z
    };
    alListenerfv(AL_ORIENTATION, ori);

    float vel[3] = {0, 0, 0};
    alListenerfv(AL_VELOCITY, vel);

    //====================
    // BGM ストリーミング
    //====================
    if (auto* stream = ActiveStream())
    {
        stream->Update(deltaTime, mBgmVolume);
    }

    //====================
    // SE ソースの掃除
    //====================
    std::vector<ALuint> alive;
    alive.reserve(mOneShotSources.size());

    for (ALuint src : mOneShotSources)
    {
        ALint state = 0;
        alGetSourcei(src, AL_SOURCE_STATE, &state);

        if (state == AL_STOPPED)
        {
            alDeleteSources(1, &src);
        }
        else
        {
            alive.push_back(src);
        }
    }

    mOneShotSources.swap(alive);
}

} // namespace toy
