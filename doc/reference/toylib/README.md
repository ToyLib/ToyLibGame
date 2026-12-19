# ToyLib API リファレンス

[目的別ガイド](../../README.md)

ToyLib は C++20 のゲームライブラリです。このリファレンスでは、ゲームの起動、Actor と Component の構成、描画、物理、音声、UI など、ToyLib の API を機能ごとに扱います。

ゲーム側では通常、統合ヘッダ [`ToyLib.h`](../../../ToyLib/include/ToyLib.h) をインクルードします。主な名前空間は `toy` です。下の表から各章に対応するヘッダを参照できます。章名から、主な API の説明と C++ の使用例を参照できます。

[公開 API 一覧](#公開-api-一覧)では、型名や関数名から宣言元のヘッダーを探せます。

## 章立て

| 章 | 内容 | ヘッダ |
|---|---|---|
| [1. Engine Core](01-engine-core.md) | アプリケーションの起動、Actor、Component | [Engine/Core](../../../ToyLib/include/Engine/Core) |
| [2. Engine Runtime](02-engine-runtime.md) | 入力、アニメーション再生、昼夜サイクル、単一起動 | [Input](../../../ToyLib/include/Input) · [Animation](../../../ToyLib/include/Animation) · [Environment](../../../ToyLib/include/Environment) · [Engine/Runtime](../../../ToyLib/include/Engine/Runtime) |
| [3. Asset](03-asset.md) | アセット管理、メッシュ、マテリアル、テクスチャ、アニメーション、音源、フォント | [Asset](../../../ToyLib/include/Asset) |
| [4. Camera](04-camera.md) | カメラ管理、追従・旋回・定点カメラ | [Camera](../../../ToyLib/include/Camera) |
| [5. Graphics](05-graphics.md) | メッシュ、スプライト、ビルボード、パーティクル、ライトなどの描画コンポーネント | [Graphics](../../../ToyLib/include/Graphics) |
| [6. Render](06-render.md) | レンダラー、描画キュー、描画先、ライティング、ポストエフェクト、OpenGL・Vulkan バックエンド | [Render](../../../ToyLib/include/Render) |
| [7. Environment](07-environment.md) | 空、天候、積雪 | [Environment](../../../ToyLib/include/Environment) |
| [8. Movement](08-movement.md) | 方向移動、FPS 移動、追従、慣性、周回 | [Movement](../../../ToyLib/include/Movement) |
| [9. Physics](09-physics.md) | 衝突判定、重力、センサー、物理ワールド | [Physics](../../../ToyLib/include/Physics) |
| [10. Audio](10-audio.md) | 効果音と BGM の再生、AudioSystem | [Audio](../../../ToyLib/include/Audio) |
| [11. UI](11-ui.md) | 画面管理、レイアウト、メッセージ、選択肢、確認ダイアログ | [UI](../../../ToyLib/include/UI) |
| [12. Developer Mode](12-engine-developer.md) | シーン編集、デバッグ描画、統計 | [Engine/Developer](../../../ToyLib/include/Engine/Developer) |
| [13. Utils](13-utils.md) | 数学、イージング、視錐台、JSON、文字列操作 | [Utils](../../../ToyLib/include/Utils) |

## 公開 API 一覧

型、主な自由関数、登録マクロから宣言元のヘッダーを引ける一覧です。メンバー関数のシグネチャはリンク先のヘッダーで、使用例は各機能の解説で確認できます。

「直接」は [`ToyLib.h`](../../../ToyLib/include/ToyLib.h) が直接インクルードするヘッダーです。「—」のヘッダーは、使用するソースで個別にインクルードできます。一部は他のヘッダー経由でも読み込まれます。

名前空間は原則として `toy::` です。数学型、`Math`、`Color`、`JsonHelper`、`StringUtil`、視錐台関連はグローバル名前空間にあります。OpenGL・Vulkan の実装ヘッダーも、描画基盤を調べる際の参照先として掲載しています。

ランチャー、Debug Monitor、ImGui パネルは [ToyKit の開発機能](../toykit/README.md#開発機能とランチャー) にあります。

### 起動とオブジェクト

[API の解説と使用例](01-engine-core.md)

| 主な宣言 | ヘッダー | `ToyLib.h` |
|---|---|---|
| `Actor`, `Actor::State` | [`Engine/Core/Actor.h`](../../../ToyLib/include/Engine/Core/Actor.h) | 直接 |
| `Application` | [`Engine/Core/Application.h`](../../../ToyLib/include/Engine/Core/Application.h) | 直接 |
| `IApplicationUI` | [`Engine/Core/IApplicationUI.h`](../../../ToyLib/include/Engine/Core/IApplicationUI.h) | 間接 |
| `IRenderOverlay` | [`Render/IRenderOverlay.h`](../../../ToyLib/include/Render/IRenderOverlay.h) | 間接 |
| `LaunchMode`, `LaunchOptions`, `GetLaunchOptions`, `TOYLIB_REGISTER_APP` | [`Engine/Core/ApplicationEntry.h`](../../../ToyLib/include/Engine/Core/ApplicationEntry.h) | 直接 |
| `Component` | [`Engine/Core/Component.h`](../../../ToyLib/include/Engine/Core/Component.h) | 直接 |

### 入力とランタイム

[API の解説と使用例](02-engine-runtime.md)

| 主な宣言 | ヘッダー | `ToyLib.h` |
|---|---|---|
| `BlendInfo`, `AnimationPlayer` | [`Animation/AnimationPlayer.h`](../../../ToyLib/include/Animation/AnimationPlayer.h) | 直接 |
| `ButtonState`, `Button`, `Key`, `PadButton`, `MouseButton`, `ButtonStates`, `MouseState`, `GamepadState`, `InputState`, `InputSystem` | [`Input/InputSystem.h`](../../../ToyLib/include/Input/InputSystem.h) | 直接 |
| `SingleInstance` | [`Engine/Runtime/SingleInstance.h`](../../../ToyLib/include/Engine/Runtime/SingleInstance.h) | 直接 |
| `GameTime`, `TimeOfDaySystem` | [`Environment/TimeOfDaySystem.h`](../../../ToyLib/include/Environment/TimeOfDaySystem.h) | 直接 |

### アセット

[API の解説と使用例](03-asset.md)

| 主な宣言 | ヘッダー | `ToyLib.h` |
|---|---|---|
| `AnimationClip` | [`Asset/Animation/AnimationClip.h`](../../../ToyLib/include/Asset/Animation/AnimationClip.h) | 直接 |
| `AssetManager` | [`Asset/AssetManager.h`](../../../ToyLib/include/Asset/AssetManager.h) | 直接 |
| `Music` | [`Asset/Audio/Music.h`](../../../ToyLib/include/Asset/Audio/Music.h) | 直接 |
| `SoundEffect` | [`Asset/Audio/SoundEffect.h`](../../../ToyLib/include/Asset/Audio/SoundEffect.h) | 直接 |
| `TextFont` | [`Asset/Font/TextFont.h`](../../../ToyLib/include/Asset/Font/TextFont.h) | 直接 |
| `VertexBoneData` | [`Asset/Geometry/Bone.h`](../../../ToyLib/include/Asset/Geometry/Bone.h) | 直接 |
| `GLVertexArrayBackend` | [`Asset/Geometry/GL/GLVertexArrayBackend.h`](../../../ToyLib/include/Asset/Geometry/GL/GLVertexArrayBackend.h) | — |
| `IVertexArrayBackend` | [`Asset/Geometry/IVertexArrayBackend.h`](../../../ToyLib/include/Asset/Geometry/IVertexArrayBackend.h) | — |
| `Mesh` | [`Asset/Geometry/Mesh.h`](../../../ToyLib/include/Asset/Geometry/Mesh.h) | 直接 |
| `Polygon`, `Cube` | [`Asset/Geometry/Polygon.h`](../../../ToyLib/include/Asset/Geometry/Polygon.h) | 直接 |
| `toy::geometry::DiskGeometry`, `toy::geometry::TetrahedronGeometry`, `toy::geometry::MakeBox`, `toy::geometry::MakeDisk`, `toy::geometry::MakeGridXZ`, `toy::geometry::MakeTetrahedron` | [`Asset/Geometry/PrimitiveGeometry.h`](../../../ToyLib/include/Asset/Geometry/PrimitiveGeometry.h) | 直接 |
| `VKVertexArrayBackend` | [`Asset/Geometry/VK/VKVertexArrayBackend.h`](../../../ToyLib/include/Asset/Geometry/VK/VKVertexArrayBackend.h) | — |
| `VertexArray` | [`Asset/Geometry/VertexArray.h`](../../../ToyLib/include/Asset/Geometry/VertexArray.h) | 直接 |
| `ITextureGPU` | [`Asset/Material/ITextureGPU.h`](../../../ToyLib/include/Asset/Material/ITextureGPU.h) | — |
| `Material` | [`Asset/Material/Material.h`](../../../ToyLib/include/Asset/Material/Material.h) | 直接 |
| `Texture` | [`Asset/Material/Texture.h`](../../../ToyLib/include/Asset/Material/Texture.h) | 直接 |

### カメラ

[API の解説と使用例](04-camera.md)

| 主な宣言 | ヘッダー | `ToyLib.h` |
|---|---|---|
| `CameraAirYController` | [`Camera/CameraAirYController.h`](../../../ToyLib/include/Camera/CameraAirYController.h) | — |
| `CameraComponent` | [`Camera/CameraComponent.h`](../../../ToyLib/include/Camera/CameraComponent.h) | 直接 |
| `CameraManager` | [`Camera/CameraManager.h`](../../../ToyLib/include/Camera/CameraManager.h) | 直接 |
| `FixedCameraComponent` | [`Camera/FixedCameraComponent.h`](../../../ToyLib/include/Camera/FixedCameraComponent.h) | 直接 |
| `SpringSettings`, `FollowCameraComponent` | [`Camera/FollowCameraComponent.h`](../../../ToyLib/include/Camera/FollowCameraComponent.h) | 直接 |
| `OrbitCameraComponent` | [`Camera/OrbitCameraComponent.h`](../../../ToyLib/include/Camera/OrbitCameraComponent.h) | 直接 |

### 描画コンポーネント

[API の解説と使用例](05-graphics.md)

| 主な宣言 | ヘッダー | `ToyLib.h` |
|---|---|---|
| `BillboardComponent` | [`Graphics/Billboard/BillboardComponent.h`](../../../ToyLib/include/Graphics/Billboard/BillboardComponent.h) | 直接 |
| `TextBillboardComponent` | [`Graphics/Billboard/TextBillboardComponent.h`](../../../ToyLib/include/Graphics/Billboard/TextBillboardComponent.h) | 直接 |
| `GLParticleBackend` | [`Graphics/Effect/GLParticleBackend.h`](../../../ToyLib/include/Graphics/Effect/GLParticleBackend.h) | — |
| `IParticleBackend` | [`Graphics/Effect/IParticleBackend.h`](../../../ToyLib/include/Graphics/Effect/IParticleBackend.h) | — |
| `ParticleComponent` | [`Graphics/Effect/ParticleComponent.h`](../../../ToyLib/include/Graphics/Effect/ParticleComponent.h) | 直接 |
| `ParticleMode`, `ParticleDesc` | [`Graphics/Effect/ParticleDesc.h`](../../../ToyLib/include/Graphics/Effect/ParticleDesc.h) | — |
| `PulseComponent`, `PulseComponent::Desc` | [`Graphics/Effect/PulseComponent.h`](../../../ToyLib/include/Graphics/Effect/PulseComponent.h) | 直接 |
| `SurfaceMode`, `RenderSurfaceComponent` | [`Graphics/Effect/RenderSurfaceComponent.h`](../../../ToyLib/include/Graphics/Effect/RenderSurfaceComponent.h) | 直接 |
| `CaptureMode`, `SurfaceInfo`, `SceneCaptureComponent`, `SceneCaptureComponent::Desc` | [`Graphics/Effect/SceneCaptureComponent.h`](../../../ToyLib/include/Graphics/Effect/SceneCaptureComponent.h) | 直接 |
| `VKParticleBackend` | [`Graphics/Effect/VKParticleBackend.h`](../../../ToyLib/include/Graphics/Effect/VKParticleBackend.h) | — |
| `PointComputeComponent` | [`Graphics/Effect/PointComputeComponent.h`](../../../ToyLib/include/Graphics/Effect/PointComputeComponent.h) | — |
| `CloudPoint`, `PointStream`, `PointCloudComponent` | [`Graphics/Effect/PointCloudComponent.h`](../../../ToyLib/include/Graphics/Effect/PointCloudComponent.h) | — |
| `PointLightComponent` | [`Graphics/Light/PointLightComponent.h`](../../../ToyLib/include/Graphics/Light/PointLightComponent.h) | 直接 |
| `MeshComponent` | [`Graphics/Mesh/MeshComponent.h`](../../../ToyLib/include/Graphics/Mesh/MeshComponent.h) | 直接 |
| `SkeletalMeshComponent` | [`Graphics/Mesh/SkeletalMeshComponent.h`](../../../ToyLib/include/Graphics/Mesh/SkeletalMeshComponent.h) | 直接 |
| `UnlitMeshComponent`, `UnlitMeshComponent::Style` | [`Graphics/Mesh/UnlitMeshComponent.h`](../../../ToyLib/include/Graphics/Mesh/UnlitMeshComponent.h) | — |
| `WireframeComponent` | [`Graphics/Mesh/WireframeComponent.h`](../../../ToyLib/include/Graphics/Mesh/WireframeComponent.h) | 直接 |
| `FootSpriteComponent` | [`Graphics/Sprite/FootSpriteComponent.h`](../../../ToyLib/include/Graphics/Sprite/FootSpriteComponent.h) | 直接 |
| `GroundConformSpriteComponent` | [`Graphics/Sprite/GroundConformSpriteComponent.h`](../../../ToyLib/include/Graphics/Sprite/GroundConformSpriteComponent.h) | 直接 |
| `NineSliceSpriteComponent` | [`Graphics/Sprite/NineSliceSpriteComponent.h`](../../../ToyLib/include/Graphics/Sprite/NineSliceSpriteComponent.h) | 直接 |
| `SpriteComponent` | [`Graphics/Sprite/SpriteComponent.h`](../../../ToyLib/include/Graphics/Sprite/SpriteComponent.h) | 直接 |
| `TextSpriteComponent` | [`Graphics/Sprite/TextSpriteComponent.h`](../../../ToyLib/include/Graphics/Sprite/TextSpriteComponent.h) | 直接 |
| `VisualComponent` | [`Graphics/VisualComponent.h`](../../../ToyLib/include/Graphics/VisualComponent.h) | 直接 |

### レンダラー

[API の解説と使用例](06-render.md)

| 主な宣言 | ヘッダー | `ToyLib.h` |
|---|---|---|
| `toy::gl` | [`Render/GL/GLBindingPoints.h`](../../../ToyLib/include/Render/GL/GLBindingPoints.h) | — |
| `GLRenderTarget` | [`Render/GL/GLRenderTarget.h`](../../../ToyLib/include/Render/GL/GLRenderTarget.h) | — |
| `GLRenderer` | [`Render/GL/GLRenderer.h`](../../../ToyLib/include/Render/GL/GLRenderer.h) | — |
| `GLShader` | [`Render/GL/GLShader.h`](../../../ToyLib/include/Render/GL/GLShader.h) | 直接 |
| `GLSceneUBO`, `GLShadowSceneUBO` | [`Render/GL/GLShaderTypes.h`](../../../ToyLib/include/Render/GL/GLShaderTypes.h) | — |
| `GLTextureGPU` | [`Render/GL/GLTextureGPU.h`](../../../ToyLib/include/Render/GL/GLTextureGPU.h) | — |
| `toy::glsl` | [`Render/GL/UniformNamesGL.h`](../../../ToyLib/include/Render/GL/UniformNamesGL.h) | — |
| `IRenderTarget` | [`Render/IRenderTarget.h`](../../../ToyLib/include/Render/IRenderTarget.h) | — |
| `DebugInfo`, `RenderStats` | [`Render/RenderStats.h`](../../../ToyLib/include/Render/RenderStats.h) | — |
| `FrameQueue`, `FrameBuckets` | [`Render/FrameQueue.h`](../../../ToyLib/include/Render/FrameQueue.h) | — |
| `SceneCaptureRequest` | [`Render/SceneCaptureRequest.h`](../../../ToyLib/include/Render/SceneCaptureRequest.h) | — |
| `GeometryStreamPool` | [`Render/GeometryStreamPool.h`](../../../ToyLib/include/Render/GeometryStreamPool.h) | — |
| `ScreenProjectResult`, `IRenderer` | [`Render/IRenderer.h`](../../../ToyLib/include/Render/IRenderer.h) | 直接 |
| `PointLightData`, `SceneLightData`, `DirectionalLight`, `FogInfo`, `LightingManager` | [`Render/LightingManager.h`](../../../ToyLib/include/Render/LightingManager.h) | 直接 |
| `PostEffectType`, `PostEffectStage`, `PostEffectDesc` | [`Render/PostEffect.h`](../../../ToyLib/include/Render/PostEffect.h) | — |
| `RenderBackendType`, `RenderBackendState` | [`Render/RenderBackendState.h`](../../../ToyLib/include/Render/RenderBackendState.h) | — |
| `RenderPass`, `PrimitiveTopology`, `BlendMode`, `CullMode`, `FrontFace` | [`Render/RenderEnums.h`](../../../ToyLib/include/Render/RenderEnums.h) | — |
| `ResolvedMeshMaterial` | [`Render/ResolvedMeshMaterial.h`](../../../ToyLib/include/Render/ResolvedMeshMaterial.h) | [メッシュ材質の設定と描画時の優先順位](../../development/roadmap/material-shader-design.md#材質の使い方) |
| `PipelineBackend`, `GeometryHandle`, `TextureHandle`, `PipelineHandle`, `MaterialHandle` | [`Render/RenderHandles.h`](../../../ToyLib/include/Render/RenderHandles.h) | — |
| `RenderItemType`, `RenderItem` | [`Render/RenderItem.h`](../../../ToyLib/include/Render/RenderItem.h) | — |
| `SpritePayload`, `MeshPayload`, `SkinnedMeshPayload`, `UnlitQuadPayload`, `ParticlePayload`, `SkyDomePayload`, `OceanPayload`, `OverlayPayload`, `DebugPayload`, `SurfacePayload` | [`Render/RenderItemPayloads.h`](../../../ToyLib/include/Render/RenderItemPayloads.h) | — |
| `RenderQueue` | [`Render/RenderQueue.h`](../../../ToyLib/include/Render/RenderQueue.h) | — |
| `UIScaleInfo` | [`Render/UIScaleInfo.h`](../../../ToyLib/include/Render/UIScaleInfo.h) | — |
| `VKComputePipelineDesc`, `VKComputePipeline` | [`Render/VK/Pipeline/VKComputePipeline.h`](../../../ToyLib/include/Render/VK/Pipeline/VKComputePipeline.h) | — |
| `VKDescriptorBindingDesc`, `VKDescriptorSetLayoutDesc`, `VKPushConstantDesc`, `VKPipelineDesc`, `VKPipeline` | [`Render/VK/Pipeline/VKPipeline.h`](../../../ToyLib/include/Render/VK/Pipeline/VKPipeline.h) | — |
| `VKPipelineLibrary` | [`Render/VK/Pipeline/VKPipelineLibrary.h`](../../../ToyLib/include/Render/VK/Pipeline/VKPipelineLibrary.h) | — |
| `VKPipelinePresets::MakeMesh`, `VKPipelinePresets::MakeSprite`, `VKPipelinePresets::MakeParticle` | [`Render/VK/Pipeline/VKPipelinePresets.h`](../../../ToyLib/include/Render/VK/Pipeline/VKPipelinePresets.h) | — |
| `VKPostMidTarget` | [`Render/VK/VKPostMidTarget.h`](../../../ToyLib/include/Render/VK/VKPostMidTarget.h) | — |
| `VKSpritePC`, `VKMeshPC`, `VKShadowPC`, `VKUnlitQuadPC`, `VKDebugPC`, `VKSkyPC`, `VKFadePC`, `VKSurfacePC`, `VKPostEffectPC`, `VKParticlePC`, `VKParticleUpdatePC` | [`Render/VK/VKPushConstants.h`](../../../ToyLib/include/Render/VK/VKPushConstants.h) | — |
| `VKDeviceRetirement` | [`Render/VK/VKDeviceRetirement.h`](../../../ToyLib/include/Render/VK/VKDeviceRetirement.h) | Vulkan のデバイス単位のリソース回収 |
| `VKRetirementQueue` | [`Render/VK/VKRetirementQueue.h`](../../../ToyLib/include/Render/VK/VKRetirementQueue.h) | 送信番号に基づく遅延破棄 |
| `VKDeviceContext` | [`Render/VK/VKDeviceContext.h`](../../../ToyLib/include/Render/VK/VKDeviceContext.h) | デバイスの初期化・終了と回収キューの公開 |
| `VKSwapchain` | [`Render/VK/VKSwapchain.h`](../../../ToyLib/include/Render/VK/VKSwapchain.h) | 画面画像・深度・提示用セマフォの管理 |
| `VKFrameContext` | [`Render/VK/VKFrameContext.h`](../../../ToyLib/include/Render/VK/VKFrameContext.h) | 画像取得、フレーム同期、送信・提示 |
| `VKSceneCaptureResources` | [`Render/VK/VKSceneCaptureResources.h`](../../../ToyLib/include/Render/VK/VKSceneCaptureResources.h) | フレームごとのキャプチャ枠と Uniform |
| `VKShadowResources` | [`Render/VK/VKShadowResources.h`](../../../ToyLib/include/Render/VK/VKShadowResources.h) | カスケードの深度画像、同期、影用の Descriptor Set |
| `VKPostEffectResources` | [`Render/VK/VKPostEffectResources.h`](../../../ToyLib/include/Render/VK/VKPostEffectResources.h) | ポスト処理のシーン画像・中間画像の準備と再利用 |
| `VKRenderer` | [`Render/VK/VKRenderer.h`](../../../ToyLib/include/Render/VK/VKRenderer.h) | Vulkan の描画パスの記録と画面再作成の制御 |
| `VKSceneRenderTarget` | [`Render/VK/VKSceneRenderTarget.h`](../../../ToyLib/include/Render/VK/VKSceneRenderTarget.h) | — |
| `VKPointLight`, `VKSceneUBO`, `VKSkyUBO`, `VKOverlayUBO`, `VKShadowSceneUBO` | [`Render/VK/VKShaderTypes.h`](../../../ToyLib/include/Render/VK/VKShaderTypes.h) | — |
| `VKTextureGPU` | [`Render/VK/VKTextureGPU.h`](../../../ToyLib/include/Render/VK/VKTextureGPU.h) | — |
| `VKUniformSet` | [`Render/VK/VKUniformSet.h`](../../../ToyLib/include/Render/VK/VKUniformSet.h) | — |
| `toy::vkutil::ReadFileBinary`, `toy::vkutil::CreateShaderModule`, `toy::vkutil::QueueFamilyIndices`, `toy::vkutil::SwapchainSupport` | [`Render/VK/VKUtil.h`](../../../ToyLib/include/Render/VK/VKUtil.h) | — |
| `VisualLayer` | [`Render/VisualLayer.h`](../../../ToyLib/include/Render/VisualLayer.h) | — |

### 空・天候・積雪

[API の解説と使用例](07-environment.md)

| 主な宣言 | ヘッダー | `ToyLib.h` |
|---|---|---|
| `OceanComponent` | [`Environment/OceanComponent.h`](../../../ToyLib/include/Environment/OceanComponent.h) | 直接 |
| `GroundPlaneComponent`, `GroundPlanePlacement` | [`Environment/GroundPlaneComponent.h`](../../../ToyLib/include/Environment/GroundPlaneComponent.h) | 直接 |
| `SkyDomeComponent` | [`Environment/SkyDomeComponent.h`](../../../ToyLib/include/Environment/SkyDomeComponent.h) | 直接 |
| `SkyDomeMeshGenerator::CreateSkyDomeVAO` | [`Environment/SkyDomeMeshGenerator.h`](../../../ToyLib/include/Environment/SkyDomeMeshGenerator.h) | 直接 |
| `SnowParticle`, `SnowFieldComponent` | [`Environment/SnowFieldComponent.h`](../../../ToyLib/include/Environment/SnowFieldComponent.h) | 直接 |
| `SpaceDomeComponent`, `SpaceDomeSettings` | [`Environment/SpaceDomeComponent.h`](../../../ToyLib/include/Environment/SpaceDomeComponent.h) | 直接 |
| `WeatherDomeComponent` | [`Environment/WeatherDomeComponent.h`](../../../ToyLib/include/Environment/WeatherDomeComponent.h) | 直接 |
| `WeatherManager` | [`Environment/WeatherManager.h`](../../../ToyLib/include/Environment/WeatherManager.h) | 直接 |
| `WeatherOverlayComponent` | [`Environment/WeatherOverlayComponent.h`](../../../ToyLib/include/Environment/WeatherOverlayComponent.h) | 直接 |
| `WeatherType`, `WeatherState` | [`Environment/WeatherTypes.h`](../../../ToyLib/include/Environment/WeatherTypes.h) | — |

### 移動

[API の解説と使用例](08-movement.md)

| 主な宣言 | ヘッダー | `ToyLib.h` |
|---|---|---|
| `DirMoveComponent` | [`Movement/DirMoveComponent.h`](../../../ToyLib/include/Movement/DirMoveComponent.h) | 直接 |
| `FPSMoveComponent` | [`Movement/FPSMoveComponent.h`](../../../ToyLib/include/Movement/FPSMoveComponent.h) | 直接 |
| `FollowMoveComponent` | [`Movement/FollowMoveComponent.h`](../../../ToyLib/include/Movement/FollowMoveComponent.h) | 直接 |
| `InertiaMoveComponent` | [`Movement/InertiaMoveComponent.h`](../../../ToyLib/include/Movement/InertiaMoveComponent.h) | 直接 |
| `MoveComponent` | [`Movement/MoveComponent.h`](../../../ToyLib/include/Movement/MoveComponent.h) | 直接 |
| `OrbitMoveComponent` | [`Movement/OrbitMoveComponent.h`](../../../ToyLib/include/Movement/OrbitMoveComponent.h) | 直接 |

### 物理と衝突判定

[API の解説と使用例](09-physics.md)

| 主な宣言 | ヘッダー | `ToyLib.h` |
|---|---|---|
| `OBB`, `BoundingVolumeComponent` | [`Physics/BoundingVolumeComponent.h`](../../../ToyLib/include/Physics/BoundingVolumeComponent.h) | 直接 |
| `TargetState`, `ColliderComponent` | [`Physics/ColliderComponent.h`](../../../ToyLib/include/Physics/ColliderComponent.h) | 直接 |
| `ColliderFlags` | [`Physics/ColliderFlags.h`](../../../ToyLib/include/Physics/ColliderFlags.h) | — |
| `GravityComponent` | [`Physics/GravityComponent.h`](../../../ToyLib/include/Physics/GravityComponent.h) | 直接 |
| `LaserColliderComponent` | [`Physics/LaserColliderComponent.h`](../../../ToyLib/include/Physics/LaserColliderComponent.h) | 直接 |
| `GroundSource`, `GroundHit`, `Ray`, `RaycastHit`, `ViewQueryDesc`, `ViewQueryHit`, `TerrainGrid`, `PhysWorld` | [`Physics/PhysWorld.h`](../../../ToyLib/include/Physics/PhysWorld.h) | 直接 |
| `SensorComponent`, `SensorComponent::Desc` | [`Physics/SensorComponent.h`](../../../ToyLib/include/Physics/SensorComponent.h) | 直接 |
| `toy::physics::SpheresOverlap`, `toy::physics::SweepSpheres` | [`Physics/SphereQueries.h`](../../../ToyLib/include/Physics/SphereQueries.h) | 直接 |

### 音声再生

[API の解説と使用例](10-audio.md)

| 主な宣言 | ヘッダー | `ToyLib.h` |
|---|---|---|
| `SoundComponent` | [`Audio/SoundComponent.h`](../../../ToyLib/include/Audio/SoundComponent.h) | 直接 |
| `AudioSystem` | [`Audio/AudioSystem.h`](../../../ToyLib/include/Audio/AudioSystem.h) | 直接 |

### UI

[API の解説と使用例](11-ui.md)

| 主な宣言 | ヘッダー | `ToyLib.h` |
|---|---|---|
| `ChoiceListActor`, `ChoiceListActor::Desc` | [`UI/ChoiceListActor.h`](../../../ToyLib/include/UI/ChoiceListActor.h) | 直接 |
| `ConfirmDialogActor`, `ConfirmDialogActor::Desc` | [`UI/ConfirmDialogActor.h`](../../../ToyLib/include/UI/ConfirmDialogActor.h) | 直接 |
| `MessageBoxActor`, `MessageBoxActor::Desc` | [`UI/MessageBoxActor.h`](../../../ToyLib/include/UI/MessageBoxActor.h) | 直接 |
| `MessageTextComponent` | [`UI/MessageTextComponent.h`](../../../ToyLib/include/UI/MessageTextComponent.h) | 直接 |
| `UIFrameStyle`, `UIFrame` | [`UI/UIFrame.h`](../../../ToyLib/include/UI/UIFrame.h) | 直接 |
| `UIAnchor`, `UIStretch`, `UIRect`, `UILayout`, `GetUIRootRect` | [`UI/UILayout.h`](../../../ToyLib/include/UI/UILayout.h) | 直接 |
| `UITransition`, `UIScreen` | [`UI/UIScreen.h`](../../../ToyLib/include/UI/UIScreen.h) | 直接 |
| `UIStack` | [`UI/UIStack.h`](../../../ToyLib/include/UI/UIStack.h) | 直接 |

### Developer Mode

[API の解説と使用例](12-engine-developer.md)

| 主な宣言 | ヘッダー | `ToyLib.h` |
|---|---|---|
| `DebugDraw` | [`Engine/Developer/DebugDraw.h`](../../../ToyLib/include/Engine/Developer/DebugDraw.h) | 直接 |
| `DebugDrawActor` | [`Engine/Developer/DebugDrawActor.h`](../../../ToyLib/include/Engine/Developer/DebugDrawActor.h) | 直接 |
| `DebugDrawComponent` | [`Engine/Developer/DebugDrawComponent.h`](../../../ToyLib/include/Engine/Developer/DebugDrawComponent.h) | 直接 |
| `DebugLine`, `DebugDrawSystem` | [`Engine/Developer/DebugDrawSystem.h`](../../../ToyLib/include/Engine/Developer/DebugDrawSystem.h) | 直接 |
| `DebugStats` | [`Engine/Developer/DebugStats.h`](../../../ToyLib/include/Engine/Developer/DebugStats.h) | — |
| `DebugWireframeComponent` | [`Engine/Developer/DebugWireframeComponent.h`](../../../ToyLib/include/Engine/Developer/DebugWireframeComponent.h) | — |

### ユーティリティ

[API の解説と使用例](13-utils.md)

| 主な宣言 | ヘッダー | `ToyLib.h` |
|---|---|---|
| `Ease`, `ApplyEase` | [`Utils/Easing.h`](../../../ToyLib/include/Utils/Easing.h) | — |
| `Plane`, `Frustum` | [`Utils/Frustum.h`](../../../ToyLib/include/Utils/Frustum.h) | — |
| `BuildFrustumFromMatrix`, `FrustumIntersectsAABB` | [`Utils/FrustumUtil.h`](../../../ToyLib/include/Utils/FrustumUtil.h) | — |
| `JsonHelper::LoadFromFile`, `JsonHelper::LoadWithUserOverride`, `JsonHelper::SaveToFile`, `JsonHelper::GetVector3` | [`Utils/JsonHelper.h`](../../../ToyLib/include/Utils/JsonHelper.h) | 直接 |
| `Vector2`, `Vector3`, `Matrix3`, `Matrix4`, `Quaternion`, `Math`, `Color` | [`Utils/MathUtil.h`](../../../ToyLib/include/Utils/MathUtil.h) | 直接 |
| `StringUtil::Format`, `StringUtil::Trim`, `StringUtil::Split`, `StringUtil::Join`, `StringUtil::ReadTextFileNormalized` | [`Utils/StringUtil.h`](../../../ToyLib/include/Utils/StringUtil.h) | 直接 |

## 関連資料

- [旧版の API リファレンス](../archive/toylib.md)には主要クラスの解説と ToyKit のシーン管理を掲載しています。
- [ToyKit API リファレンス](../toykit/README.md)では、シーン、Prefab、Behavior、Signal を扱います。

### ComputeProgramComponent

Vulkan の共有計算キューに複数の Dispatch を順に登録します。VKComputePipeline::CreateStorage は PointCompute と共通です。Reset は未記録ジョブをキャンセルし、古いバッファを遅延解放します。Output は PointCloud 用の弱参照を返すため、Reset 後は再接続が必要です。Download はキューを送信しフェンスで完了を待ちます。作品側の利用例は [ToyGen](../toygen/README.md) を参照してください。
