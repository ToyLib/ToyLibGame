// Audio/SoundMixer.h
#pragma once

#include <string>
#include <vector>
#include <memory>

#include <AL/al.h>
#include <AL/alc.h>

#include "Utils/MathUtil.h"      // Matrix4 / Vector3

namespace toy {
namespace detail { class AudioDevice; class AudioSource; }

//--------------------------------------
// サウンド制御クラス
//  - OpenAL を使った BGM/SE ミキサー
//  - AssetManager から Music/SoundEffect を取得して再生
//  - BGM はストリーミングで再生し、単発の効果音には SE 用の再生ソースを使う。
//--------------------------------------
class SoundMixer
{
public:
    // AssetManager は外部から渡す（所有権は持たない）
    SoundMixer(class AssetManager* assetManager);
    ~SoundMixer();
    
    // 有効/無効の切り替え（BGM/SE）
    void SetBGMEnable(bool enable);
    void SetSoundEnable(bool enable);
    
    // BGMボリューム（0.0〜1.0 を想定）
    void SetBgmVolume(float volume);
    void SetMasterVolume(float volume);
    
    // BGM 読み込み＆制御
    bool LoadBGM(const std::string& fileName);
    void PlayBGM();
    void StopBGM();
    // 同じ曲なら頭出しせず、シーン固有の音量だけを変更する。
    bool PlaySceneBGM(const std::string& file, float volume, float fadeInSec);
    void StopSceneBGM();
    // シーン曲は一時停止し、解除時には続きから再開する。
    bool PlayBGMOverride(const std::string& file, float volume = 1, float fadeInSec = 0);
    void ClearBGMOverride();
    bool PreviewBGM(const std::string& file, float volume, float fadeInSec);
    void SetPreviewVolume(float volume);
    void StopBGMPreview();
    bool IsPreviewingBGM() const { return bool(mPreview); }
    
    // 効果音のワンショット再生
    void PlaySoundEffect2D(const std::string& fileName, float volumeScale = 1.0f);
    // 再生開始時のワールド座標に固定。Actor に追従させる場合は SoundComponent を使う。
    void PlaySoundEffect3D(const std::string& fileName, const Vector3& position, float volumeScale = 1.0f);
    
    // 毎フレーム呼び出し
    //  - BGM のストリーミング更新
    //  - カメラ位置（invViewMatrix）からリスナー位置・向きを更新
    void Update(float deltaTime, const Matrix4& invViewMatrix);
    
    float GetMasterVolume() const { return mMasterVolume; }
    float GetBgmVolume() const { return mBgmVolume; }
    
    // OpenAL 初期化/終了
    void InitOpenAL();
    void ShutdownOpenAL();

private:
    
    void PlayOneShot(const std::string& fileName, float volumeScale, const Vector3* position);

    struct Stream;
    Stream* ActiveStream() const;
    void ReplaceStream(std::unique_ptr<Stream>& slot, std::unique_ptr<Stream> next);
    bool StartTemporary(std::unique_ptr<Stream>& slot, const std::string& file, float volume, float fadeInSec);

    class AssetManager* mAssetManager { nullptr };   // アセット取得用ポインタ（非所有）
    
    std::unique_ptr<detail::AudioDevice> mDevice;

    // 効果音（ワンショット再生用ソース群）
    // OpenAL が参照するバッファはソースの破棄まで保持する。
    struct OneShot
    {
        std::shared_ptr<class SoundEffect> sound;
        std::unique_ptr<detail::AudioSource> source;
    };
    std::vector<OneShot> mOneShotSources;

    // 試聴 → イベント演出 → 通常曲の順で優先。下の曲は再生位置を保持する。
    std::unique_ptr<Stream> mPreview, mOverride, mSceneMusic;
    std::shared_ptr<class Music> mLoadedBGM;

    // 共通設定（ミュート系／音量）
    bool  mBgmEnabled   { true };                      // BGM 全体の ON/OFF
    bool  mSoundEnabled { true };                      // 効果音 全体の ON/OFF
    float mBgmVolume       { 1.0f };                      // BGM全体ボリューム（効果音には影響しない）
    float mMasterVolume    { 1.0f };
};

} // namespace toy
