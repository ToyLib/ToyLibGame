// Audio/SoundMixer.h
#pragma once

#include <string>
#include <memory>

#include "Utils/MathUtil.h"      // Matrix4 / Vector3

namespace toy {
namespace detail { class MusicPlayer; class AudioDevice; class SoundEffectPlayer; }

// F7 の表示時にだけ取得する。ファイル名はマウント先の絶対パスを含まない。
struct AudioStats
{
    struct Track
    {
        std::string file;
        bool playing{};
        bool paused{};
    };
    Track scene, overrideTrack, preview;
    bool ready{}, effectsEnabled{}, musicEnabled{};
    float masterVolume{}, bgmVolume{};
    unsigned oneShots{}, components{};
};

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
    bool IsPreviewingBGM() const;
    
    // 効果音のワンショット再生
    void PlaySoundEffect2D(const std::string& fileName, float volumeScale = 1.0f);
    // 再生開始時のワールド座標に固定。Actor に追従させる場合は SoundComponent を使う。
    void PlaySoundEffect3D(const std::string& fileName, const Vector3& position, float volumeScale = 1.0f);
    
    // 毎フレーム呼び出し
    //  - BGM のストリーミング更新
    //  - カメラ位置（invViewMatrix）からリスナー位置・向きを更新
    void Update(float deltaTime, const Matrix4& invViewMatrix);
    
    float GetMasterVolume() const { return mMasterVolume; }
    float GetBgmVolume() const;
    AudioStats GetStats() const;
    
    // OpenAL 初期化/終了
    void InitOpenAL();
    void ShutdownOpenAL();

private:
    friend class SoundComponent;
    // メンバーは逆順に破棄され、デバイスはすべての再生ソースより長く生存する。
    std::unique_ptr<detail::AudioDevice> mDevice;
    std::unique_ptr<detail::MusicPlayer> mMusic;
    std::unique_ptr<detail::SoundEffectPlayer> mEffects;
    float mMasterVolume{1.0f};
};

} // namespace toy
