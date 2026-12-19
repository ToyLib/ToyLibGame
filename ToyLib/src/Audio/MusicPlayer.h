#pragma once

#include "Audio/SoundMixer.h"
#include "MusicStream.h"
#include "AudioDevice.h"

namespace toy {
class AssetManager;
namespace detail {

// 優先順位と復帰先はプレイヤーが管理し、各曲のキューはストリームに任せる。
class MusicPlayer
{
public:
    MusicPlayer(AssetManager* assets, AudioDevice& device) : mAssetManager(assets), mDevice(device) {}
    void SetBGMEnable(bool enable);
    void SetBgmVolume(float volume);
    float GetBgmVolume() const { return mBgmVolume; }
    bool LoadBGM(const std::string& fileName);
    void PlayBGM();
    void StopBGM();
    bool PlaySceneBGM(const std::string& file, float volume, float fadeInSec);
    void StopSceneBGM();
    bool PlayBGMOverride(const std::string& file, float volume, float fadeInSec);
    void ClearBGMOverride();
    bool PreviewBGM(const std::string& file, float volume, float fadeInSec);
    void SetPreviewVolume(float volume);
    void StopBGMPreview();
    bool IsPreviewingBGM() const { return bool(mPreview); }
    void FillStats(AudioStats& stats) const;
    void Shutdown() { StopBGM(); mLoadedBGM.reset(); }
    void Update(float dt)
    {
        if (auto* stream = ActiveStream()) stream->Update(dt, mBgmVolume);
    }

private:
    MusicStream* ActiveStream() const;
    void ReplaceStream(std::unique_ptr<MusicStream>& slot, std::unique_ptr<MusicStream> next);
    bool Start(std::unique_ptr<MusicStream>& slot, std::shared_ptr<Music> music, float volume, float fade);
    std::shared_ptr<Music> Find(const std::string& file);

    AssetManager* mAssetManager;
    AudioDevice& mDevice;
    std::unique_ptr<MusicStream> mPreview, mOverride, mSceneMusic;
    std::shared_ptr<Music> mLoadedBGM;
    bool mBgmEnabled{true};
    float mBgmVolume{1};
};

} // namespace detail
} // namespace toy
