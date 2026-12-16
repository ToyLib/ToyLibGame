# 第5章 Graphics

[API リファレンス目次](README.md)

描画コンポーネントを Actor に取り付け、メッシュ、画像、文字、エフェクトを表示します。

## 共通設定とメッシュ

| API | 挙動 |
|---|---|
| `VisualComponent::SetVisible(visible)` | 表示の有無を設定します。 |
| `VisualComponent::SetLayer(layer)` / `SetDrawOrder(order)` | 描画レイヤーと描画順を指定します。 |
| `MeshComponent::SetMesh(mesh)` | 描画するモデルを設定します。 |
| `SkeletalMeshComponent::SetAnimID(animID, mode)` / `GetAnimPlayer()` | 再生するアニメーションを選択するか、再生状態を直接操作します。 |
| `WireframeComponent::SetLines(endpoints)` / `SetPolygonOutline(vertices)` | 線分の集合または多角形の輪郭を指定します。 |
| `UnlitMeshComponent::SetTriangles(vertices)` | ライティングを適用しない三角形の頂点を設定します。 |

`VisualComponent` の派生クラスを作る場合は `GatherRenderItems()` で描画項目をキューに登録できます。

[VisualComponent.h](../../../ToyLib/include/Graphics/VisualComponent.h) · [MeshComponent.h](../../../ToyLib/include/Graphics/Mesh/MeshComponent.h) · [SkeletalMeshComponent.h](../../../ToyLib/include/Graphics/Mesh/SkeletalMeshComponent.h) · [WireframeComponent.h](../../../ToyLib/include/Graphics/Mesh/WireframeComponent.h) · [UnlitMeshComponent.h](../../../ToyLib/include/Graphics/Mesh/UnlitMeshComponent.h)

## 画像とテキスト

| API | 挙動 |
|---|---|
| `SpriteComponent::SetTexture(texture)` / `SetScale(w, h)` | スプライトの画像とスケールを設定します。 |
| `TextSpriteComponent::SetFont(font)` / `SetText(text)` | 画面に表示する文字のフォントと内容を設定します。 |
| `NineSliceSpriteComponent::SetBorder(px)` / `SetSize(size)` | 端を分割する幅と、拡縮後のサイズを設定します。 |
| `BillboardComponent::SetYawOnly(enabled)` | ビルボードが Y 軸周りだけでカメラを向くように設定します。 |
| `TextBillboardComponent` | ビルボードでワールド空間に文字を表示します。 |
| `FootSpriteComponent` / `GroundConformSpriteComponent` | 足元に画像を置く、または地面の形状に合わせて表示します。 |

HUD の文字には `TextSpriteComponent`、Actor の頭上などに置く文字には `TextBillboardComponent` を使えます。

[SpriteComponent.h](../../../ToyLib/include/Graphics/Sprite/SpriteComponent.h) · [TextSpriteComponent.h](../../../ToyLib/include/Graphics/Sprite/TextSpriteComponent.h) · [NineSliceSpriteComponent.h](../../../ToyLib/include/Graphics/Sprite/NineSliceSpriteComponent.h) · [FootSpriteComponent.h](../../../ToyLib/include/Graphics/Sprite/FootSpriteComponent.h) · [GroundConformSpriteComponent.h](../../../ToyLib/include/Graphics/Sprite/GroundConformSpriteComponent.h) · [BillboardComponent.h](../../../ToyLib/include/Graphics/Billboard/BillboardComponent.h) · [TextBillboardComponent.h](../../../ToyLib/include/Graphics/Billboard/TextBillboardComponent.h)

## エフェクトとライト

| API | 挙動 |
|---|---|
| `toy::kit::LoadParticle(app, id)` | Studio/Particles から ID に対応する定義を読み込みます。 |
| `toy::kit::ParticleDefinition::Attach(actor)` | テクスチャと設定を適用し、再生を開始します。 |
| `ParticleComponent::Init(desc)` | C++ で指定した ParticleDesc を適用します。 |
| `ParticleComponent::Start()` / `Stop()` / `Reset()` | 放出の開始、停止、状態のリセットを行います。 |
| `SceneCaptureComponent::Capture()` / `RenderSurfaceComponent` | シーンを描画先へキャプチャし、サーフェスで結果を表示できます。 |
| `PointLightComponent::SetColor(color)` / `SetIntensity(intensity)` / `SetRadius(radius)` | 点光源の色、強度、半径を設定します。 |

シーンキャプチャの描画先やレンダラー設定については [Render](06-render.md) を参照してください。

[ParticleComponent.h](../../../ToyLib/include/Graphics/Effect/ParticleComponent.h) · [ParticleDesc.h](../../../ToyLib/include/Graphics/Effect/ParticleDesc.h) · [SceneCaptureComponent.h](../../../ToyLib/include/Graphics/Effect/SceneCaptureComponent.h) · [RenderSurfaceComponent.h](../../../ToyLib/include/Graphics/Effect/RenderSurfaceComponent.h) · [PointLightComponent.h](../../../ToyLib/include/Graphics/Light/PointLightComponent.h)

## 使用例

[Particle Designer](../../../tools/ParticleDesigner/README.md) で保存した定義を ID で指定します。例えば `Explosion` は `Assets/Studio/Particles/Explosion.json` に対応します。

```cpp
#include "ToyLib.h"
#include "KitParticle/ParticleDefinition.h"

bool StartParticles(toy::Actor& actor, const std::string& id)
{
    return toy::kit::LoadParticle(*actor.GetApp(), id).Attach(actor) != nullptr;
}
```
