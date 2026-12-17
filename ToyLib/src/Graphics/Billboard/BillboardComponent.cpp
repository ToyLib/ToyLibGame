#include "Graphics/Billboard/BillboardComponent.h"

#include "Asset/Material/Texture.h"
#include "Engine/Core/Actor.h"
#include "Engine/Core/Application.h"
#include "Render/IRenderer.h"

#include "Render/LightingManager.h"
#include <algorithm>
#include <cmath>

namespace toy {

BillboardComponent::BillboardComponent(Actor* a, int drawOrder, VisualLayer layer)
    : VisualComponent(a, drawOrder, layer)
{
    // Shader / Geometry は Renderer 側で選ぶのでここでは持たない（新パス）
    mPipelineName = "UnlitQuad";
}

Matrix4 BillboardComponent::BillboardWorld(const Vector3& position, const Vector3& camera) const
{
    Vector3 direction = position - camera;
    direction.y = 0.f;
    if (direction.LengthSq() < 1.e-6f)
        direction = Vector3::UnitZ;
    else
        direction.Normalize();

    const float yaw = std::atan2(direction.x, direction.z);
    const float scale = GetScale() * GetOwner()->GetScale();
    return Matrix4::CreateScale(mTexture->GetWidth() * scale, mTexture->GetHeight() * scale, 1.f)
         * Matrix4::CreateRotationY(yaw)
         * Matrix4::CreateTranslation(position);
}

void BillboardComponent::GatherRenderItems(RenderQueue& out)
{
    if (!mIsVisible || !mTexture)
        return;

    auto* owner = GetOwner();
    auto* renderer = owner ? owner->GetApp()->GetRenderer() : nullptr;
    if (!renderer)
        return;

    const auto world = BillboardWorld(owner->GetWorldTransform().GetTranslation(),
                                      renderer->GetInvViewMatrix().GetTranslation());
    const auto view = renderer->GetViewMatrix();
    const auto proj = renderer->GetProjectionMatrix();

    UnlitQuadPayload bp{};
    bp.alphaMask = mAlphaMask;
    bp.useFog = mEnableFog;
    if (mShading == Shading::SimpleLit)
    {
        if (auto lights = renderer->GetLightingManager())
        {
            // 上向きの仮想法線を使い、カメラの回転で明るさが変わるのを防ぐ。
            const auto& sun = lights->GetDirectionalLight();
            const float diffuse = std::max(0.f, -sun.GetDirection().y);
            bp.tint = lights->GetAmbientColor() + sun.DiffuseColor * diffuse;
            bp.useTint = true;
        }
    }
    const uint32_t payloadIndex = out.PushUnlitQuad(bp);

    //--------------------------------------------------------------------------
    // RenderItem
    //--------------------------------------------------------------------------

    RenderItem it{};
    it.type      = RenderItemType::UnlitQuad;
    it.pass      = RenderPass::World;
    it.dispatch  = GetDispatch(it.type);
    it.layer     = mLayer;
    it.drawOrder = mDrawOrder;

    it.pipeline = renderer->GetPipelineHandle(mPipelineName);
    it.viewProj = view * proj;
    it.world    = world;

    // Common quad
    it.geometry   = renderer->GetSurfaceQuadHandle();
    it.indexCount = 6;

    // Texture (no Material)
    it.texture     = renderer->ToHandle(mTexture);
    it.textureUnit = 0;

    // Payload link
    it.payloadIndex = payloadIndex;

    // Render state
    it.depthTest  = true;
    it.depthWrite = mAlphaMask;
    it.blend      = mAlphaMask ? BlendMode::Opaque
                               : (mIsBlendAdd ? BlendMode::Additive : BlendMode::Alpha);

    // Visibility priority for a single quad
    it.cull      = mAlphaMask ? CullMode::None : CullMode::Back;
    it.frontFace = FrontFace::CCW;

    out.Push(it);
}
} // namespace toy
