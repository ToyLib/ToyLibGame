//======================================================================
// Render/VK/VKRenderer_Frame.cpp
//  GPU の完了待ち、画像の取得、コマンドの送信、画面への提示を管理する。
//  スワップチェーンの再作成時には、深度画像や描画パイプラインなどの依存リソースも更新する。
//======================================================================
#include "Utils/Log.h"
#include "Render/VK/VKRenderer.h"

#include "Engine/Core/Application.h"
#include "Render/RenderBackendState.h"
#include "Render/VK/Pipeline/VKPipelinePresets.h"
#include "Render/VK/VKSceneRenderTarget.h"
#include "Render/VK/VKUtil.h"

#include <SDL3/SDL.h>
#include <SDL3/SDL_vulkan.h>
#include <vulkan/vulkan.h>

#include <algorithm>
#include <set>
#include <stdexcept>
#include <vector>

namespace toy
{

//--------------------------------------------------------------
// ctor/dtor
//--------------------------------------------------------------
bool VKRenderer::BeginFrame()
{
    // mSwapchainが空でもここでは抜けない。再作成に失敗した直後は空になるので、
    //   抜けてしまうと二度と作り直せなくなる。
    if (mContext.Device() == VK_NULL_HANDLE || mFrame.Count() == 0)
    {
        return false;
    }

    // EndFrame()のvkQueueSubmit等が一度失敗すると、そのフレームのfenceは
    //   リセットされたままGPUからsignalされることが無くなる。以前はここで
    //   毎フレームUINT64_MAXのvkWaitForFencesに入り、エラーも出さずに
    //   アプリごとフリーズしていた。mDeviceLostが立ったら即座に諦める。
    if (mDeviceLost || mFrame.Recording())
    {
        return false;
    }

    //---------------------------------------------------------
    // swapchain recreate
    //  macOSではウィンドウを縮めると、SDLのリサイズイベントを処理する前に
    //    CAMetalLayerのdrawableが先に小さくなることがある。古いサイズの
    //    renderArea/depthのまま描くとMetalがassertで落ちるので、
    //    イベントに頼らず毎フレームsurfaceの実サイズと突き合わせる。
    //---------------------------------------------------------
    VkSurfaceCapabilitiesKHR caps{};
    if (vkGetPhysicalDeviceSurfaceCapabilitiesKHR(mContext.PhysicalDevice(), mContext.Surface(), &caps) == VK_SUCCESS)
    {
        const VkExtent2D cur = caps.currentExtent;

        // 最小化などでサイズ0の間は作り直せないので、何も壊さずにスキップする
        if (cur.width == 0 || cur.height == 0)
        {
            return false;
        }

        if (cur.width != UINT32_MAX &&
            (cur.width != mScreen.Extent().width || cur.height != mScreen.Extent().height))
        {
            mNeedRecreateSwapchain = true;
        }
    }

    if (mScreen.Handle() == VK_NULL_HANDLE)
    {
        mNeedRecreateSwapchain = true;
    }

    if (mNeedRecreateSwapchain)
    {
        if (!RecreateSwapchain())
        {
            return false;
        }
        mNeedRecreateSwapchain = false;
    }

    // SceneRT check
    //---------------------------------------------------------
    mRenderToSceneRTThisFrame = (mPost.stage0.type != PostEffectType::None ||
                                  mPost.stage1.type != PostEffectType::None);

    if (mRenderToSceneRTThisFrame)
    {
        if (!mSceneRT)
        {
            mSceneRT = CreateRenderTarget();
        }

        if (!mSceneRT)
        {
            toy::LogError("[VKRenderer] SceneRT create failed");
            return false;
        }

        if (mSceneRT->GetWidth() != (int)mScreenWidth || mSceneRT->GetHeight() != (int)mScreenHeight)
        {
            if (!mSceneRT->Create((int)mScreenWidth, (int)mScreenHeight))
            {
                toy::LogError("[VKRenderer] SceneRT resize failed");
                return false;
            }
        }
    }

    //---------------------------------------------------------
    const auto result = mFrame.Begin(mFrameWaitTimeMs);
    if (result != VKFrameContext::Result::Success)
    {
        mNeedRecreateSwapchain = result == VKFrameContext::Result::Recreate;
        mDeviceLost = result == VKFrameContext::Result::Fatal;
        return false;
    }

    if (mSkinnedSlotCursor.size() != mFrame.Count())
    {
        mSkinnedSlotCursor.resize(mFrame.Count(), 0);
    }

    mSkinnedSlotCursor[mFrame.Index()] = 0;
    BeginGeometryFrame(mFrame.Index());

    mCaptureSlotCursor = 0;
    mActiveCaptureSlot = -1;

    mActiveColorImage = VK_NULL_HANDLE;

    //---------------------------------------------------------
    // update world UBO
    //---------------------------------------------------------
    UpdateSceneUBO_World();
    // 背景と前景 UI が同じ画面座標の投影を使う。
    UpdateSceneUBO_UI(Matrix4::CreateSimpleViewProj(mScreenWidth, mScreenHeight));

    //---------------------------------------------------------
    // Compute updates before rendering
    mComputeQueue.RecordAll(mFrame.Commands());

    //---------------------------------------------------------
    // compute -> graphics barrier
    //---------------------------------------------------------
    toy::vkutil::CmdMemoryBarrier(mFrame.Commands(),
        VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT, VK_ACCESS_2_SHADER_WRITE_BIT,
        VK_PIPELINE_STAGE_2_VERTEX_ATTRIBUTE_INPUT_BIT | VK_PIPELINE_STAGE_2_VERTEX_SHADER_BIT |
            VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT,
        VK_ACCESS_2_SHADER_READ_BIT | VK_ACCESS_2_VERTEX_ATTRIBUTE_READ_BIT);

    return true;
}

void VKRenderer::EndFrame()
{
    if (!mFrame.Recording()) return;
    EndColorRenderingIfNeeded();
    const auto result = mFrame.End(mFrameWaitTimeMs);
    if (result == VKFrameContext::Result::Recreate) mNeedRecreateSwapchain = true;
    if (result == VKFrameContext::Result::Fatal) mDeviceLost = true;
}

bool VKRenderer::CreateScreen()
{
    if (!mScreen.Create(mWindow, mVSync)) return false;
    const auto extent = mScreen.Extent();
    mScreenWidth = static_cast<float>(extent.width);
    mScreenHeight = static_cast<float>(extent.height);
    return true;
}

bool VKRenderer::RecreateSwapchain()
{
    if (mContext.Device() == VK_NULL_HANDLE)
    {
        return false;
    }

    if (!mContext.WaitIdle())
    {
        mDeviceLost = true;
        return false;
    }

    mScreen.Destroy();
    if (!CreateScreen()) return false;
    if (!BuildDefaultPipelines())
    {
        mScreen.Destroy();
        return false;
    }

    DestroyShadowResources();
    if (!CreateShadowResources() || !BuildShadowPipelinesOnly())
    {
        DestroyShadowResources();
        mScreen.Destroy();
        return false;
    }

    ++mSwapchainGeneration;
    return true;
}

VKRenderer::OverlayDevice VKRenderer::GetOverlayDevice() const
{
    if (!mScreen.Handle() || mDeviceLost) return {};
    return {mContext.Instance(), mContext.PhysicalDevice(), mContext.Device(), mContext.GraphicsFamily(), mContext.GraphicsQueue(),
            mScreen.ImageCount(), mFrame.Count(),
            mScreen.ColorFormat(), mScreen.DepthFormat(), mSwapchainGeneration};
}

VKRenderer::OverlayFrame VKRenderer::GetOverlayFrame() const
{
    if (!mScreen.Handle() || !mActiveColorImage || mRenderToSceneRTThisFrame || mIsDrawingCapture || mDeviceLost) return {};
    return {GetCurrentCommandBuffer(), mScreen.ColorFormat(), mScreen.DepthFormat(), mSwapchainGeneration};
}

//--------------------------------------------------------------
// One-time command helpers
//--------------------------------------------------------------
VkCommandBuffer VKRenderer::BeginOneTimeCommands()
{
    return vkutil::BeginOneTime(mContext.Device(), mFrame.Pool());
}

void VKRenderer::SampleCounter(VkCommandBuffer cmd, VkBuffer source, VkDeviceSize offset,
                               std::weak_ptr<uint32_t> result)
{
    mFrame.SampleCounter(cmd, source, offset, result);
}

void VKRenderer::FinishComputeForReadback()
{
    auto cmd = BeginOneTimeCommands();
    if (!cmd) throw std::runtime_error("Cannot record compute snapshot");
    mComputeQueue.RecordAll(cmd);
    toy::vkutil::CmdMemoryBarrier(cmd,
        VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT, VK_ACCESS_2_SHADER_WRITE_BIT,
        VK_PIPELINE_STAGE_2_HOST_BIT, VK_ACCESS_2_HOST_READ_BIT);
    if (!EndOneTimeCommands(cmd))
        throw std::runtime_error("Compute snapshot did not complete");
}

bool VKRenderer::EndOneTimeCommands(VkCommandBuffer cmd)
{
    const auto result = vkutil::FinishOneTime(mContext.Device(), mFrame.Pool(), mContext.GraphicsQueue(), cmd);
    if (result != VK_SUCCESS)
    {
        toy::LogError("[VKRenderer] One-time command failed: %d", static_cast<int>(result));
        mDeviceLost = true;
    }
    return result == VK_SUCCESS;
}

} // namespace toy
