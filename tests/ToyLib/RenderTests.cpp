#include "TestSupport.h"
#include "Asset/AssetManager.h"
#include "Asset/Geometry/Mesh.h"
#include "Animation/AnimationPlayer.h"
#include <algorithm>
#include <filesystem>
#include "Environment/OceanHeightMap.h"
#include "Environment/GroundPlaneComponent.h"
#include "Render/IRenderOverlay.h"
#include "Render/LightingManager.h"
#include "../../ToyLib/src/Render/VK/Pipeline/VKPipelineResolver.h"
#include "Render/VK/Pipeline/VKPipelineLibrary.h"
#include <string_view>
#include <type_traits>
#include "../../ToyLib/src/Render/ShadowCamera.h"
#include "Render/GL/GLRenderer.h"
#include "../../ToyLib/src/Render/FrameQueueBuilder.h"
#include "../../ToyLib/src/Render/BucketTraversal.h"

namespace tests {

static void TestOceanHeightMap()
{
    toy::OceanHeightMap map;
    std::vector<toy::Rgba8> pixels;
    CHECK(!toy::OceanHeightMap::Rasterize({}, map, pixels));
    const toy::Polygon triangles[] = {
        {Vector3{10, -2, 20}, Vector3{14, 2, 20}, Vector3{10, -2, 24}},
        {Vector3{10, -2, 20}, Vector3{10, -2, 24}, Vector3{14, -2, 20}}
    };
    CHECK(toy::OceanHeightMap::Rasterize(triangles, map, pixels));
    CHECK(map.origin.x == 10 && map.origin.y == 20 && map.extent.x == 4);
    CHECK(map.minHeight == -2 && map.heightRange == 4);
    const auto p = pixels[map.Resolution / 2];
    CHECK(p[2] == 255 && pixels.back()[2] == 0);
    CHECK(std::abs((p[0]*256 + p[1])/65535.f - (.5f + .5f/map.Resolution)) < .00002f);
}

static void TestGroundPlane()
{
    toy::GroundPlanePlacement plane;
    const Vector3 owner(3, 4, 5);
    const Vector3 camera(-10, 50, 20);
    CHECK(plane.followCamera);
    CHECK(plane.WorldMatrix(camera, owner).GetTranslation().y == 0);
    plane.height = -2;
    plane.size = 80;
    const auto world = plane.WorldMatrix(camera, owner);
    const auto center = world.GetTranslation();
    CHECK(center.x == -10 && center.y == -2 && center.z == 20);
    CHECK(world.GetScale().x == 80 && world.GetScale().z == 80);
    CHECK(plane.WorldMatrix(Vector3(1, 90, 2), owner).GetTranslation().y == -2);

    plane.followCamera = false;
    for (const auto& eye : {camera, Vector3::Zero})
    {
        const auto fixed = plane.WorldMatrix(eye, owner).GetTranslation();
        CHECK(fixed.x == 3 && fixed.y == 2 && fixed.z == 5);
    }

    toy::MeshPayload payload{};
    CHECK(payload.GroundShaderParam() == 0);
    payload.groundTileSize = 8;
    CHECK(payload.GroundShaderParam() == 8);
    payload.groundFog = false;
    CHECK(payload.GroundShaderParam() == -8);
}

static void TestRendererSettings()
{
    toy::GLRenderer renderer;
    static_assert(std::is_same_v<decltype(renderer.IsShadowEnabled()), bool>);
    static_assert(std::is_same_v<decltype(renderer.IsVSyncEnabled()), bool>);
    for (bool enabled : {false, true})
    {
        renderer.SetShadowEnabled(enabled);
        CHECK(renderer.IsShadowEnabled() == enabled);
        // GL コンテキストなしで基底の設定値だけを確認する。
        renderer.IRenderer::SetVSync(enabled);
        CHECK(renderer.IsVSyncEnabled() == enabled);
    }

    const Vector3 point[] = {Vector3(0, 0, 0)};
    CHECK(renderer.UploadPolyline({}, false) == nullptr);
    CHECK(renderer.UploadPolyline(point, true) == nullptr);
}

static void TestVKPipelineResolver()
{
    using namespace toy;
    RenderItem item;
    auto expect = [&](std::string_view name, RenderPass pass = RenderPass::World) {
        const char* selected = VKPipelineResolver::SelectName(item, pass);
        CHECK(selected && name == selected);
    };

    item.type = RenderItemType::Ocean;
    expect("Ocean");
    CHECK(!VKPipelineResolver::SelectName(item, RenderPass::Shadow));
    item.type = RenderItemType::Sprite;
    expect("Sprite", RenderPass::UI);
    CHECK(!VKPipelineResolver::SelectName(item, RenderPass::Shadow));
    item.type = RenderItemType::Mesh;
    expect("Mesh");
    item.frontFace = FrontFace::CW;
    expect("Mesh_CW");
    item.cull = CullMode::None;
    expect("Mesh_NoCull");
    item.cull = CullMode::Back;
    expect("ShadowMesh", RenderPass::Shadow);

    item.type = RenderItemType::SkinnedMesh;
    item.blend = BlendMode::Alpha;
    expect("SkinnedMesh_Alpha_CW");
    item.blend = BlendMode::Additive;
    expect("SkinnedMesh_CW");
    item.depthWrite = false;
    expect("SkinnedMesh_Add");
    expect("ShadowSkinned", RenderPass::Shadow);
    const VKPipelineLibrary empty;
    const auto missing = VKPipelineResolver::Resolve(empty, item, RenderPass::World);
    CHECK(!missing.name && !missing.pipe);

    item.type = RenderItemType::UnlitMesh;
    expect("UnlitMesh_CullBack");
    item.depthWrite = true;
    expect("UnlitMesh_CullBack_DepthWrite");
    item.cull = CullMode::None;
    expect("UnlitMesh_DepthWrite");
    item.depthWrite = false;
    expect("UnlitQuad");
    item.type = RenderItemType::UnlitQuad;
    expect("UnlitQuad_Add");
    item.blend = BlendMode::Opaque;
    item.depthWrite = true;
    expect("UnlitQuad_Mask");
    item.depthWrite = false;
    item.blend = BlendMode::Additive;
    item.type = RenderItemType::Particle;
    expect("Particle");
    item.blend = BlendMode::Alpha;
    expect("Particle_Alpha");
    item.type = RenderItemType::Debug;
    expect("UnlitWire_NoDepthWrite");
    item.type = RenderItemType::Overlay;
    expect("WeatherOverlay");
    item.type = RenderItemType::Surface;
    expect("RenderSurface");
    item.type = RenderItemType::SkyDome;
    expect("SkyDome");
}

static void TestShadowCamera()
{
    using namespace toy;
    const Vector3 position(1.25f, -1.75f, 0.0f);
    const Vector3 forward(0, 0, 1);
    ShadowCamera camera{16, 8, 4, 36, 50};

    // ライトとカメラが +Z を向くと、ビューは平行移動だけになる。
    const auto raw = camera.Build(position, forward, forward);
    CHECK(raw[0].mat[3][0] == -1.25f / 8);
    CHECK(raw[0].mat[3][1] == 1.75f / 4);
    CHECK(raw[0].mat[3][2] == (50.0f - 30.0f - 4.0f) / 32);
    CHECK(raw[1].mat[0][0] == raw[0].mat[0][0] / 4);
    CHECK(raw[1].mat[1][1] == raw[0].mat[1][1] / 4);
    CHECK(raw[1].mat[3][2] == raw[0].mat[3][2]);

    // X は 1、Y は 0.5 単位で負の方向へ丸め、遠方にも同じビューを使う。
    camera.snapWidth = 16;
    camera.snapHeight = 16;
    const auto snapped = camera.Build(position, forward, forward);
    CHECK(snapped[0].mat[3][0] == -2.0f / 8);
    CHECK(snapped[0].mat[3][1] == 1.5f / 4);
    CHECK(snapped[1].mat[3][0] == -2.0f / 32);
    CHECK(snapped[1].mat[3][1] == 1.5f / 16);
    CHECK(snapped[0].mat[3][2] == raw[0].mat[3][2]);
}

// GPU の初期化なしで、キャプチャ中の状態と連続キャプチャ後の復元を検証する。
static void TestSceneCaptureScope()
{
    using namespace toy;
    struct TestRenderer : GLRenderer
    {
        using IRenderer::SceneCaptureScope;
        using IRenderer::BuildFrameQueue;
        using IRenderer::DrawCaptureItems;
        Matrix4 GetLightSpaceMatrix(int) const override { return Matrix4::Identity; }
        void UpdateShadowLightMatrices() override { throw std::runtime_error("capture updated shadows"); }
        void DrawItem(const RenderItem&, RenderPass pass, int cascade) override
        {
            CHECK(pass == RenderPass::World && cascade == -1);
            AddDrawCall();
        }
        using IRenderer::mFrameQueue;
        using IRenderer::mIsDrawingCapture;
    } renderer;

    renderer.SetProjectionMatrix(Matrix4::Identity);
    renderer.SetViewMatrix(Matrix4::CreateTranslation(Vector3(2, 0, 0)));
    auto& frame = renderer.mFrameQueue;
    frame.buckets.sky.push_back(frame.queue.Push(RenderItem{}));
    const auto* original = frame.queue.Items().data();

    SceneCaptureRequest request;
    request.view = Matrix4::CreateTranslation(Vector3(5, 0, 0));
    request.proj = Matrix4::CreateScale(3.0f);
    auto capture = [&] {
        TestRenderer::SceneCaptureScope scope(renderer, request);
        CHECK(renderer.mIsDrawingCapture);
        CHECK(renderer.GetViewMatrix().GetTranslation().x == 5.0f);
        CHECK(renderer.GetCameraPosition().x == -5.0f);
        CHECK(renderer.GetProjectionMatrix().mat[0][0] == 3.0f);
        renderer.BuildFrameQueue();
        CHECK(frame.queue.Items().empty() && frame.buckets.sky.empty());
        RenderItem item;
        item.type = RenderItemType::Mesh;
        frame.buckets.worldOpaque.push_back(frame.queue.Push(item));
        renderer.DrawCaptureItems(request);
    };

    capture();
    capture();
    renderer.AddDrawCall();
    CHECK(!renderer.mIsDrawingCapture);
    CHECK(renderer.GetRenderStats().captureCount == 2);
    CHECK(renderer.GetViewMatrix().GetTranslation().x == 2.0f);
    CHECK(renderer.GetCameraPosition().x == -2.0f);
    CHECK(renderer.GetProjectionMatrix().mat[0][0] == 1.0f);
    CHECK(frame.queue.Items().data() == original);
    CHECK(frame.buckets.sky == std::vector<uint32_t>{0});
    CHECK(renderer.GetRTTDrawCallCount() == 2 && renderer.GetDrawCallCount() == 1);
}

static void TestFrameQueueBuilder()
{
    using namespace toy;
    FrameQueue frame;
    FrameQueueBuilder builder{frame, [](const PipelineHandle& pipeline) -> uint64_t {
        return pipeline.ptrVKPipeline ? 1 : 2;
    }};
    auto submit = [&](RenderItem item) {
        const auto index = frame.queue.Push(item);
        builder.Classify(index);
        return index;
    };

    RenderItem item;
    item.type = RenderItemType::Mesh;
    item.drawOrder = 9;
    const auto last = submit(item);
    item.drawOrder = 1;
    const auto first = submit(item);
    const auto second = submit(item);
    item.blend = BlendMode::Alpha;
    const auto transparent = submit(item);
    item.layer = VisualLayer::Effect3D;
    item.type = RenderItemType::Debug;
    const auto pre = submit(item);
    item.type = RenderItemType::Particle;
    const auto overlay = submit(item);
    item.pass = RenderPass::UI;
    const auto ui = submit(item);

    item = {};
    item.pass = RenderPass::Shadow;
    item.type = RenderItemType::Mesh;
    const auto shadow = submit(item);
    item.pipeline.ptrVKPipeline = &frame;
    const auto priority = submit(item);
    builder.Sort();

    const auto& buckets = frame.buckets;
    CHECK(buckets.worldOpaque == std::vector<uint32_t>({first, second, last}));
    CHECK(buckets.worldTransparent == std::vector<uint32_t>{transparent});
    CHECK(buckets.effectPre == std::vector<uint32_t>{pre});
    CHECK(buckets.effectOverlay == std::vector<uint32_t>{overlay});
    CHECK(buckets.ui == std::vector<uint32_t>{ui});
    for (const auto& cascade : buckets.shadowCaster)
        CHECK(cascade == std::vector<uint32_t>({priority, shadow}));

    std::array<Matrix4, kShadowCascadeCountMax> lights;
    lights.fill(Matrix4::Identity);
    builder.Build({}, Matrix4::Identity, lights);
    CHECK(frame.queue.Items().empty() && buckets.worldOpaque.empty());
    for (const auto& cascade : buckets.shadowCaster) CHECK(cascade.empty());
}

static void TestFinalOverlay()
{
    using namespace toy;
    struct Renderer : IRenderer
    {
        bool ready = true;
        std::string events;
        void QueueCapture() { mSceneCaptureQueue.emplace_back(); }
        PipelineHandle GetPipelineHandle(const std::string&) override { return {}; }
        bool BeginFrame() override { return ready; }
        void DrawToRenderTarget(const SceneCaptureRequest&) override { events += 'C'; }
        void DrawShadowPass() override {}
        void RestoreAfterShadowPass() override {}
        void DrawSkyPass() override {}
        void DrawWorldPass() override { events += 'W'; }
        void DrawOverlayScreenPass() override {}
        void DrawPostEffectPass() override {}
        void DrawUIPass() override { events += 'U'; }
        void DrawFadePass() override { events += 'F'; }
        void EndFrame() override { events += 'E'; }
    } renderer;
    struct Overlay : IRenderOverlay
    {
        explicit Overlay(std::string& events) : log(events) {}
        std::string& log;
        void Submit() override { log += 'O'; }
    } overlay(renderer.events);

    renderer.Draw();
    CHECK(renderer.events == "WUFE");
    renderer.events.clear();
    renderer.QueueCapture();
    renderer.Draw(&overlay);
    CHECK(renderer.events == "CWUFOE");
    renderer.events.clear();
    renderer.ready = false;
    renderer.QueueCapture();
    renderer.Draw(&overlay);
    CHECK(renderer.events.empty());
    renderer.ready = true;
    renderer.Draw(&overlay);
    CHECK(renderer.events == "WUFOE");
}

static void TestRigidAttachments()
{
    toy::AssetManager assets;
    const auto root = std::filesystem::path(__FILE__).parent_path().parent_path().parent_path();
    assets.Mount("ToyKit", root / "ToyKit/Assets");
    auto mesh = assets.GetMesh("ToyKit/Models/RPGCharacters/Wizard.gltf");
    CHECK(mesh);
    std::vector<Matrix4> bind;
    mesh->ComputeBindPose(bind);
    CHECK(bind.size() == mesh->BoneIndices().size() + 5);
    CHECK(mesh->SkinParts().size() == 6);
    const auto* scene = mesh->GetScene();
    const auto checkPose = [&](const std::vector<Matrix4>& pose, bool rest) {
        for (const char* name : {"Face", "ShoulderPad.L", "ShoulderPad.R", "Wizard_Staff", "Pouch"})
        {
            const auto* node = scene->mRootNode->FindNode(name);
            CHECK(node && node->mNumMeshes == 1 && node->mParent);
            const auto& parts = mesh->SkinParts();
            auto part = std::find_if(parts.begin(), parts.end(), [&](const auto& p) {
                return p.meshIndex == node->mMeshes[0];
            });
            CHECK(part != parts.end() && part->paletteCount == 1);
            const auto& actual = pose.at(part->paletteOffset);
            Matrix4 parent;
            CHECK(mesh->BoneTransform(node->mParent->mName.C_Str(), pose, parent));
            auto world = node->mTransformation;
            for (auto* p = node->mParent; p; p = p->mParent) world = p->mTransformation * world;
            // 原点と各軸を比較し、回転・スケールの欠落や逆バインドの二重適用も検出する。
            for (auto v : {aiVector3D(), aiVector3D(1,0,0), aiVector3D(0,1,0), aiVector3D(0,0,1)})
            {
                auto local = node->mTransformation * v;
                auto expected = Vector3::Transform(Vector3(local.x, local.y, local.z), parent);
                if (rest)
                {
                    const auto w = world * v;
                    expected = Vector3(w.x, w.y, w.z);
                }
                CHECK((Vector3::Transform(Vector3(v.x, v.y, v.z), actual) - expected).LengthSq() < 1.e-6f);
            }
        }
    };
    checkPose(bind, true);
    toy::AnimationPlayer idle(mesh), moving(mesh);
    idle.Play(1);
    idle.Update(.1f);
    idle.Pause(true);
    moving.PlayBlend(1, 9, 1.f);
    moving.Update(.4f);
    moving.Update(.1f);
    checkPose(moving.GetFinalMatrices(), false);
    idle.Update(.4f);
    checkPose(idle.GetFinalMatrices(), false);
    checkPose(bind, true);

    // 通常のスキンと静的な地形には固定パーツ用の行列を追加しない。
    for (const char* path : {"ToyKit/Models/Hero/hero_m.gltf", "ToyKit/Models/Monsters/Big/Orc.gltf"})
    {
        auto character = assets.GetMesh(path);
        CHECK(character && !character->BoneIndices().empty());
        character->ComputeBindPose(bind);
        CHECK(bind.size() == character->BoneIndices().size());
        CHECK(character->SkinParts().size() == character->GetVertexArray().size());
        for (const auto& part : character->SkinParts())
            CHECK(part.paletteOffset == 0 && part.paletteCount == bind.size());
    }
    auto terrain = assets.GetMesh("ToyKit/Terrain/Field.glb");
    CHECK(terrain && terrain->SkinParts().empty() && terrain->GetShaderName() == "Mesh");
}

void RunRenderTests()
{
    TestRigidAttachments();
    toy::LightingManager lights;
    lights.SetFogMinDist(10);
    lights.SetFogMaxDist(200);
    CHECK(lights.IsAtmosphereEnabled());
    lights.SetAtmosphereEnabled(false);
    const auto clear = lights.BuildLightData(Matrix4::Identity);
    CHECK(clear.fogMinDist > 10000 && clear.fogMaxDist > clear.fogMinDist);
    CHECK(lights.GetFogMaxDist() == 200);
    lights.SetAtmosphereEnabled(true);
    const auto restored = lights.BuildLightData(Matrix4::Identity);
    CHECK(restored.fogMinDist == 10 && restored.fogMaxDist == 200);
    TestOceanHeightMap();
    TestGroundPlane();
    TestRendererSettings();
    TestVKPipelineResolver();
    TestShadowCamera();
    TestSceneCaptureScope();
    TestFinalOverlay();
    TestFrameQueueBuilder();
    using namespace toy;
    RenderStats stats;
    stats.RecordQueue(true, 3);
    stats.AddDrawCall(true);
    stats.RecordQueue(true, 5);
    stats.AddDrawCall(true);
    stats.RecordQueue(false, 7);
    stats.AddDrawCall(false);
    CHECK(stats.captureCount == 2);
    CHECK(stats.capture.queuedItemCount == 8 && stats.capture.drawCallCount == 2);
    CHECK(stats.main.queuedItemCount == 7 && stats.main.drawCallCount == 1);
    stats = {};
    CHECK(stats.captureCount == 0 && stats.capture.queuedItemCount == 0);
    CHECK(stats.main.drawCallCount == 0 && stats.capture.drawCallCount == 0);

    FrameQueue frame;
    auto& queue = frame.queue;
    auto& buckets = frame.buckets;
    auto add = [&](RenderItemType type, int id, RenderPass pass = RenderPass::World,
                   VisualLayer layer = VisualLayer::Object3D) {
        RenderItem item;
        item.type = type;
        item.drawOrder = id;
        item.pass = pass;
        item.layer = layer;
        return queue.Push(item);
    };
    buckets.sky = {add(RenderItemType::SkyDome, 1)};
    buckets.worldOpaque = {add(RenderItemType::Mesh, 3), UINT32_MAX, add(RenderItemType::SkinnedMesh, 2)};
    buckets.effectPre = {add(RenderItemType::Particle, 4)};
    buckets.worldTransparent = {add(RenderItemType::UnlitMesh, 5)};
    buckets.effectOverlay = {add(RenderItemType::UnlitQuad, 6)};
    // 別の分類に混入しても UI やキャプチャ自身の描画は除外する。
    buckets.worldOpaque.push_back(add(RenderItemType::Mesh, 7, RenderPass::UI));
    buckets.worldOpaque.push_back(add(RenderItemType::Mesh, 8, RenderPass::World, VisualLayer::UI));
    for (auto type : {RenderItemType::Surface, RenderItemType::Overlay, RenderItemType::Sprite, RenderItemType::Debug})
        buckets.worldOpaque.push_back(add(type, 9));

    SceneCaptureRequest request;
    auto capture = [&] {
        std::vector<int> order;
        render::ForEachCaptureItem(frame, request,
            [&](const RenderItem& item) { order.push_back(item.drawOrder); });
        return order;
    };
    CHECK(capture() == std::vector<int>({1, 3, 2, 4, 5, 6}));
    request.drawSky = false;
    CHECK(capture() == std::vector<int>({3, 2, 4, 5, 6}));
    request.drawWorld = false;
    CHECK(capture().empty());
    request.drawSky = true;
    CHECK(capture() == std::vector<int>{1});

    buckets.ui = {0};
    buckets.overlayScreen = {0};
    for (auto& cascade : buckets.shadowCaster) cascade.push_back(0);
    SpritePayload sprite;
    sprite.alpha = 0.5f;
    const auto payload = queue.PushSpritePayload(sprite);

    auto savedFrame = std::move(frame);
    frame.Clear();
    buckets.sky = {add(RenderItemType::SkyDome, 10)};
    CHECK(capture() == std::vector<int>{10});
    frame = std::move(savedFrame);
    CHECK(capture() == std::vector<int>{1});
    CHECK(queue.GetSpritePayload(payload).alpha == 0.5f);

    frame.Clear();
    CHECK(queue.Items().empty());
    CHECK(buckets.sky.empty() && buckets.ui.empty() && buckets.overlayScreen.empty());
    CHECK(buckets.worldOpaque.empty() && buckets.worldTransparent.empty());
    CHECK(buckets.effectPre.empty() && buckets.effectOverlay.empty());
    for (const auto& cascade : buckets.shadowCaster) CHECK(cascade.empty());
    CHECK(queue.PushSpritePayload(sprite) == 0);
    CHECK(add(RenderItemType::Mesh, 11) == 0);
}

} // namespace tests
