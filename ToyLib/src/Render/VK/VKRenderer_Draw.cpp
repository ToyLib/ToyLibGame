//======================================================================
// Render/VK/VKRenderer_Draw.cpp
//  描画パスに応じてワールド用と UI 用の SceneSet を切り替える。
//  スワップチェーンへ直接描く場合はワールドと UI で同じレンダーパスを共有する。
//  後続の描画が終わるまでパスを閉じず、フレーム終了前にまとめて閉じる。
//======================================================================
#include "Utils/Log.h"
#include "../BucketTraversal.h"
#include "Pipeline/VKPipelineResolver.h"
#include "Render/VK/VKPushConstants.h"
#include "Render/VK/VKRenderer.h"

#include "Render/RenderItemPayloads.h"
#include "Render/VK/Pipeline/VKPipeline.h"
#include "Render/VK/VKSceneRenderTarget.h"

#include "Asset/Geometry/VK/VKVertexArrayBackend.h"
#include "Asset/Geometry/VertexArray.h"
#include "Asset/Material/Material.h"

#include <cstring>

namespace toy
{

static void DrawGeometry(VKRenderer& renderer, VkCommandBuffer cmd, const RenderItem& it)
{
    if (it.indexCount > 0)
    {
        vkCmdDrawIndexed(cmd, it.indexCount, 1, 0, 0, 0);
    }
    else if (it.vertexCount > 0)
    {
        vkCmdDraw(cmd, it.vertexCount, 1, 0, 0);
    }
    else
    {
        return;
    }
    renderer.AddDrawCall();
}

static void StoreMat4(float out16[16], const Matrix4& m)
{
    std::memcpy(out16, &m, sizeof(float) * 16);
}

//--------------------------------------------------------------
// VertexArray bind (VK backend)
//--------------------------------------------------------------
static bool BindVertexArrayVK(VkCommandBuffer cmd, const GeometryHandle& gh)
{
    if (!cmd)
    {
        return false;
    }

    const VertexArray* va = gh.ptr;
    if (!va)
    {
        return false;
    }

    auto* backend = (VKVertexArrayBackend*)va->GetBackend();
    if (!backend)
    {
        return false;
    }

    VkBuffer vb = (VkBuffer)backend->GetVKVertexBuffer();
    if (vb == VK_NULL_HANDLE)
    {
        return false;
    }

    VkDeviceSize offset = 0;
    vkCmdBindVertexBuffers(cmd, 0, 1, &vb, &offset);

    VkBuffer ib = (VkBuffer)backend->GetVKIndexBuffer();
    if (ib != VK_NULL_HANDLE)
    {
        vkCmdBindIndexBuffer(cmd, ib, 0, (VkIndexType)backend->GetVKIndexType());
    }

    return true;
}

//--------------------------------------------------------------
// Swapchain renderpass helpers
//--------------------------------------------------------------
static inline bool IsValidExtent(const VkExtent2D& e)
{
    return e.width > 0 && e.height > 0;
}

void VKRenderer::BeginSwapchainRenderPassIfNeeded()
{
    if (mDevice == VK_NULL_HANDLE || mFrames.empty())
    {
        return;
    }
    if (mIsInRenderPass)
    {
        return;
    }

    VkCommandBuffer cmd = mFrames[mFrameIndex].cmd;
    if (cmd == VK_NULL_HANDLE)
    {
        return;
    }

    VkRenderPass renderPass = VK_NULL_HANDLE;
    VkFramebuffer framebuffer = VK_NULL_HANDLE;
    VkExtent2D extent{};

    if (mRenderToSceneRTThisFrame)
    {
        auto* vkrt = dynamic_cast<VKSceneRenderTarget*>(mSceneRT.get());
        if (!vkrt)
        {
            return;
        }

        renderPass = vkrt->GetRenderPass();
        framebuffer = vkrt->GetFramebuffer();
        extent = vkrt->GetExtent();
    }
    else
    {
        if (!IsValidExtent(mSwapchainExtent))
        {
            return;
        }
        if (mRenderPass == VK_NULL_HANDLE)
        {
            return;
        }
        if (mImageIndex >= mFramebuffers.size())
        {
            return;
        }
        if (mFramebuffers[mImageIndex] == VK_NULL_HANDLE)
        {
            return;
        }

        renderPass = mRenderPass;
        framebuffer = mFramebuffers[mImageIndex];
        extent = mSwapchainExtent;
    }

    VkClearValue clears[2]{};
    clears[0].color.float32[0] = mClearColor.x;
    clears[0].color.float32[1] = mClearColor.y;
    clears[0].color.float32[2] = mClearColor.z;
    clears[0].color.float32[3] = 1.0f;
    clears[1].depthStencil.depth = 1.0f;
    clears[1].depthStencil.stencil = 0;

    VkRenderPassBeginInfo rp{};
    rp.sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO;
    rp.renderPass = renderPass;
    rp.framebuffer = framebuffer;
    rp.renderArea.offset = {0, 0};
    rp.renderArea.extent = extent;
    rp.clearValueCount = 2;
    rp.pClearValues = clears;

    vkCmdBeginRenderPass(cmd, &rp, VK_SUBPASS_CONTENTS_INLINE);
    mIsInRenderPass = true;

    VkViewport vp{};
    vp.x = 0.0f;
    vp.y = (float)extent.height;
    vp.width = (float)extent.width;
    vp.height = -(float)extent.height;
    vp.minDepth = 0.0f;
    vp.maxDepth = 1.0f;
    vkCmdSetViewport(cmd, 0, 1, &vp);

    VkRect2D sc{};
    sc.offset = {0, 0};
    sc.extent = extent;
    vkCmdSetScissor(cmd, 0, 1, &sc);
}

void VKRenderer::EndSwapchainRenderPassIfNeeded()
{
    if (mDevice == VK_NULL_HANDLE || mFrames.empty())
    {
        return;
    }
    if (!mIsInRenderPass)
    {
        return;
    }

    VkCommandBuffer cmd = mFrames[mFrameIndex].cmd;
    if (cmd == VK_NULL_HANDLE)
    {
        return;
    }

    vkCmdEndRenderPass(cmd);
    mIsInRenderPass = false;
}

//======================================================================
// Passes
//======================================================================
void VKRenderer::DrawBackgroundPass()
{
    if (mFrameQueue.buckets.background2D.empty()) return;
    BeginSwapchainRenderPassIfNeeded();
    if (mIsInRenderPass) DrawBucket_UI(mFrameQueue.buckets.background2D);
}

void VKRenderer::DrawSkyPass()
{
    if (mDevice == VK_NULL_HANDLE || mFrames.empty())
    {
        return;
    }

    if (mFrameQueue.buckets.sky.empty())
    {
        return;
    }

    BeginSwapchainRenderPassIfNeeded();
    if (!mIsInRenderPass)
    {
        return;
    }

    DrawBucket_Sky(mFrameQueue.buckets.sky);
}

void VKRenderer::DrawWorldPass()
{
    if (mDevice == VK_NULL_HANDLE || mFrames.empty())
    {
        return;
    }

    BeginSwapchainRenderPassIfNeeded();

    if (!mIsInRenderPass)
    {
        return;
    }

    DrawBucket_World(mFrameQueue.buckets.worldOpaque);
    DrawBucket_World(mFrameQueue.buckets.effectPre);
    DrawBucket_World(mFrameQueue.buckets.worldTransparent);
    DrawBucket_World(mFrameQueue.buckets.effectOverlay);
}

void VKRenderer::DrawOverlayScreenPass()
{
    if (mDevice == VK_NULL_HANDLE || mFrames.empty())
    {
        return;
    }

    if (mFrameQueue.buckets.overlayScreen.empty())
    {
        return;
    }

    BeginSwapchainRenderPassIfNeeded();
    if (!mIsInRenderPass)
    {
        return;
    }

    DrawBucket_OverlayScreen(mFrameQueue.buckets.overlayScreen);
}

void VKRenderer::DrawFadePass()
{
    if (!mEnableFade)
    {
        return;
    }

    if (mDevice == VK_NULL_HANDLE || mFrames.empty())
    {
        return;
    }

    BeginSwapchainRenderPassIfNeeded();
    if (!mIsInRenderPass)
    {
        return;
    }

    if (!mFullScreenQuad)
    {
        return;
    }

    VkCommandBuffer cmd = mFrames[mFrameIndex].cmd;
    if (cmd == VK_NULL_HANDLE)
    {
        return;
    }

    GeometryHandle gh{};
    gh.ptr = mFullScreenQuad.get();

    if (!BindVertexArrayVK(cmd, gh))
    {
        return;
    }

    VKPipeline* pipe = mPipelines.Get("Fade");
    if (!pipe || !pipe->IsValid())
    {
        return;
    }

    pipe->Bind(cmd);

    VKFadePC pc{};
    pc.colorAlpha[0] = mFadeColor.x;
    pc.colorAlpha[1] = mFadeColor.y;
    pc.colorAlpha[2] = mFadeColor.z;
    pc.colorAlpha[3] = mFadeAlpha;

    vkCmdPushConstants(cmd, pipe->GetPipelineLayout(), VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof(VKFadePC), &pc);

    vkCmdDrawIndexed(cmd, 6, 1, 0, 0, 0);

    AddDrawCall();
}

void VKRenderer::DrawUIPass()
{
    BeginSwapchainRenderPassIfNeeded();
    if (!mIsInRenderPass)
    {
        return;
    }

    DrawBucket_UI(mFrameQueue.buckets.ui);

    // 念のため World 用 UBO に戻す
    UpdateSceneUBO_World();
}

//======================================================================
// DrawItem
//======================================================================
void VKRenderer::DrawItem(const RenderItem& it, RenderPass pass, int cascadeIndex)
{
    if (mDevice == VK_NULL_HANDLE || mFrames.empty())
    {
        return;
    }

    VkCommandBuffer cmd = mFrames[mFrameIndex].cmd;
    if (cmd == VK_NULL_HANDLE)
    {
        return;
    }

    if (it.type == RenderItemType::PointCloud && it.gpuInstanceVB)
    {
        const auto buffer = reinterpret_cast<VkBuffer>(it.gpuInstanceVB);
        constexpr VkDeviceSize offset = 0;
        vkCmdBindVertexBuffers(cmd, 0, 1, &buffer, &offset);
    }
    else if (it.type != RenderItemType::Particle)
    {
        if (!BindVertexArrayVK(cmd, it.geometry))
        {
            return; // バインド失敗 — stale/null バッファで DrawCall を発行しない
        }
    }

    //----------------------------------------------------------
    // SceneSet 選択（World / UI / Shadow）
    //----------------------------------------------------------
    const bool isUI = (pass == RenderPass::UI);
    const bool isShadow = (pass == RenderPass::Shadow);

    VkDescriptorSet sceneSet = VK_NULL_HANDLE;

    if (isShadow)
    {
        if (cascadeIndex < 0 || cascadeIndex >= kShadowCascadeCount)
        {
            return;
        }
        sceneSet = mShadowUniform[cascadeIndex].GetSet(mFrameIndex);
        if (sceneSet == VK_NULL_HANDLE)
        {
            return;
        }
    }
    else if (isUI)
    {
        sceneSet = mSceneUniformUI.GetSet(mFrameIndex);
        if (sceneSet == VK_NULL_HANDLE)
        {
            return;
        }
    }
    else
    {
        if (mIsDrawingCapture)
        {
            if (mActiveCaptureSlot < 0 || (size_t)mActiveCaptureSlot >= kMaxSceneCaptureSlots)
            {
                return;
            }

            sceneSet = mCaptureUniform[mActiveCaptureSlot].GetSet(mFrameIndex);
            if (sceneSet == VK_NULL_HANDLE)
            {
                return;
            }
        }
        else
        {
            sceneSet = mSceneUniformWorld.GetSet(mFrameIndex);
            if (sceneSet == VK_NULL_HANDLE)
            {
                return;
            }
        }
    }

    const auto pipeline = VKPipelineResolver::Resolve(mPipelines, it, pass);
    if (!pipeline.pipe)
    {
        return;
    }

    // タイプ別 private ヘルパーへ委譲
    if (isShadow)
    {
        DrawItem_Shadow(cmd, it, sceneSet, pipeline);
        return;
    }

    switch (it.type)
    {
        case RenderItemType::Sprite:
            DrawItem_Sprite(cmd, it, sceneSet, pipeline);
            break;
        case RenderItemType::Mesh:
            DrawItem_Mesh(cmd, it, sceneSet, pipeline);
            break;
        case RenderItemType::SkinnedMesh:
            DrawItem_Skinned(cmd, it, sceneSet, pipeline);
            break;
        case RenderItemType::UnlitMesh:
        case RenderItemType::UnlitQuad:
            DrawItem_UnlitQuad(cmd, it, sceneSet, pipeline);
            break;
        case RenderItemType::Ocean:
        {
            auto* pipe = pipeline.pipe;
            auto heightSet = GetOrCreateBaseMapSet(it.texture.ptr, pipeline.name);
            if (heightSet == VK_NULL_HANDLE) return;
            VkDescriptorSet sets[] = {sceneSet, heightSet};
            pipe->Bind(cmd);
            vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, pipe->GetPipelineLayout(),
                                    0, 2, sets, 0, nullptr);
            const auto center = it.world.GetTranslation();
            VKOceanPC pc{{center.x, center.y, center.z, it.world.GetScale().x}, {}};
            pc.surface = GetOceanPayload(it.payloadIndex);
            vkCmdPushConstants(cmd, pipe->GetPipelineLayout(),
                               VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof(pc), &pc);
            DrawGeometry(*this, cmd, it);
            break;
        }
        case RenderItemType::SkyDome:
            DrawItem_SkyDome(cmd, it, sceneSet, pipeline);
            break;
        case RenderItemType::Overlay:
            DrawItem_Overlay(cmd, it, pipeline);
            break;
        case RenderItemType::Debug:
            DrawItem_Debug(cmd, it, sceneSet, pipeline);
            break;
        case RenderItemType::Surface:
            DrawItem_Surface(cmd, it, sceneSet, pipeline);
            break;
        case RenderItemType::PointCloud:
        {
            auto* pipe = pipeline.pipe;
            pipe->Bind(cmd);
            vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, pipe->GetPipelineLayout(),
                                    0, 1, &sceneSet, 0, nullptr);
            const float params[] = {1.f / GetScreenWidth(), 1.f / GetScreenHeight(), it.pointOpacity, 0.f};
            vkCmdPushConstants(cmd, pipe->GetPipelineLayout(), VK_SHADER_STAGE_VERTEX_BIT, 0,
                               sizeof(params), params);
            vkCmdDraw(cmd, 6, it.instanceCount, 0, 0);
            AddDrawCall();
            break;
        }
        case RenderItemType::Particle:
            DrawItem_Particle(cmd, it, sceneSet, pipeline);
            break;
        default:
            break;
    }
}

//==============================================================
// DrawItem_Shadow
//==============================================================
void VKRenderer::DrawItem_Shadow(VkCommandBuffer cmd, const RenderItem& it, VkDescriptorSet sceneSet, VKResolvedPipeline pipeline)
{
    const auto [pipelineName, pipe] = pipeline;
    pipe->Bind(cmd);

    if (it.type == RenderItemType::Mesh)
    {
        vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, pipe->GetPipelineLayout(), 0, 1, &sceneSet, 0,
                                nullptr);

        VKShadowPC pc{};
        StoreMat4(pc.world, it.world);

        vkCmdPushConstants(cmd, pipe->GetPipelineLayout(), VK_SHADER_STAGE_VERTEX_BIT, 0, sizeof(VKShadowPC), &pc);

        DrawGeometry(*this, cmd, it);
        return;
    }

    if (it.type == RenderItemType::SkinnedMesh)
    {
        VkDescriptorSet skinnedSet = AcquireSkinnedSet(it.matrixPalette, (uint32_t)it.paletteCount, pipelineName);
        if (skinnedSet == VK_NULL_HANDLE)
        {
            return;
        }

        VkDescriptorSet emptySet1 = GetOrCreateEmptySet(pipelineName, 1);
        if (emptySet1 == VK_NULL_HANDLE)
        {
            return;
        }

        VkDescriptorSet sets[3] = {sceneSet, emptySet1, skinnedSet};

        vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, pipe->GetPipelineLayout(), 0, 3, sets, 0,
                                nullptr);

        VKShadowPC pc{};
        StoreMat4(pc.world, it.world);

        vkCmdPushConstants(cmd, pipe->GetPipelineLayout(), VK_SHADER_STAGE_VERTEX_BIT, 0, sizeof(VKShadowPC), &pc);

        DrawGeometry(*this, cmd, it);
    }
}

//==============================================================
// DrawItem_Sprite
//==============================================================
void VKRenderer::DrawItem_Sprite(VkCommandBuffer cmd, const RenderItem& it, VkDescriptorSet sceneSet, VKResolvedPipeline pipeline)
{
    const auto [pipelineName, pipe] = pipeline;
    VkDescriptorSet baseMapSet = GetOrCreateBaseMapSet(it.texture.ptr, pipelineName);
    if (baseMapSet == VK_NULL_HANDLE)
    {
        return;
    }

    VkDescriptorSet sets[2] = {sceneSet, baseMapSet};
    pipe->Bind(cmd);
    vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, pipe->GetPipelineLayout(), 0, 2, sets, 0, nullptr);

    Vector3 color(1, 1, 1);
    float alpha = 1.0f;
    Vector2 uvOffset(0.0f, 0.0f);
    Vector2 uvScale (1.0f, 1.0f);
    if (it.payloadIndex != RenderItem::kInvalidPayload)
    {
        const SpritePayload& sp = GetSpritePayload(it.payloadIndex);
        color    = sp.color;
        alpha    = sp.alpha;
        uvOffset = sp.uvOffset;
        uvScale  = sp.uvScale;
    }

    VKSpritePC pc{};
    StoreMat4(pc.world, it.world);
    pc.colorAlpha[0] = color.x;
    pc.colorAlpha[1] = color.y;
    pc.colorAlpha[2] = color.z;
    pc.colorAlpha[3] = alpha;
    pc.uvRect[0] = uvOffset.x;
    pc.uvRect[1] = uvOffset.y;
    pc.uvRect[2] = uvScale.x;
    pc.uvRect[3] = uvScale.y;

    vkCmdPushConstants(cmd, pipe->GetPipelineLayout(), VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, 0,
                       sizeof(VKSpritePC), &pc);

    DrawGeometry(*this, cmd, it);
}

//==============================================================
// DrawItem_Mesh
//==============================================================
void VKRenderer::DrawItem_Mesh(VkCommandBuffer cmd, const RenderItem& it, VkDescriptorSet sceneSet,
                               VKResolvedPipeline pipeline)
{
    const auto [pipelineName, pipe] = pipeline;
    VkDescriptorSet shadowSet = GetShadowMapSetForCurrentFrame();
    if (shadowSet == VK_NULL_HANDLE)
    {
        return;
    }

    Material* mat = it.material.ptr;
    const Texture* diffuseTex = mat ? mat->GetDiffuseMap().get() : nullptr;

    VkDescriptorSet baseMapSet = GetOrCreateBaseMapSet(diffuseTex, pipelineName);
    if (baseMapSet == VK_NULL_HANDLE)
    {
        return;
    }

    VkDescriptorSet emptySet2 = GetOrCreateEmptySet(pipelineName, 2);
    if (emptySet2 == VK_NULL_HANDLE)
    {
        return;
    }

    VkDescriptorSet sets[4] = {sceneSet, baseMapSet, emptySet2, shadowSet};
    pipe->Bind(cmd);
    vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, pipe->GetPipelineLayout(), 0, 4, sets, 0, nullptr);

    Vector3 baseColor(1, 1, 1);
    float specPower = 64.0f, alpha = 1.0f;
    float toon = 0.0f, overrideEnabled = 0.0f;
    float groundParam = 0.0f;
    Vector3 overrideColor(0, 0, 0);

    if (it.payloadIndex != RenderItem::kInvalidPayload)
    {
        const MeshPayload& mp = GetMeshPayload(it.payloadIndex);
        toon = mp.toon ? 1.0f : 0.0f;
        overrideEnabled = mp.overrideColor ? 1.0f : 0.0f;
        groundParam = mp.GroundShaderParam();
        overrideColor = mp.overrideColorValue;
    }

    float useTex = 0.0f;
    if (mat)
    {
        baseColor = mat->GetDiffuseColor();
        specPower = mat->GetSpecPower();
        if (mat->WantsUseTexture() && diffuseTex)
        {
            useTex = 1.0f;
        }
    }

    VKMeshPC pc{};
    StoreMat4(pc.world, it.world);
    pc.baseColor_useTex[0] = baseColor.x;
    pc.baseColor_useTex[1] = baseColor.y;
    pc.baseColor_useTex[2] = baseColor.z;
    pc.baseColor_useTex[3] = useTex;
    pc.misc[0] = specPower;
    pc.misc[1] = toon;
    pc.misc[2] = overrideEnabled;
    pc.misc[3] = alpha;
    pc.overrideColor[0] = overrideColor.x;
    pc.overrideColor[1] = overrideColor.y;
    pc.overrideColor[2] = overrideColor.z;
    pc.overrideColor[3] = groundParam; // 未使用の w に地面のタイル幅を格納

    vkCmdPushConstants(cmd, pipe->GetPipelineLayout(), VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, 0,
                       sizeof(VKMeshPC), &pc);

    DrawGeometry(*this, cmd, it);
}

//==============================================================
// DrawItem_Skinned
//==============================================================
void VKRenderer::DrawItem_Skinned(VkCommandBuffer cmd, const RenderItem& it, VkDescriptorSet sceneSet,
                                  VKResolvedPipeline pipeline)
{
    const auto [pipelineName, pipe] = pipeline;
    VkDescriptorSet shadowSet = GetShadowMapSetForCurrentFrame();
    if (shadowSet == VK_NULL_HANDLE)
    {
        return;
    }

    VkDescriptorSet skinnedSet = AcquireSkinnedSet(it.matrixPalette, (uint32_t)it.paletteCount, pipelineName);
    if (skinnedSet == VK_NULL_HANDLE)
    {
        return;
    }

    Material* mat = it.material.ptr;
    const Texture* diffuseTex = mat ? mat->GetDiffuseMap().get() : nullptr;

    Vector3 baseColor(1, 1, 1);
    float specPower = 64.0f, alpha = 1.0f;
    float toon = 0.0f, overrideEnabled = 0.0f;
    Vector3 overrideColor(0, 0, 0);

    if (it.payloadIndex != RenderItem::kInvalidPayload)
    {
        const SkinnedMeshPayload& sp = GetSkinnedMeshPayload(it.payloadIndex);
        toon = sp.toon ? 1.0f : 0.0f;
        overrideEnabled = sp.overrideColor ? 1.0f : 0.0f;
        overrideColor = sp.overrideColorValue;
        alpha = sp.opacity;
    }

    float useTex = 0.0f;
    if (mat)
    {
        baseColor = mat->GetDiffuseColor();
        specPower = mat->GetSpecPower();
        if (mat->WantsUseTexture() && diffuseTex)
        {
            useTex = 1.0f;
        }
    }

    if (overrideEnabled > 0.5f)
    {
        useTex = 0.0f;
        baseColor = overrideColor;
        diffuseTex = nullptr;
    }

    VkDescriptorSet baseMapSet = GetOrCreateBaseMapSet(diffuseTex, pipelineName);
    if (baseMapSet == VK_NULL_HANDLE)
    {
        return;
    }

    VkDescriptorSet sets[4] = {sceneSet, baseMapSet, skinnedSet, shadowSet};
    pipe->Bind(cmd);
    vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, pipe->GetPipelineLayout(), 0, 4, sets, 0, nullptr);

    VKMeshPC pc{};
    StoreMat4(pc.world, it.world);
    pc.baseColor_useTex[0] = baseColor.x;
    pc.baseColor_useTex[1] = baseColor.y;
    pc.baseColor_useTex[2] = baseColor.z;
    pc.baseColor_useTex[3] = useTex;
    pc.misc[0] = specPower;
    pc.misc[1] = toon;
    pc.misc[2] = overrideEnabled;
    pc.misc[3] = alpha;
    pc.overrideColor[0] = overrideColor.x;
    pc.overrideColor[1] = overrideColor.y;
    pc.overrideColor[2] = overrideColor.z;
    pc.overrideColor[3] = 0.0f;

    vkCmdPushConstants(cmd, pipe->GetPipelineLayout(), VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, 0,
                       sizeof(VKMeshPC), &pc);

    DrawGeometry(*this, cmd, it);
}

//==============================================================
// DrawItem_UnlitQuad
//==============================================================
void VKRenderer::DrawItem_UnlitQuad(VkCommandBuffer cmd, const RenderItem& it, VkDescriptorSet sceneSet,
                                    VKResolvedPipeline pipeline)
{
    const auto [pipelineName, pipe] = pipeline;
    VkDescriptorSet baseMapSet = GetOrCreateBaseMapSet(it.texture.ptr, pipelineName);
    if (baseMapSet == VK_NULL_HANDLE)
    {
        return;
    }

    VkDescriptorSet sets[2] = {sceneSet, baseMapSet};
    pipe->Bind(cmd);
    vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, pipe->GetPipelineLayout(), 0, 2, sets, 0, nullptr);

    const UnlitQuadPayload payload = it.payloadIndex == RenderItem::kInvalidPayload
        ? UnlitQuadPayload{} : GetUnlitQuadPayload(it.payloadIndex);
    VKUnlitQuadPC pc{};
    StoreMat4(pc.world, it.world);
    pc.tintAlpha[0] = payload.tint.x;
    pc.tintAlpha[1] = payload.tint.y;
    pc.tintAlpha[2] = payload.tint.z;
    pc.tintAlpha[3] = payload.alpha;
    pc.alphaMask = payload.alphaMask;
    pc.fogMode = payload.useFog ? (it.blend == BlendMode::Additive ? 2 : 1) : 0;

    vkCmdPushConstants(cmd, pipe->GetPipelineLayout(), VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, 0,
                       sizeof(VKUnlitQuadPC), &pc);

    DrawGeometry(*this, cmd, it);
}

//==============================================================
// DrawItem_SkyDome
//==============================================================
void VKRenderer::DrawItem_SkyDome(VkCommandBuffer cmd, const RenderItem& it, VkDescriptorSet sceneSet,
                                  VKResolvedPipeline pipeline)
{
    const auto [pipelineName, pipe] = pipeline;
    VkDescriptorSet skySet = mSkyUniform.GetSet(mFrameIndex);
    if (skySet == VK_NULL_HANDLE)
    {
        return;
    }

    SkyDomePayload sky{};
    if (it.payloadIndex != RenderItem::kInvalidPayload)
    {
        sky = GetSkyDomePayload(it.payloadIndex);
    }

    UpdateSkyUBO(sky);

    pipe->Bind(cmd);
    VkDescriptorSet sets[2] = {sceneSet, skySet};
    vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, pipe->GetPipelineLayout(), 0, 2, sets, 0, nullptr);

    VKSkyPC pc{};
    StoreMat4(pc.world, it.world);
    vkCmdPushConstants(cmd, pipe->GetPipelineLayout(), VK_SHADER_STAGE_VERTEX_BIT, 0, sizeof(VKSkyPC), &pc);

    DrawGeometry(*this, cmd, it);
}

//==============================================================
// DrawItem_Overlay
//==============================================================
void VKRenderer::DrawItem_Overlay(VkCommandBuffer cmd, const RenderItem& it, VKResolvedPipeline pipeline)
{
    const auto [pipelineName, pipe] = pipeline;
    VkDescriptorSet overlaySet = mOverlayUniform.GetSet(mFrameIndex);
    if (overlaySet == VK_NULL_HANDLE)
    {
        return;
    }

    OverlayPayload op{};
    if (it.payloadIndex != RenderItem::kInvalidPayload)
    {
        op = GetOverlayPayload(it.payloadIndex);
    }

    UpdateOverlayUBO(op);

    pipe->Bind(cmd);
    // set=1 のみ使用する設計
    vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, pipe->GetPipelineLayout(), 1, 1, &overlaySet, 0,
                            nullptr);

    DrawGeometry(*this, cmd, it);
}

//==============================================================
// DrawItem_Debug
//==============================================================
void VKRenderer::DrawItem_Debug(VkCommandBuffer cmd, const RenderItem& it, VkDescriptorSet sceneSet,
                                VKResolvedPipeline pipeline)
{
    const auto [pipelineName, pipe] = pipeline;
    pipe->Bind(cmd);
    vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, pipe->GetPipelineLayout(), 0, 1, &sceneSet, 0,
                            nullptr);

    Vector3 color(1, 1, 1);
    float alpha = 1.0f, useLight = 0.0f;
    if (it.payloadIndex != RenderItem::kInvalidPayload)
    {
        const DebugPayload& dp = GetDebugPayload(it.payloadIndex);
        color = dp.color;
        alpha = dp.alpha;
    }

    VKDebugPC pc{};
    StoreMat4(pc.world, it.world);
    pc.color[0] = color.x;
    pc.color[1] = color.y;
    pc.color[2] = color.z;
    pc.color[3] = alpha;
    pc.params[0] = useLight;

    vkCmdPushConstants(cmd, pipe->GetPipelineLayout(), VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, 0,
                       sizeof(VKDebugPC), &pc);

    DrawGeometry(*this, cmd, it);
}

//==============================================================
// DrawItem_Surface
//==============================================================
void VKRenderer::DrawItem_Surface(VkCommandBuffer cmd, const RenderItem& it, VkDescriptorSet sceneSet,
                                  VKResolvedPipeline pipeline)
{
    const auto [pipelineName, pipe] = pipeline;
    VkDescriptorSet baseMapSet = GetOrCreateBaseMapSet(it.texture.ptr, pipelineName);
    if (baseMapSet == VK_NULL_HANDLE)
    {
        return;
    }

    VkDescriptorSet sets[2] = {sceneSet, baseMapSet};
    pipe->Bind(cmd);
    vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, pipe->GetPipelineLayout(), 0, 2, sets, 0, nullptr);

    SurfacePayload sp{};
    if (it.payloadIndex != RenderItem::kInvalidPayload)
    {
        sp = GetSurfacePayload(it.payloadIndex);
    }

    VKSurfacePC pc{};
    StoreMat4(pc.world, it.world);
    pc.tintOpacity[0] = sp.tint.x;
    pc.tintOpacity[1] = sp.tint.y;
    pc.tintOpacity[2] = sp.tint.z;
    pc.tintOpacity[3] = sp.opacity;
    pc.params0[0] = sp.flipX ? 1.0f : 0.0f;
    pc.params0[1] = sp.flipY ? 1.0f : 0.0f;
    pc.params0[2] = static_cast<float>(sp.mode);
    pc.params0[3] = sp.scanlineStrength;
    pc.params1[0] = sp.time;
    pc.params1[1] = 0.02f;
    pc.params1[2] = 0.35f;
    pc.params1[3] = 2.0f;
    pc.params2[0] = 1.0f;
    pc.params2[1] = 0.0f;
    pc.params2[2] = 0.0f;

    vkCmdPushConstants(cmd, pipe->GetPipelineLayout(), VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, 0,
                       sizeof(VKSurfacePC), &pc);

    DrawGeometry(*this, cmd, it);
}

//==============================================================
// DrawItem_Particle
//==============================================================
void VKRenderer::DrawItem_Particle(VkCommandBuffer cmd, const RenderItem& it, VkDescriptorSet sceneSet,
                                   VKResolvedPipeline pipeline)
{
    const auto [pipelineName, pipe] = pipeline;
    if (sceneSet == VK_NULL_HANDLE)
    {
        return;
    }
    if (it.payloadIndex == RenderItem::kInvalidPayload)
    {
        return;
    }
    if (it.gpuInstanceVB == 0)
    {
        return;
    }

    VkDescriptorSet baseMapSet = GetOrCreateBaseMapSet(it.texture.ptr, pipelineName);
    if (baseMapSet == VK_NULL_HANDLE)
    {
        return;
    }

    // Particle だけは generic bind を使わず、binding0/1 を両方 bind する
    const VertexArray* va = it.geometry.ptr;
    if (!va)
    {
        return;
    }

    auto* backend = (VKVertexArrayBackend*)va->GetBackend();
    if (!backend)
    {
        return;
    }

    VkBuffer quadVB = (VkBuffer)backend->GetVKVertexBuffer();
    VkBuffer quadIB = (VkBuffer)backend->GetVKIndexBuffer();
    if (quadVB == VK_NULL_HANDLE || quadIB == VK_NULL_HANDLE)
    {
        return;
    }

    const ParticlePayload& pp = GetParticlePayload(it.payloadIndex);

    VkDescriptorSet sets[2] = {sceneSet, baseMapSet};
    pipe->Bind(cmd);
    vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, pipe->GetPipelineLayout(), 0, 2, sets, 0, nullptr);

    struct VKParticlePC
    {
        float cameraRight[4];
        float cameraUp[4];
        float params[4]; // x=size, y=lifeMax
    };

    VKParticlePC pc{};
    pc.cameraRight[0] = pp.cameraRight.x;
    pc.cameraRight[1] = pp.cameraRight.y;
    pc.cameraRight[2] = pp.cameraRight.z;
    pc.cameraRight[3] = pp.tint.x;
    pc.cameraUp[0] = pp.cameraUp.x;
    pc.cameraUp[1] = pp.cameraUp.y;
    pc.cameraUp[2] = pp.cameraUp.z;
    pc.cameraUp[3] = pp.tint.y;
    pc.params[0] = pp.particleSize;
    pc.params[1] = pp.particleLifeMax;
    pc.params[2] = pp.tint.z;
    pc.params[3] = pp.opacity;

    vkCmdPushConstants(cmd, pipe->GetPipelineLayout(), VK_SHADER_STAGE_VERTEX_BIT, 0, sizeof(VKParticlePC), &pc);

    VkBuffer instanceVB = reinterpret_cast<VkBuffer>(it.gpuInstanceVB);
    VkBuffer bufs[2] = {quadVB, instanceVB};
    VkDeviceSize offs[2] = {0, 0};

    vkCmdBindVertexBuffers(cmd, 0, 2, bufs, offs);
    vkCmdBindIndexBuffer(cmd, quadIB, 0, (VkIndexType)backend->GetVKIndexType());

    vkCmdDrawIndexed(cmd, it.indexCount, static_cast<uint32_t>(it.instanceCount), 0, 0, 0);
    AddDrawCall();
}

PipelineHandle VKRenderer::GetPipelineHandle(const std::string& name)
{
    PipelineHandle h{};
    h.ptrVKPipeline = mPipelines.Get(name.c_str());
    return h;
}

uint64_t VKRenderer::GetPipelineSortKey(const PipelineHandle& h) const
{
    return reinterpret_cast<uint64_t>(h.ptrVKPipeline);
}

//------------------------------------------------------------------------------
// UI bucket draw
//------------------------------------------------------------------------------
void VKRenderer::DrawBucket_UI(const std::vector<uint32_t>& bucket)
{
    mFrameQueue.ForEachInBucket(bucket, [&](const RenderItem& it) {
        if (!render::IsUI(it))
        {
            return;
        }
        SDL_assert(it.dispatch && "RenderItem.dispatch must be set");
        DrawItem(it, RenderPass::UI, -1);
    });
}

//------------------------------------------------------------------------------
// Sky bucket draw
//------------------------------------------------------------------------------
void VKRenderer::DrawBucket_Sky(const std::vector<uint32_t>& bucket)
{
    mFrameQueue.ForEachInBucket(bucket, [&](const RenderItem& it) {
        if (it.type != RenderItemType::SkyDome)
        {
            return;
        }
        DrawItem(it, RenderPass::World, -1);
    });
}

//------------------------------------------------------------------------------
// OverlayScreen bucket draw
//------------------------------------------------------------------------------
void VKRenderer::DrawBucket_OverlayScreen(const std::vector<uint32_t>& bucket)
{
    mFrameQueue.ForEachInBucket(bucket, [&](const RenderItem& it) {
        if (it.type != RenderItemType::Overlay)
        {
            return;
        }
        DrawItem(it, RenderPass::World, -1);
    });
}

VkDescriptorSet VKRenderer::GetOrCreateEmptySet(const char* pipelineName, uint32_t setIndex)
{
    if (!pipelineName)
    {
        return VK_NULL_HANDLE;
    }
    if (mDevice == VK_NULL_HANDLE)
    {
        return VK_NULL_HANDLE;
    }
    if (mDescPool == VK_NULL_HANDLE)
    {
        return VK_NULL_HANDLE;
    }

    VKPipeline* pipe = mPipelines.Get(pipelineName);
    if (!pipe || !pipe->IsValid())
    {
        return VK_NULL_HANDLE;
    }

    VkDescriptorSetLayout layout = pipe->GetSetLayout(setIndex);
    if (layout == VK_NULL_HANDLE)
    {
        return VK_NULL_HANDLE;
    }

    EmptySetKey key{};
    key.setIndex = setIndex;
    key.pipelineName = pipelineName;

    auto it = mEmptySetCache.find(key);
    if (it != mEmptySetCache.end())
    {
        return it->second;
    }

    VkDescriptorSetAllocateInfo ai{};
    ai.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO;
    ai.descriptorPool = mDescPool;
    ai.descriptorSetCount = 1;
    ai.pSetLayouts = &layout;

    VkDescriptorSet out = VK_NULL_HANDLE;
    VkResult vr = vkAllocateDescriptorSets(mDevice, &ai, &out);
    if (vr != VK_SUCCESS || out == VK_NULL_HANDLE)
    {
        toy::LogError("[VKRenderer] GetOrCreateEmptySet: vkAllocateDescriptorSets failed: %d pipe=%s set=%u",
                      static_cast<int>(vr), pipelineName, setIndex);
        return VK_NULL_HANDLE;
    }

    mEmptySetCache.emplace(std::move(key), out);
    return out;
}

void VKRenderer::ClearEmptySetCache()
{
    if (mDevice && mDescPool && !mEmptySetCache.empty())
    {
        std::vector<VkDescriptorSet> sets;
        sets.reserve(mEmptySetCache.size());
        for (auto& kv : mEmptySetCache)
        {
            if (kv.second != VK_NULL_HANDLE)
            {
                sets.push_back(kv.second);
            }
        }
        if (!sets.empty())
        {
            vkFreeDescriptorSets(mDevice, mDescPool, static_cast<uint32_t>(sets.size()), sets.data());
        }
    }
    mEmptySetCache.clear();
}

} // namespace toy
