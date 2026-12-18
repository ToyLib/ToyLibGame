#include "TestSupport.h"
#include "Render/IRenderTarget.h"
#include "ToyLib.h"
#include "Asset/Geometry/VertexArray.h"
#include "Asset/Material/Material.h"
#include "Graphics/Mesh/MeshComponent.h"
#include "Render/RenderBackendState.h"
#include <iostream>

namespace {
struct MaterialSmoke final : toy::Application
{
    toy::SceneCaptureRequest capture;
    std::shared_ptr<toy::Material> shared;
    int frame{};
    void CheckPipelines()
    {
        using namespace toy;
        auto* renderer = GetRenderer();
        RenderItem item{};
        auto expect = [&](const char* gl, const char* vk) {
            const auto handle = renderer->GetMeshPipeline(item);
            const auto registered = renderer->GetPipelineHandle(RenderBackendState::Get().IsVK() ? vk : gl);
            CHECK(handle.IsValid() && registered.IsValid());
            CHECK(handle.ptrGLShader == registered.ptrGLShader);
            CHECK(handle.ptrVKPipeline == registered.ptrVKPipeline);
        };
        item.type = RenderItemType::Mesh;
        expect("Mesh", "Mesh");
        item.frontFace = FrontFace::CW;
        expect("Mesh", "Mesh_CW");
        item.cull = CullMode::None;
        expect("Mesh", "Mesh_NoCull");
        item.pass = RenderPass::Shadow;
        expect("ShadowMesh", "ShadowMesh");
        item.type = RenderItemType::SkinnedMesh;
        expect("ShadowSkinned", "ShadowSkinned");
        item.pass = RenderPass::World;
        item.cull = CullMode::Back;
        expect("Skinned", "SkinnedMesh_CW");
        item.blend = BlendMode::Alpha;
        expect("Skinned", "SkinnedMesh_Alpha_CW");
        item.frontFace = FrontFace::CCW;
        expect("Skinned", "SkinnedMesh_Alpha");
        item.blend = BlendMode::Additive;
        item.depthWrite = true;
        expect("Skinned", "SkinnedMesh");
        item.depthWrite = false;
        expect("Skinned", "SkinnedMesh_Add");
    }

    void InitGame() override
    {
        CheckPipelines();
        capture.rt = GetRenderer()->CreateRenderTarget();
        CHECK(capture.rt && capture.rt->Create(256, 256));
        capture.view = Matrix4::CreateLookAt(Vector3(0, 4, -9), Vector3(0, 1, 0), Vector3(0,1,0));
        capture.proj = GetRenderer()->GetProjectionMatrix();
        GetRenderer()->SetViewMatrix(capture.view);
        const float positions[] = {-1,0,0, 1,0,0, 0,2,0};
        const float normals[] = {0,0,-1, 0,0,-1, 0,0,-1};
        const float uv[] = {0,0, 1,0, 0,1};
        const unsigned indices[] = {0,2,1, 0,1,2};
        auto geo = std::make_shared<toy::VertexArray>(3, positions, normals, uv, 6, indices);
        shared = std::make_shared<toy::Material>();
        shared->SetOverrideColor(true, Vector3(1,0,0));
        for (int i = 0; i < 3; ++i)
        {
            auto* actor = GetActorManager()->Create<toy::Actor>();
            actor->SetPosition(Vector3(2*i-2, 1, 0));
            auto* mesh = actor->CreateComponent<toy::MeshComponent>(100+i);
            CHECK(mesh->SetGeometry(geo, shared));
            if (i == 1)
            {
                mesh->SetContourColor(Vector3(0,1,0));
                mesh->SetContourFactor(1.1f);
            }
        }
    }
    void UpdateGame(float) override
    {
        GetRenderer()->RequestSceneCapture(capture);
        ++frame;
        if (frame == 8)
        {
            CHECK(GetRenderer()->GetDrawCallCount() > 0);
            std::cout << "persistent override " << shared->GetOverrideColor() << std::endl;
            CHECK(shared->GetOverrideColor() && shared->GetUniformColor().x == 1);
            CHECK(GetRenderer()->GetRenderStats().captureCount == 1);
            shared->SetOverrideColor(false, Vector3(0,0,0));
        }
        if (frame == 12)
        {
            auto map = std::make_shared<toy::Texture>();
            const unsigned char pixel[] = {255, 127, 0, 255};
            CHECK(map->CreateFromPixels(pixel, 1, 1, true));
            shared->SetDiffuseMap(map);
            shared->SetUseTexture(false);
        }
        if (frame == 16) shared->SetUseTexture(true);
        if (frame == 20) CHECK(SDL_SetWindowSize(GetSDLWindow(), 960, 540));
        if (frame == 22) GetRenderer()->SetVSync(!GetRenderer()->IsVSyncEnabled());
        if (frame == 25) CheckPipelines();
        if (frame == 26)
        {
            SDL_Event quit{};
            quit.type = SDL_EVENT_QUIT;
            CHECK(SDL_PushEvent(&quit));
        }
    }
    void ShutdownGame() override { capture.rt.reset(); shared.reset(); }
};
}

int main(int argc, char** argv)
{
    if (argc > 1) toy::RenderBackendState::Get().Set(toy::ParseRenderBackend(argv[1]));
    MaterialSmoke app;
    CHECK(app.Initialize());
    app.RunLoop();
    app.Shutdown();
    CHECK(app.frame >= 26);
}
