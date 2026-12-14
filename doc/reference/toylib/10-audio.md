# 第10章 Audio

[API リファレンス目次](README.md)

`SoundMixer` は BGM と手軽な効果音再生を扱います。Actor の位置にひもづく効果音には `SoundComponent` を使います。

## BGM と全体設定

| API | 挙動 |
|---|---|
| `Application::GetSoundMixer()` | ゲームのサウンドミキサーを取得します。 |
| `SoundMixer::LoadBGM(fileName)` | BGM を読み込み、成功時に `true` を返します。 |
| `PlayBGM()` / `StopBGM()` | 読み込んだ BGM の再生・停止を行います。 |
| `SetBGMEnable(enable)` / `SetSoundEnable(enable)` | ミキサーの BGM と効果音をそれぞれ有効・無効にします。 |
| `SetBgmVolume(volume)` / `SetMasterVolume(volume)` | BGM と全体の音量設定を操作します。BGM 音量は BGM だけ、全体音量は BGM と効果音に掛かります。起動時の値は `Application_Settings.json` の `sound.bgm_volume` / `sound.master_volume` で指定します。 |
| `PlaySoundEffect(fileName)` | ミキサーから効果音を再生します。 |

BGM と効果音はゲームのアセット基準パスから取得されます。アセット側の型は [Asset](03-asset.md) を参照してください。

[SoundMixer.h](../../../ToyLib/include/Audio/SoundMixer.h) · [Music.h](../../../ToyLib/include/Asset/Audio/Music.h) · [SoundEffect.h](../../../ToyLib/include/Asset/Audio/SoundEffect.h)

## Actor の効果音

| API | 挙動 |
|---|---|
| `SoundComponent::SetSound(fileName)` | 再生する効果音のファイル名を設定します。 |
| `Play()` / `Stop()` / `IsPlaying()` | 再生、停止、再生状態の確認を行います。 |
| `Enable3DSound(enable)` | 3D サウンドを有効・無効にします。 |
| `SetLoop(loop)` / `SetVolume(volume)` | 再生時のループと音量を設定します。 |
| `SetExclusive(exclusive)` | 有効にすると、すでに再生中の `Play()` をスキップします。 |

位置のある音源は、音を出す Actor へ Component を取り付けて使います。

[SoundComponent.h](../../../ToyLib/include/Audio/SoundComponent.h)

## 使用例

指定した BGM を読み込み、成功した場合に再生します。

```cpp
#include "ToyLib.h"

bool StartMusic(toy::Application& app, const std::string& path)
{
    auto* mixer = app.GetSoundMixer();
    if (!mixer->LoadBGM(path))
    {
        return false;
    }

    mixer->PlayBGM();
    return true;
}
```
