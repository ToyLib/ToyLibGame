#include "MusicPlayer.h"
#include <filesystem>
#include "Asset/AssetManager.h"

namespace toy::detail {

void MusicPlayer::FillStats(AudioStats& stats) const
{
    const auto describe = [](const std::unique_ptr<MusicStream>& stream) {
        AudioStats::Track track;
        if (stream)
        {
            track.file = std::filesystem::path(stream->music->GetFilePath()).filename().string();
            const auto state = stream->source.State();
            track.playing = state == AL_PLAYING;
            track.paused = state == AL_PAUSED;
        }
        return track;
    };
    stats.musicEnabled = mBgmEnabled;
    stats.bgmVolume = mBgmVolume;
    stats.scene = describe(mSceneMusic);
    stats.overrideTrack = describe(mOverride);
    stats.preview = describe(mPreview);
}

void MusicPlayer::SetBGMEnable(bool enable)
{
    mBgmEnabled = enable;
    if (!mBgmEnabled)
    {
        StopBGM();
    }
}

void MusicPlayer::SetBgmVolume(float volume)
{
    mBgmVolume = std::clamp(volume, 0.0f, 1.0f);

    if (auto* stream = ActiveStream())
    {
        stream->Gain(mBgmVolume);
    }
}

MusicStream* MusicPlayer::ActiveStream() const
{
    if (mPreview)
    {
        return mPreview.get();
    }
    return mOverride ? mOverride.get() : mSceneMusic.get();
}

void MusicPlayer::ReplaceStream(std::unique_ptr<MusicStream>& slot, std::unique_ptr<MusicStream> next)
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

std::shared_ptr<Music> MusicPlayer::Find(const std::string& file)
{
    const auto [mount, path] = mAssetManager->SplitPath(file);
    return mAssetManager->GetMusic(mount, path);
}

bool MusicPlayer::LoadBGM(const std::string& fileName)
{
    mLoadedBGM = Find(fileName);
    return bool(mLoadedBGM);
}

void MusicPlayer::PlayBGM()
{
    Start(mSceneMusic, mLoadedBGM, 1, 0);
}

bool MusicPlayer::PlaySceneBGM(const std::string& file, float volume, float fadeInSec)
{
    if (!mBgmEnabled || !mDevice.Ready()) return false;
    auto music = Find(file);
    if (mSceneMusic && mSceneMusic->music == music)
    {
        mSceneMusic->volume = std::clamp(volume, 0.f, 1.f);
        mSceneMusic->Gain(mBgmVolume);
        return true;
    }
    return Start(mSceneMusic, music, volume, fadeInSec);
}

bool MusicPlayer::Start(std::unique_ptr<MusicStream>& slot, std::shared_ptr<Music> music, float volume, float fade)
{
    if (!mBgmEnabled || !mDevice.Ready() || !music) return false;
    auto stream = std::make_unique<MusicStream>();
    if (!stream->Init(std::move(music), volume, fade)) return false;
    ReplaceStream(slot, std::move(stream));
    return true;
}

bool MusicPlayer::PlayBGMOverride(const std::string& file, float volume, float fadeInSec)
{
    return mBgmEnabled && mDevice.Ready() && Start(mOverride, Find(file), volume, fadeInSec);
}

void MusicPlayer::StopSceneBGM() { ReplaceStream(mSceneMusic, nullptr); }

void MusicPlayer::ClearBGMOverride() { ReplaceStream(mOverride, nullptr); }

bool MusicPlayer::PreviewBGM(const std::string& file, float volume, float fadeInSec)
{
    return mBgmEnabled && mDevice.Ready() && Start(mPreview, Find(file), volume, fadeInSec);
}

void MusicPlayer::SetPreviewVolume(float volume)
{
    if (!mPreview)
    {
        return;
    }
    mPreview->volume = std::clamp(volume, 0.f, 1.f);
    mPreview->Gain(mBgmVolume);
}

void MusicPlayer::StopBGMPreview() { ReplaceStream(mPreview, nullptr); }

void MusicPlayer::StopBGM()
{
    mPreview.reset();
    mOverride.reset();
    mSceneMusic.reset();
}

} // namespace toy::detail
