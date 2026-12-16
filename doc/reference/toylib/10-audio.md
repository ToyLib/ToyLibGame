# 第10章 Audio

[API リファレンス目次](README.md)

`SoundMixer` は BGM と手軽な効果音再生を扱います。Actor の位置にひもづく効果音には `SoundComponent` を使います。

ToyKit の [UI を登録したアプリ](12-engine-developer.md#imgui-の開発用パネル) では開発者モードの設定にかかわらず、ゲームウィンドウで **F12** を押すと音量パネルを開閉できます。**Master** は全体、**BGM** は音楽だけに適用されます。再生中の音にも即座に反映され、ゲームは停止しません。変更はその起動中のみ有効です。

## BGM と全体設定

ToyKit のシーン曲は [Environment の BGM](12-engine-developer.md#bgm) で設定します。戦闘などのイベントで一時的に曲を変える場合、次のようにミキサーを使えます。

```cpp
auto* mixer = GetApp()->GetSoundMixer();
// イベント開始時。音量倍率 0.8、フェードイン 1 秒。
mixer->PlayBGMOverride("BGM/Battle.ogg", 0.8f, 1.0f);

// イベント終了時に元の曲の続きに戻す。
mixer->ClearBGMOverride();
```

一時再生が失敗すると `false` を返し、元の曲は再生を続けます。演出用の曲は JSON に保存されず、シーン終了時に解除されます。

| API | 挙動 |
|---|---|
| `Application::GetSoundMixer()` | ゲームのサウンドミキサーを取得します。 |
| `SoundMixer::LoadBGM(fileName)` | BGM を読み込み、成功時に `true` を返します。 |
| `PlayBGM()` / `StopBGM()` | 読み込んだ BGM の再生・停止を行います。 |
| `SetBGMEnable(enable)` / `SetSoundEnable(enable)` | ミキサーの BGM と効果音をそれぞれ有効・無効にします。 |
| `SetBgmVolume(volume)` / `SetMasterVolume(volume)` | BGM と全体の音量設定を操作します。BGM 音量は BGM だけ、全体音量は BGM と効果音に掛かります。起動時の値は `Application_Settings.json` の `sound.bgm_volume` / `sound.master_volume` で指定します。 |
| `PlaySoundEffect2D(fileName, volumeScale)` | カメラの位置や向きに影響されない 2D 効果音を再生します。 |
| `PlaySoundEffect3D(fileName, position, volumeScale)` | 指定したワールド座標（`Vector3`）に音源を固定し、カメラとの位置関係に応じて定位と音量を変えます。 |

どちらも単発再生です。`volumeScale` は 0〜1 の範囲で指定し、省略時は 1 です。3D の定位にはモノラル WAV を使ってください。

```cpp
mixer->PlaySoundEffect2D("SE/Attack.wav");
mixer->PlaySoundEffect3D("SE/Hit.wav", hitPosition, 0.8f);
```

BGM と効果音はゲームのアセット基準パスから取得されます。アセット側の型は [Asset](03-asset.md) を参照してください。

[SoundMixer.h](../../../ToyLib/include/Audio/SoundMixer.h) · [Music.h](../../../ToyLib/include/Asset/Audio/Music.h) · [SoundEffect.h](../../../ToyLib/include/Asset/Audio/SoundEffect.h)

## Actor の効果音

| API | 挙動 |
|---|---|
| `SoundComponent::SetSound(fileName)` | 再生する効果音のファイル名を設定します。 |
| `Play()` / `Stop()` / `IsPlaying()` | 再生、停止、再生状態の確認を行います。 |
| `Enable3DSound(enable)` | 既定の `false` は 2D 再生です。`true` は Actor の位置に追従し、距離に応じて減衰します。再生中にも切り替えられます。 |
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
