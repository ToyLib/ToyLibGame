# 第7章 Environment

[API リファレンス目次](README.md)

空や天候の描画を組み立てます。天候に応じた空の見た目と画面オーバーレイを `WeatherManager` で連動させられます。

## 空と天候

| API | 挙動 |
|---|---|
| `SkyDomeComponent::SetLightingManager(manager)` | 空の描画で参照するライティングマネージャーを設定します。 |
| `WeatherDomeComponent::SetWeatherType(weather)` | ドームで描く空の天候を設定します。 |
| `WeatherOverlayComponent::SetRainAmount(v)` / `SetFogAmount(v)` / `SetSnowAmout(v)` | 画面オーバーレイの雨、霧、雪の強さを設定します。 |
| `WeatherManager::SetWeatherDome(dome)` / `SetWeatherOverlay(overlay)` | マネージャーが操作するコンポーネントを指定します。 |
| `WeatherManager::ChangeWeather(weather)` / `Update(deltaTime)` | 天候を変更し、空やオーバーレイへ反映します。 |

`WeatherManager` は指定された Component を参照します。マネージャーを使う構成ではゲーム側から毎フレーム `Update()` を呼び、太陽・月の方向と現在の天候をオーバーレイへ反映します。

[SkyDomeComponent.h](../../../ToyLib/include/Environment/SkyDomeComponent.h) · [SkyDomeMeshGenerator.h](../../../ToyLib/include/Environment/SkyDomeMeshGenerator.h) · [WeatherDomeComponent.h](../../../ToyLib/include/Environment/WeatherDomeComponent.h) · [WeatherOverlayComponent.h](../../../ToyLib/include/Environment/WeatherOverlayComponent.h) · [WeatherManager.h](../../../ToyLib/include/Environment/WeatherManager.h) · [WeatherTypes.h](../../../ToyLib/include/Environment/WeatherTypes.h)

## 宇宙の背景

[SpaceDomeComponent](../../../ToyLib/include/Environment/SpaceDomeComponent.h) はカメラを中心に全天球の星空を描きます。時刻や照明は変更しません。星と天の川の生成処理は WeatherDome の夜空と共通です。同じカメラに表示するドームは一つにしてください。

```cpp
auto* space = actor.CreateComponent<toy::SpaceDomeComponent>();
toy::SpaceDomeSettings settings;
settings.rotationSpeed = 0.0f; // 回転を止める
space->SetSettings(settings);
```

ToyKit では **F10 → Environment → Time & weather → Sky → Space** で選択します。既存の `Environment.json` に追加する例です。

```json
{
  "sky": {
    "type": "Space",
    "starDensity": 0.8,
    "starBrightness": 1.2,
    "nebulaStrength": 0.5,
    "rotationSpeed": 0.01
  }
}
```

星の密度は 0〜1、明るさは 0〜5、星雲の強さは 0〜3、回転速度は −1〜1 rad/s です。負の速度で逆回転します。星雲の強さを 0 にすると星だけが残ります。Space の間は天候オーバーレイが非表示になり、Weather に戻すと元の設定を使います。`sky` がないファイルでは `weather.dome` が true なら Weather、false なら None として扱います。

## 雪のフィールド

| API | 挙動 |
|---|---|
| `SnowFieldComponent::SetEnabled(enabled)` / `SetIntensity(v)` | 雪のフィールドの有効化と強さを設定します。 |
| `SetWind(wind)` / `SetFallSpeed(v)` / `SetAreaSize(size)` | 風、落下速度、雪を配置する範囲を設定します。 |

`SnowFieldComponent` の設定は雪のオーバーレイとは別に行います。

[SnowFieldComponent.h](../../../ToyLib/include/Environment/SnowFieldComponent.h)

## 使用例

生成済みのドームとオーバーレイを登録し、雨に切り替えます。

```cpp
#include "ToyLib.h"

void StartRain(toy::WeatherManager& weather,
               toy::WeatherDomeComponent& dome,
               toy::WeatherOverlayComponent& overlay)
{
    weather.SetWeatherDome(&dome);
    weather.SetWeatherOverlay(&overlay);
    weather.ChangeWeather(toy::WeatherType::RAIN);
}
```
