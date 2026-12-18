//======================================================================
// Render/VK/VKRenderer_SceneCapture.cpp
//
// SceneCapture 用描画
//  - capture ごとの SceneUBO / SceneSet slot を使う
//======================================================================

#include "Utils/Log.h"
#include "Graphics/Light/PointLightComponent.h"
#include "Render/LightingManager.h"
#include "Render/VK/Pipeline/VKPipeline.h"
#include "Render/VK/VKRenderer.h"
#include "Render/VK/VKUtil.h"
#include "Render/VK/VKSceneRenderTarget.h"
#include "Render/VK/VKShaderTypes.h"

#include <algorithm>
#include <cstring>

namespace toy
{

static void StoreMat4(float out16[16], const Matrix4& m)
{
    std::memcpy(out16, &m, sizeof(float) * 16);
}

//==============================================================
// CreateSceneUBO_Capture
//==============================================================
bool VKRenderer::CreateSceneUBO_Capture()
{
    DestroySceneUBO_Capture();

    if (mContext.Device() == VK_NULL_HANDLE)
    {
        return false;
    }
    if (mDescPool == VK_NULL_HANDLE)
    {
        return false;
    }
    if (mFrame.Count() == 0)
    {
        return false;
    }
    
    VKPipeline* meshPipe = mPipelines.Get("Mesh");
    if (!meshPipe || !meshPipe->IsValid())
    {
        toy::LogError("[VKRenderer] CreateSceneUBO_Capture: Mesh pipeline not found.");
        return false;
    }

    VkDescriptorSetLayout set0 = meshPipe->GetSetLayout(0);
    if (set0 == VK_NULL_HANDLE)
    {
        toy::LogError("[VKRenderer] CreateSceneUBO_Capture: set0 layout is null.");
        return false;
    }

    for (uint32_t si = 0; si < kMaxSceneCaptureSlots; ++si)
    {
        if (!mCaptureUniform[si].Create(mContext.Device(), mContext.PhysicalDevice(), mDescPool, set0, sizeof(VKSceneUBO),
                                        mFrame.Count()))
        {
            toy::LogError("[VKRenderer] CreateSceneUBO_Capture: slot=%u failed", si);
            DestroySceneUBO_Capture();
            return false;
        }
    }

    return true;
}

//==============================================================
// DestroySceneUBO_Capture
//==============================================================
void VKRenderer::DestroySceneUBO_Capture()
{
    for (uint32_t si = 0; si < kMaxSceneCaptureSlots; ++si)
    {
        mCaptureUniform[si].Destroy(mContext.Device(), mDescPool);
    }

    mCaptureSlotCursor = 0;
    mActiveCaptureSlot = -1;
}

//==============================================================
// UpdateSceneUBO_Capture
//==============================================================
void VKRenderer::UpdateSceneUBO_Capture(const Matrix4& viewProj)
{
    if (mActiveCaptureSlot < 0 || (size_t)mActiveCaptureSlot >= kMaxSceneCaptureSlots)
    {
        return;
    }

    VKSceneUBO ubo{};

    std::memcpy(ubo.viewProj, &viewProj, sizeof(float) * 16);

    Vector3 cameraPos = GetCameraPosition();
    ubo.cameraPos[0] = cameraPos.x;
    ubo.cameraPos[1] = cameraPos.y;
    ubo.cameraPos[2] = cameraPos.z;
    ubo.cameraPos[3] = 1.0f;

    Vector3 ambient(0.2f, 0.2f, 0.2f);
    DirectionalLight dirLight{};

    if (auto lm = GetLightingManager())
    {
        ambient = lm->GetAmbientColor();
        dirLight = lm->GetDirectionalLight();
    }

    ubo.ambient[0] = ambient.x;
    ubo.ambient[1] = ambient.y;
    ubo.ambient[2] = ambient.z;
    ubo.ambient[3] = 1.0f;

    ubo.dirDir[0] = dirLight.GetDirection().x;
    ubo.dirDir[1] = dirLight.GetDirection().y;
    ubo.dirDir[2] = dirLight.GetDirection().z;
    ubo.dirDir[3] = 0.0f;

    const Vector3 dd = dirLight.GetDiffuseColor();
    const Vector3 ds = dirLight.GetSpecularColor();

    ubo.dirDiffuse[0] = dd.x;
    ubo.dirDiffuse[1] = dd.y;
    ubo.dirDiffuse[2] = dd.z;
    ubo.dirDiffuse[3] = 1.0f;

    ubo.dirSpecular[0] = ds.x;
    ubo.dirSpecular[1] = ds.y;
    ubo.dirSpecular[2] = ds.z;
    ubo.dirSpecular[3] = 1.0f;

    ubo.numPointLights = 0;

    if (auto lm = GetLightingManager())
    {
        const auto& pls = lm->GetPointLights();

        const int count = (int)std::min<size_t>(pls.size(), 8);
        ubo.numPointLights = count;

        for (int i = 0; i < count; ++i)
        {
            const auto* pl = pls[i];
            if (!pl)
            {
                continue;
            }

            const Vector3 pos = pl->GetPosition();
            const Vector3 color = pl->GetColor();
            const float inten = pl->GetIntensity();
            const float c = pl->GetConstant();
            const float l = pl->GetLinear();
            const float q = pl->GetQuadratic();
            const float r = pl->GetRadius();

            ubo.pointLights[i].position_radius[0] = pos.x;
            ubo.pointLights[i].position_radius[1] = pos.y;
            ubo.pointLights[i].position_radius[2] = pos.z;
            ubo.pointLights[i].position_radius[3] = r;

            ubo.pointLights[i].color_intensity[0] = color.x;
            ubo.pointLights[i].color_intensity[1] = color.y;
            ubo.pointLights[i].color_intensity[2] = color.z;
            ubo.pointLights[i].color_intensity[3] = inten;

            ubo.pointLights[i].atten[0] = c;
            ubo.pointLights[i].atten[1] = l;
            ubo.pointLights[i].atten[2] = q;
            ubo.pointLights[i].atten[3] = 0.0f;
        }
    }

    Vector3 fogColor(0.5f, 0.6f, 0.7f);
    float fogMin = 50.0f;
    float fogMax = 200.0f;

    if (auto lm = GetLightingManager())
    {
        fogColor = lm->GetFogColor();
        fogMin = lm->GetFogMinDist();
        fogMax = lm->GetFogMaxDist();
    }

    ubo.fogColor[0] = fogColor.x;
    ubo.fogColor[1] = fogColor.y;
    ubo.fogColor[2] = fogColor.z;
    ubo.fogColor[3] = 1.0f;

    ubo.fogParams[0] = fogMin;
    ubo.fogParams[1] = fogMax;
    ubo.fogParams[2] = 0.0f;
    ubo.fogParams[3] = 0.0f;

    if ((int)mShadowCascades.size() == 2)
    {
        StoreMat4(ubo.shadowVP0, mShadowCascades[0].lightVP);
        StoreMat4(ubo.shadowVP1, mShadowCascades[1].lightVP);

        ubo.shadowParams[0] = GetCascadeSplit0();
        ubo.shadowParams[1] = GetCascadeBlend();
        ubo.shadowParams[2] = 1.0f;
        ubo.shadowParams[3] = GetShadowBias();
    }
    else
    {
        StoreMat4(ubo.shadowVP0, Matrix4::Identity);
        StoreMat4(ubo.shadowVP1, Matrix4::Identity);
        ubo.shadowParams[0] = 0.0f;
        ubo.shadowParams[1] = 0.0f;
        ubo.shadowParams[2] = 0.0f;
        ubo.shadowParams[3] = 0.0f;
    }

    ubo.shadowFlags[0] = static_cast<int>(mEnableShadow);
    ubo.shadowFlags[1] = 0;
    ubo.shadowFlags[2] = 0;
    ubo.shadowFlags[3] = 0;

    mCaptureUniform[mActiveCaptureSlot].Upload(mContext.Device(), mFrame.Index(), &ubo, sizeof(ubo));
}

//==============================================================
// DrawToRenderTarget
//==============================================================
void VKRenderer::DrawToRenderTarget(const SceneCaptureRequest& req)
{
    if (!req.rt)
    {
        return;
    }

    auto* vkrt = dynamic_cast<VKSceneRenderTarget*>(req.rt.get());
    if (!vkrt)
    {
        return;
    }

    if (mContext.Device() == VK_NULL_HANDLE || mFrame.Count() == 0)
    {
        return;
    }

    VkCommandBuffer cmd = mFrame.Commands();
    if (cmd == VK_NULL_HANDLE)
    {
        return;
    }

    if (mCaptureSlotCursor >= kMaxSceneCaptureSlots)
    {
        toy::LogWarn("[VKRenderer] SceneCapture slot exhausted. max=%u", kMaxSceneCaptureSlots);
        return;
    }

    const int slot = (int)mCaptureSlotCursor++;
    mActiveCaptureSlot = slot;

    {
        SceneCaptureScope capture(*this, req);
        BuildFrameQueue(req.hiddenActor.Resolve());

        const Matrix4 viewProj = mViewMatrix * mProjectionMatrix;
        UpdateSceneUBO_Capture(viewProj);

        vkutil::BeginColorRendering(cmd,
            {vkrt->GetColorImage(), vkrt->GetColorView(), vkrt->GetExtent(),
             vkrt->GetDepthImage(), vkrt->GetDepthView(), vkrt->GetDepthFormat()},
            {{mClearColor.x, mClearColor.y, mClearColor.z, 1.0f}});

        VkViewport vpstate{};
        vpstate.x = 0.0f;
        vpstate.y = (float)vkrt->GetExtent().height;
        vpstate.width = (float)vkrt->GetExtent().width;
        vpstate.height = -(float)vkrt->GetExtent().height;
        vpstate.minDepth = 0.0f;
        vpstate.maxDepth = 1.0f;
        vkCmdSetViewport(cmd, 0, 1, &vpstate);

        VkRect2D sc{};
        sc.offset = {0, 0};
        sc.extent = vkrt->GetExtent();
        vkCmdSetScissor(cmd, 0, 1, &sc);

        DrawCaptureItems(req);

        vkutil::EndColorRendering(cmd, vkrt->GetColorImage(), false);
    }

    mActiveCaptureSlot = -1;
    UpdateSceneUBO_World();
}
} // namespace toy
