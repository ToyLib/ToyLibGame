# 第13章 Utils

[API リファレンス目次](README.md)

座標や行列の計算、イージング、視錐台判定、JSON 設定、文字列操作のヘルパーです。数学型の `Vector2`、`Vector3`、`Quaternion`、`Matrix4` はグローバル名前空間にあります。

## 数学・補間・視錐台

| API | 挙動 |
|---|---|
| `Math::ToRadians(degrees)` / `ToDegrees(radians)` | 角度の単位を度とラジアンの間で変換します。 |
| `Math::Clamp(value, lower, upper)` | 値を指定範囲に収めます。 |
| `toy::ApplyEase(ease, t)` | 進行度を指定した補間曲線で変換します。入力は 0〜1 に収められます。 |
| `BuildFrustumFromMatrix(vp)` | ビュー・プロジェクション行列から視錐台を作ります。 |
| `FrustumIntersectsAABB(frustum, box)` | 軸平行境界ボックスが視錐台と交差するか調べます。 |

`Ease::OutBack` は目標を一時的に行き過ぎる曲線です。補間値に範囲制限がある場合は、曲線を選ぶ際に考慮します。

[MathUtil.h](../../ToyLib/include/Utils/MathUtil.h) · [Easing.h](../../ToyLib/include/Utils/Easing.h) · [Frustum.h](../../ToyLib/include/Utils/Frustum.h) · [FrustumUtil.h](../../ToyLib/include/Utils/FrustumUtil.h)

## JSON と文字列

| API | 挙動 |
|---|---|
| `JsonHelper::LoadFromFile(path, out)` / `SaveToFile(path, data, indent)` | JSON ファイルを読み込み・保存します。 |
| `JsonHelper::LoadWithUserOverride(...)` | 既定とユーザーの設定ファイルを読み込み、ユーザー設定を反映します。 |
| `JsonHelper::GetString(obj, key, out)` / `GetVector3(obj, key, out)` | 指定したキーの値を所定の型で取得します。 |
| `StringUtil::Trim(s)` / `Split(s, sep)` / `Join(parts, sep)` | 空白の除去、文字列の分割・結合を行います。 |
| `StringUtil::GetFileName(path)` / `GetDirectory(path)` | パスからファイル名またはディレクトリ部分を取り出します。 |

JSON の読み込みや型付きの値取得には成否の戻り値があります。設定を適用する前に結果を確認できます。

[JsonHelper.h](../../ToyLib/include/Utils/JsonHelper.h) · [StringUtil.h](../../ToyLib/include/Utils/StringUtil.h)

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
