#include "Environment/SkyDomeMeshGenerator.h"
// Environment/SkyDomeComponent.cpp
#include "Environment/SkyDomeComponent.h"

#include "Engine/Core/Actor.h"
#include "Engine/Core/Application.h"
#include "Render/IRenderer.h"
#include "Render/RenderQueue.h"
#include "Render/RenderItem.h"
#include "Asset/Geometry/VertexArray.h"

namespace toy {

SkyDomeComponent::SkyDomeComponent(Actor* owner, int drawOrder, VisualLayer layer)
    : VisualComponent(owner, drawOrder, layer)
{
    mSkyVAO = SkyDomeMeshGenerator::CreateSkyDomeVAO(32, 16, 1.0f);
    mPipelineName = "SkyDome";
    
    auto light = GetOwner()->GetApp()->GetRenderer()->GetLightingManager();
    SetLightingManager(light);
    
}
SkyDomeComponent::~SkyDomeComponent() = default;



void SkyDomeComponent::Update(float /*deltaTime*/)
{
    // 天候の変化や背景の回転など、時間に依存する処理は派生クラスで行う。
}

void SkyDomeComponent::GatherRenderItems(RenderQueue& outQueue)
{
    if (!mIsVisible)
    {
        return;
    }
    if (!mSkyVAO)
    {
        return;
    }

    auto* renderer = GetOwner()->GetApp()->GetRenderer();
    if (!renderer)
    {
        return;
    }

    // カメラ位置に追従
    const Matrix4 invView = renderer->GetInvViewMatrix();
    const Vector3 camPos  = invView.GetTranslation();

    const Matrix4 world =
        Matrix4::CreateScale(mSkyScale) *
        Matrix4::CreateTranslation(camPos);

    const Matrix4 view = renderer->GetViewMatrix();
    const Matrix4 proj = renderer->GetProjectionMatrix();
    const Matrix4 viewProj = view * proj;

    RenderItem it {};
    it.pass      = RenderPass::World;
    it.layer     = mLayer;
    it.drawOrder = GetDrawOrder();
    it.type      = RenderItemType::SkyDome;
    it.dispatch  = GetDispatch(it.type);

    // Sky定番
    it.depthTest  = true;
    it.depthWrite = false;
    it.blend      = BlendMode::Opaque;
    it.cull       = CullMode::None;
    it.frontFace  = FrontFace::CCW;

    it.pipeline   = renderer->GetPipelineHandle(mPipelineName);
    it.geometry.ptr = mSkyVAO.get();

    it.world    = world;
    it.viewProj = viewProj;

    it.topology   = PrimitiveTopology::Triangles;
    it.indexCount = mSkyVAO->GetNumIndices();

    SkyDomePayload sky{};
    sky.world = world;
    sky.useMVP = true;
    sky.mvp = world * view * proj;
    FillSkyPayload(sky);
    it.payloadIndex = outQueue.PushSkyDomePayload(sky);

    outQueue.Push(it);
}
} // namespace toy
