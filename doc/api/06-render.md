# 第6章 Render

[API リファレンス目次](README.md)

レンダラーはカメラ、照明、描画項目をまとめてフレームを描画します。ゲーム側は `IRenderer` を通じて共通の描画設定を操作できます。

## フレームの設定

| API | 挙動 |
|---|---|
| `Application::GetRenderer()` | 現在使用しているレンダラーを取得します。 |
| `IRenderer::SetClearColor(color)` | フレームのクリア色を設定します。 |
| `WorldToScreen(worldPos)` | ワールド座標を画面座標へ投影し、`ScreenProjectResult` を返します。 |
| `GetLightingManager()` | シーンのライティング設定を扱うマネージャーを取得します。 |
| `LightingManager::SetDirectionalLight(light)` / `SetFogInfo(fog)` | 平行光源やフォグを更新します。 |
| `SetPostEffect(desc)` / `GetPostEffect()` | 最大2段のポストエフェクトを設定・取得します。 |

ポストエフェクトは `PostEffectDesc::stage0` と `stage1` に種類と強さを指定します。各ステージの既定の種類は `None` です。

[IRenderer.h](../../ToyLib/include/Render/IRenderer.h) · [LightingManager.h](../../ToyLib/include/Render/LightingManager.h) · [PostEffect.h](../../ToyLib/include/Render/PostEffect.h)

## 描画キューと描画先

| API | 挙動 |
|---|---|
| `RenderItem` / `RenderQueue::Push(item)` | 描画データを組み立て、キューへ登録します。 |
| `RenderQueue::Sort()` / `Clear()` | 描画項目の整列とキューのクリアを行います。 |
| `RenderItemPayloads.h` | スプライト、メッシュ、パーティクルなどの項目ごとに追加データを定義します。 |
| `DrawToRenderTarget(request)` / `IRenderTarget::Resize(w, h)` | 指定した描画先への描画と、描画先の寸法変更を扱います。 |

描画項目を生成する入口は `VisualComponent::GatherRenderItems()` です。OpenGL と Vulkan の実装や固有のリソース型は各バックエンドのヘッダにあります。

[RenderQueue.h](../../ToyLib/include/Render/RenderQueue.h) · [RenderItem.h](../../ToyLib/include/Render/RenderItem.h) · [RenderItemPayloads.h](../../ToyLib/include/Render/RenderItemPayloads.h) · [IRenderTarget.h](../../ToyLib/include/Render/IRenderTarget.h) · [GLRenderer.h](../../ToyLib/include/Render/GL/GLRenderer.h) · [VKRenderer.h](../../ToyLib/include/Render/VK/VKRenderer.h)

## 使用例

フレーム全体にグレースケールを適用します。

```cpp
#include "ToyLib.h"

void EnableGrayscale(toy::Application& app)
{
    toy::PostEffectDesc effect;
    effect.stage0.type = toy::PostEffectType::Grayscale;
    app.GetRenderer()->SetPostEffect(effect);
}
```
