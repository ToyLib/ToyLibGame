# 第3章 Asset

[API リファレンス目次](README.md)

`AssetManager` はゲームで使うメッシュ、テクスチャ、音源、フォントを読み込み、取得済みのアセットをキャッシュします。

## マウントとキャッシュ

ファイルを取得するときは、第1引数にマウント名、第2引数にその配下の相対パスを指定します。ランチャーから起動したゲームでは、`InitGame()` の前に以下の3つが登録されます。

| マウント名 | 読み込み先 |
|---|---|
| `toy::Mount::Assets` | 作品の `Assets/` |
| `toy::Mount::Studio` | 作品の `Studio/`。Studio Config のフォルダ設定を反映 |
| `toy::Mount::ToyKit` | 共通の `ToyKit/Assets/` |

```cpp
auto* assets = GetAssetManager();
auto image = assets->GetTexture(toy::Mount::Assets, "Textures/player.png");
auto mesh = assets->GetMesh(toy::Mount::Studio, "Models/hero.glb", true);
auto font = assets->GetFont(toy::Mount::ToyKit, "Font/Hermit-Bold.otf", 16);
auto path = assets->ResolvePath(toy::Mount::Assets, "Data/stage.json");

assets->Mount("Shared", "Game/Common");
auto frame = assets->GetTexture("Shared", "UI/frame.png");
```

マウントの登録はフォルダの存在を要求しません。未登録のマウント名や絶対パスを取得 API に渡すと `std::invalid_argument` が発生します。登録済みのマウントでファイルの読み込みに失敗した場合は `nullptr` が返ります。`ResolvePath` は存在確認をせずにパスを組み立てます。

JSON などの既存の論理パスはそのまま使えます。`SplitPath` は先頭の登録名を分離し、名前のない相対パスには `Assets` を補います。ファイルシステム上のパスが必要な場合は `ResolveLogicalPath` で変換します。

```cpp
const auto [mount, relative] = assets->SplitPath(description.model);
auto model = assets->GetMesh(mount, relative);
```

`UnloadData(toy::Mount::Assets)` は作品素材だけ、`UnloadData()` は全体のキャッシュを解放します。同じ相対パスでもマウント名ごとにキャッシュされます。登録先を変更したり、`Unmount("Shared")` で登録を解除したりすると、そのマウントのキャッシュを破棄します。

## アセットの取得

| API | 挙動 |
|---|---|
| `Application::GetAssetManager()` | ゲームとシステムで共用するアセットマネージャーを取得します。 |
| `GetMesh(mount, fileName, isRightHanded = false)` | モデルを `std::shared_ptr<Mesh>` で取得します。 |
| `GetTexture(mount, fileName)` / `GetEmbeddedTexture(nameKey, data, dataSize)` | ファイルまたは埋め込みデータからテクスチャを取得します。 |
| `GetSoundEffect(mount, fileName)` / `GetMusic(mount, fileName)` | 効果音またはストリーミング再生用の音源を取得します。 |
| `GetFont(mount, fileName, pointSize)` | 指定したポイントサイズのフォントを取得します。 |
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
    auto mesh = actor.GetApp()->GetAssetManager()->GetMesh(toy::Mount::Assets, path);
    if (mesh)
    {
        actor.CreateComponent<toy::MeshComponent>()->SetMesh(mesh);
    }
}
```


`LoadIndexedPixels` には `width * height` 個の色番号と、1〜256色の `toy::Rgba8` を渡します。各色は赤・緑・青・アルファの順で、アルファ 0 は透明です。寸法、配列長、パレットのサイズ、色番号が不正な場合は既存のテクスチャを保持して `false` を返します。
