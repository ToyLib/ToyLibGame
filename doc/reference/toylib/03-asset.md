# 第3章 Asset

[API リファレンス目次](README.md)

`AssetManager` はゲームで使うメッシュ、テクスチャ、音源、フォントを読み込み、取得済みのアセットをキャッシュします。

## アセットの取得

| API | 挙動 |
|---|---|
| `Application::GetAssetManager()` | ゲーム用のアセットマネージャーを取得します。 |
| `GetMesh(fileName, isRightHanded = false)` | モデルを `std::shared_ptr<Mesh>` で取得します。 |
| `GetTexture(fileName)` / `GetEmbeddedTexture(nameKey, data, dataSize)` | ファイルまたは埋め込みデータからテクスチャを取得します。 |
| `GetSoundEffect(fileName)` / `GetMusic(fileName)` | 効果音またはストリーミング再生用の音源を取得します。 |
| `GetFont(fileName, pointSize)` | 指定したポイントサイズのフォントを取得します。 |
| `GetWhite1x1Texture()` / `GetRoundedRectTexture(radius, lineWidth)` | 白い単色テクスチャや、UI の枠などに使える角丸テクスチャを取得します。 |

ファイル名は、アセットマネージャーの基準パスに対する相対パスで指定します。ファイルの読み込みに失敗する可能性があるため、結果を確認してから描画や再生に渡します。

[AssetManager.h](../../../ToyLib/include/Asset/AssetManager.h)

## アセットの型

| API | 挙動 |
|---|---|
| `Mesh` / `VertexArray` | モデルのデータと、頂点・インデックスのジオメトリを表します。 |
| `Mesh::HasAnimation()` / `AnimationClip` | メッシュにアニメーションがあるかを調べます。`AnimationClip` はアニメーションデータを表します。 |
| `Material::SetDiffuseMap(texture)` / `SetDiffuseColor(color)` | マテリアルの拡散テクスチャや色を設定します。 |
| `Texture::LoadIndexedPixels(width, height, indices, palette)` | 左上から行順に並べた8ビット色番号と、最大256色の RGBA パレットからテクスチャを生成します。 |
| `Texture::GetWidth()` / `GetHeight()` | テクスチャの寸法を取得します。 |
| `TextFont::IsValid()` / `GetPointSize()` | フォントの有効性とポイントサイズを取得します。 |

取得したアセットは描画コンポーネントなどに渡して使います。アニメーション再生は [Engine Runtime](02-engine-runtime.md)、音源の再生は [Audio](10-audio.md) を参照してください。

[Mesh.h](../../../ToyLib/include/Asset/Geometry/Mesh.h) · [VertexArray.h](../../../ToyLib/include/Asset/Geometry/VertexArray.h) · [AnimationClip.h](../../../ToyLib/include/Asset/Animation/AnimationClip.h) · [Material.h](../../../ToyLib/include/Asset/Material/Material.h) · [Texture.h](../../../ToyLib/include/Asset/Material/Texture.h) · [TextFont.h](../../../ToyLib/include/Asset/Font/TextFont.h)

## 使用例

モデルを読み込み、成功したときに Actor に描画コンポーネントを追加します。

```cpp
#include "ToyLib.h"

void AttachModel(toy::Actor& actor, const std::string& path)
{
    auto mesh = actor.GetApp()->GetAssetManager()->GetMesh(path);
    if (mesh)
    {
        actor.CreateComponent<toy::MeshComponent>()->SetMesh(mesh);
    }
}
```


`LoadIndexedPixels` には `width * height` 個の色番号と、1〜256色の `toy::Rgba8` を渡します。各色は赤・緑・青・アルファの順で、アルファ 0 は透明です。寸法、配列長、パレットのサイズ、色番号が不正な場合は既存のテクスチャを保持して `false` を返します。
