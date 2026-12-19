# 第13章 Utils

[機能目次](README.md) · [宣言索引](headers.md) · [RAW 教材](../../toylib/README.md)

座標や行列の計算、イージング、視錐台判定、JSON 設定、文字列操作のヘルパーです。数学型の `Vector2`、`Vector3`、`Quaternion`、`Matrix4` はグローバル名前空間にあります。

## 座標系と変換

| 対象 | ToyLib の規約 |
|---|---|
| 3D ワールド | 左手座標系・Y-up。回転していない Actor の右が `+X`、上が `+Y`、前が `+Z` です。地面に沿った移動は主に XZ 平面で扱います。 |
| Actor のローカル軸 | `GetRight()`、`GetUpward()`、`GetForward()` は、Actor の回転をそれぞれ `UnitX`、`UnitY`、`UnitZ` に適用した方向を返します。 |
| カメラのビュー空間 | `Matrix4::CreateLookAt(eye, target, up)` は、視点から注視点への向きをビュー空間の `+Z` に取ります。ワールドの上方向を指定するには `Vector3::UnitY` を渡します。 |
| UI 論理座標 | 仮想解像度を基準に、左上が原点で `+X` は右、`+Y` は下です。UI の配置には `UILayout`、画面全体に対応する論理矩形の取得には `GetUIRootRect()` を使います。 |

[Actor の方向 API](../../../ToyLib/include/Engine/Core/Actor.h) · [カメラ](04-camera.md) · [UI レイアウト](11-ui.md)

### 行列と角度

`Matrix4` は行優先で格納し、行ベクトルの右から行列を掛ける規約です。Actor のワールド変換は `Scale * Rotation * Translation` で、点に拡大縮小、回転、平行移動の順に適用します。ビューと射影を合成するときは `view * projection` です。

`Vector3::Transform(v, matrix)` は既定の `w = 1` で点を変換します。方向ベクトルを変換するときは `w = 0` を渡すと平行移動の影響を受けません。`Matrix4::CreateRotationY()` などの回転行列や `Matrix4::CreatePerspectiveFOV()` の画角にはラジアンを渡します。度で指定する場合は `Math::ToRadians()` で変換します。

```cpp
#include "Utils/MathUtil.h"

const Matrix4 world =
    Matrix4::CreateScale(2.0f) *
    Matrix4::CreateRotationY(Math::ToRadians(90.0f)) *
    Matrix4::CreateTranslation(Vector3{10.0f, 0.0f, 0.0f});

const Vector3 position = Vector3::Transform(Vector3::UnitZ, world);
const Vector3 direction = Vector3::Transform(Vector3::UnitZ, world, 0.0f);
// position は約 (12, 0, 0)、direction は約 (2, 0, 0)。
```

[MathUtil.h](../../../ToyLib/include/Utils/MathUtil.h) · [Actor のワールド変換](../../../ToyLib/src/Engine/Core/Actor.cpp)

## 数学・補間・視錐台

| API | 挙動 |
|---|---|
| `Math::ToRadians(degrees)` / `ToDegrees(radians)` | 角度の単位を度とラジアンの間で変換します。 |
| `Math::Clamp(value, lower, upper)` | 値を指定範囲に収めます。 |
| `toy::ApplyEase(ease, t)` | 進行度を指定した補間曲線で変換します。入力は 0〜1 に収められます。 |
| `BuildFrustumFromMatrix(vp)` | ビュー・プロジェクション行列から視錐台を作ります。 |
| `FrustumIntersectsAABB(frustum, box)` | 軸平行境界ボックスが視錐台と交差するか調べます。 |

`Ease::OutBack` は目標を一時的に行き過ぎる曲線です。補間値に範囲制限がある場合は、曲線を選ぶ際に考慮します。

[MathUtil.h](../../../ToyLib/include/Utils/MathUtil.h) · [Easing.h](../../../ToyLib/include/Utils/Easing.h) · [Frustum.h](../../../ToyLib/include/Utils/Frustum.h) · [FrustumUtil.h](../../../ToyLib/include/Utils/FrustumUtil.h)

## JSON と文字列

| API | 挙動 |
|---|---|
| `JsonHelper::LoadFromFile(path, out)` / `SaveToFile(path, data, indent)` | JSON ファイルを読み込み・保存します。 |
| `JsonHelper::LoadWithUserOverride(...)` | 既定とユーザーの設定ファイルを読み込み、ユーザー設定を反映します。 |
| `JsonHelper::GetString(obj, key, out)` / `GetVector3(obj, key, out)` | 指定したキーの値を所定の型で取得します。 |
| `StringUtil::Trim(s)` / `Split(s, sep)` / `Join(parts, sep)` | 空白の除去、文字列の分割・結合を行います。 |
| `StringUtil::GetFileName(path)` / `GetDirectory(path)` | パスからファイル名またはディレクトリ部分を取り出します。 |

JSON の読み込みや型付きの値取得には成否の戻り値があります。設定を適用する前に結果を確認できます。

[JsonHelper.h](../../../ToyLib/include/Utils/JsonHelper.h) · [StringUtil.h](../../../ToyLib/include/Utils/StringUtil.h)

## 使用例

表示位置を X 軸上で補間します。`progress` には経過時間をアニメーションの期間で割った値を渡せます。

```cpp
#include "Utils/Easing.h"

float InterpolatePosition(float from, float to, float progress)
{
    const float t = toy::ApplyEase(toy::Ease::OutQuad, progress);
    return from + (to - from) * t;
}
```
