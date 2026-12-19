# 第7章 Environment

[機能目次](README.md) · [宣言索引](headers.md) · [RAW 教材](../../toylib/README.md)

空や天候の描画を組み立てます。天候に応じた空の見た目と画面オーバーレイを `WeatherManager` で連動させられます。

## 空と天候

空のコンポーネントは生成時にレンダラーのライティングマネージャーを取得します。

| API | 挙動 |
|---|---|
| `WeatherDomeComponent::SetWeatherType(weather)` | ドームで描く空の天候を設定します。 |
| `WeatherOverlayComponent::SetRainAmount(v)` / `SetFogAmount(v)` / `SetSnowAmount(v)` | 画面オーバーレイの雨、霧、雪の強さを設定します。 |
| `WeatherManager::SetWeatherDome(dome)` / `SetWeatherOverlay(overlay)` | マネージャーが操作するコンポーネントを指定します。 |
| `WeatherManager::ChangeWeather(weather)` / `Update(deltaTime)` | 天候を変更し、空やオーバーレイへ反映します。 |

`WeatherManager` は指定された Component を参照します。マネージャーを使う構成ではゲーム側から毎フレーム `Update()` を呼び、太陽・月の方向と現在の天候をオーバーレイへ反映します。

[SkyDomeComponent.h](../../../ToyLib/include/Environment/SkyDomeComponent.h) · [SkyDomeMeshGenerator.h](../../../ToyLib/include/Environment/SkyDomeMeshGenerator.h) · [WeatherDomeComponent.h](../../../ToyLib/include/Environment/WeatherDomeComponent.h) · [WeatherOverlayComponent.h](../../../ToyLib/include/Environment/WeatherOverlayComponent.h) · [WeatherManager.h](../../../ToyLib/include/Environment/WeatherManager.h) · [WeatherTypes.h](../../../ToyLib/include/Environment/WeatherTypes.h)

## 地面

[GroundPlaneComponent](../../../ToyLib/include/Environment/GroundPlaneComponent.h) は、初期状態でカメラの XZ 座標を中心に、一辺 2000 の水平な正方形を描きます。高さはワールド座標の Y = 0 です。遠くの端が見える場合は、霧の終了距離やカメラの描画距離に合わせて一辺を広げてください。

```cpp
auto* ground = actor.CreateComponent<toy::GroundPlaneComponent>();
ground->SetColor(Vector3(0.35f, 0.48f, 0.25f));
ground->SetHeight(0.0f);
ground->SetSize(2000.0f);
ground->SetTileSize(10.0f); // テクスチャを1回繰り返す長さ
```

`SetTexture(texture)` で画像を指定すると、ワールド XZ 座標を基準に繰り返し、指定色を乗算します。初期色は白です。照明と距離霧が適用され、`SetFogEnabled(false)` で地面だけ霧を無効にできます。

`SetFollowCamera(false)` で Owner の位置を中心に固定し、`SetHeight()` は Owner の Y 座標への加算値になります。Owner の回転とスケールは使いません。固定時は `GetGroundPolygons()` から地形登録用の三角形を2枚取得できます。追従時は空の配列を返します。ToyKit では [Stage の Ground Plane](../../toykit/field.md#水平な地形を追加する) で地形に登録できます。

## 海

[OceanComponent](../../../ToyLib/include/Environment/OceanComponent.h) は GroundPlaneComponent の配置と地形登録を引き継ぎます。単独で生成した場合はカメラの XZ に追従します。Stage から配置した海は固定です。

```cpp
auto* sea = actor.CreateComponent<toy::OceanComponent>();
sea->SetHeight(-7.f);
sea->SetSize(2000.f);
sea->SetDeepColor(Vector3(.015f, .12f, .26f));
sea->SetShallowColor(Vector3(.035f, .48f, .52f));
sea->SetWindDirection(Vector2(1.f, .3f));
sea->SetWaveScale(1.f);
sea->SetWaveSpeed(1.f);
sea->SetWaveStrength(.22f);
sea->SetReflectionStrength(.75f);
sea->SetSunGlitterStrength(1.f);
```

波はワールド座標から生成します。WaveScale を大きくすると波の間隔が狭くなり、WaveSpeed を 0 にすると動きが止まります。WaveStrength は水面の法線の傾きを調整します。海面の頂点と接地高さは変わりません。

既定では水色は視線と波の傾きで変化します。反射には霧の色、環境光、平行光を使います。周囲の物体の映り込みや浮力は計算しません。

`OceanHeightMap::Create` にワールド座標の地形三角形を渡し、生成したマップを `SetHeightMap` で指定します。`SetShoreSettings` で水深による色分けと白波を個別に有効にできます。マップがない場合は従来の描画に戻ります。

ToyKit は地形モデル全体を覆う 512×512 の高さマップを読み込み時に生成し、海面間で共有します。平面は対象外です。同じ XZ に複数の面が重なると最上面を採用します。地形のない場所は深い海として扱い、白波を出しません。動く物体や地形の変形には追従しません。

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
