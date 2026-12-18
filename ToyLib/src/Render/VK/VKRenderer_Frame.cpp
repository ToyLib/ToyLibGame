//======================================================================
// Render/VK/VKRenderer_Frame.cpp
//  GPU の完了待ち、画像の取得、コマンドの送信、画面への提示を管理する。
//  スワップチェーンの再作成時には、深度画像や描画パイプラインなどの依存リソースも更新する。
//======================================================================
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
#include <iostream>
#include <set>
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
    if (mDevice == VK_NULL_HANDLE || mFrames.empty())
    {
        return false;
    }

    // EndFrame()のvkQueueSubmit等が一度失敗すると、そのフレームのfenceは
    //   リセットされたままGPUからsignalされることが無くなる。以前はここで
    //   毎フレームUINT64_MAXのvkWaitForFencesに入り、エラーも出さずに
    //   アプリごとフリーズしていた。mDeviceLostが立ったら即座に諦める。
    if (mDeviceLost)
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
    if (vkGetPhysicalDeviceSurfaceCapabilitiesKHR(mPhysicalDevice, mSurface, &caps) == VK_SUCCESS)
    {
        const VkExtent2D cur = caps.currentExtent;

        // 最小化などでサイズ0の間は作り直せないので、何も壊さずにスキップする
        if (cur.width == 0 || cur.height == 0)
        {
            return false;
        }

        if (cur.width != UINT32_MAX &&
            (cur.width != mSwapchainExtent.width || cur.height != mSwapchainExtent.height))
        {
            mNeedRecreateSwapchain = true;
        }
    }

    if (mSwapchain == VK_NULL_HANDLE)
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

    FrameSync& frame = mFrames[mFrameIndex];

    //---------------------------------------------------------
    // wait previous frame
    //  UINT64_MAX(無限待ち)ではなく有限タイムアウトにし、fenceが
    //    二度とsignalされない状態になっても即座に検知できるようにする。
    //
    //  この区間(fence待ち〜image acquire完了)はVsync待ちを含むため、
    //    Application側のRenderTimeMs計測から除外できるよう、
    //    かかった時間をmFrameWaitTimeMsに記録しておく。
    //---------------------------------------------------------
    Uint64 waitBegin = SDL_GetPerformanceCounter();

    constexpr uint64_t kFenceTimeoutNs = 5'000'000'000ULL; // 5秒
    VkResult wr = vkWaitForFences(mDevice, 1, &frame.inFlight, VK_TRUE, kFenceTimeoutNs);

    if (wr != VK_SUCCESS)
    {
        std::cerr << "[VKRenderer] vkWaitForFences failed/timeout: " << wr
                   << " -- treating device as lost, halting VK rendering.\n";
        mDeviceLost = true;
        return false;
    }

    frame.geometry.clear();
    // このframeIndexのGPU使用完了が保証されたので、その時点までに
    // 積まれていたテクスチャの遅延破棄をここで1世代分進める。
    FlushRetiredTextures(/*force=*/false);
    mBaseMapCache.AdvanceFrame();
    FlushRetiredParticleGpu(/*force=*/false);

    //---------------------------------------------------------
    // acquire swapchain image
    //---------------------------------------------------------
    VkResult ar = vkAcquireNextImageKHR(mDevice, mSwapchain,
                                        1000000000, // 1秒 timeout
                                        frame.imageAvailable, VK_NULL_HANDLE, &mImageIndex);

    if (ar == VK_ERROR_OUT_OF_DATE_KHR)
    {
        mNeedRecreateSwapchain = true;
        return false;
    }

    if (ar != VK_SUCCESS && ar != VK_SUBOPTIMAL_KHR)
    {
        std::cerr << "[VKRenderer] vkAcquireNextImageKHR failed: " << ar << "\n";
        return false;
    }

    //---------------------------------------------------------
    // image in flight check
    //---------------------------------------------------------
    if (mImageIndex < mImagesInFlight.size() && mImagesInFlight[mImageIndex] != VK_NULL_HANDLE)
    {
        VkResult iwr = vkWaitForFences(mDevice, 1, &mImagesInFlight[mImageIndex], VK_TRUE, kFenceTimeoutNs);

        if (iwr != VK_SUCCESS)
        {
            std::cerr << "[VKRenderer] image fence wait failed/timeout: " << iwr
                       << " -- treating device as lost, halting VK rendering.\n";
            mDeviceLost = true;
            return false;
        }
    }

    if (mImageIndex < mImagesInFlight.size())
    {
        mImagesInFlight[mImageIndex] = frame.inFlight;
    }

    Uint64 waitEnd = SDL_GetPerformanceCounter();
    mFrameWaitTimeMs = static_cast<float>((waitEnd - waitBegin) * 1000.0
                        / static_cast<double>(SDL_GetPerformanceFrequency()));

    //---------------------------------------------------------
    // reset command buffer
    //---------------------------------------------------------
    VkResult cr = vkResetCommandBuffer(frame.cmd, 0);
    if (cr != VK_SUCCESS)
    {
        std::cerr << "[VKRenderer] vkResetCommandBuffer failed\n";
        return false;
    }

    //---------------------------------------------------------
    // begin command buffer
    //---------------------------------------------------------
    VkCommandBufferBeginInfo bi{};
    bi.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
    bi.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;

    VkResult br = vkBeginCommandBuffer(frame.cmd, &bi);
    if (br != VK_SUCCESS)
    {
        std::cerr << "[VKRenderer] vkBeginCommandBuffer failed\n";
        return false;
    }

    //---------------------------------------------------------
    // per-frame state reset
    //---------------------------------------------------------
    if (mSkinnedSlotCursor.size() != mFrames.size())
    {
        mSkinnedSlotCursor.resize(mFrames.size(), 0);
    }

    mSkinnedSlotCursor[mFrameIndex] = 0;
    BeginPolylineFrame(mFrameIndex);

    mCaptureSlotCursor = 0;
    mActiveCaptureSlot = -1;

    // mBaseMapCache はフレーム間で再利用する（毎フレームの clear は不要）
    // テクスチャ破棄時は mBaseMapCache.RemoveTexture() で個別に解放すること

    mIsInRenderPass = false;

    //---------------------------------------------------------
    // update world UBO
    //---------------------------------------------------------
    UpdateSceneUBO_World();
    // 背景と前景 UI が同じ画面座標の投影を使う。
    UpdateSceneUBO_UI(Matrix4::CreateSimpleViewProj(mScreenWidth, mScreenHeight));

    //---------------------------------------------------------
    // compute particle update
    //---------------------------------------------------------
    RecordQueuedParticleComputes(frame.cmd);

    //---------------------------------------------------------
    // compute -> graphics barrier
    //---------------------------------------------------------
    VkMemoryBarrier mb{};
    mb.sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER;
    mb.srcAccessMask = VK_ACCESS_SHADER_WRITE_BIT;
    mb.dstAccessMask = VK_ACCESS_SHADER_READ_BIT | VK_ACCESS_VERTEX_ATTRIBUTE_READ_BIT;

    // dstAccessMaskにVERTEX_ATTRIBUTE_READ_BITを含めているので、
    //   dstStageMaskにもVERTEX_INPUT_BITが必要
    //   (VUID-vkCmdPipelineBarrier-dstAccessMask-02816、Validation Layerで検出)。
    vkCmdPipelineBarrier(frame.cmd, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,
                         VK_PIPELINE_STAGE_VERTEX_INPUT_BIT | VK_PIPELINE_STAGE_VERTEX_SHADER_BIT |
                             VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT,
                         0, 1, &mb, 0, nullptr, 0, nullptr);

    //---------------------------------------------------------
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
            std::cerr << "[VKRenderer] SceneRT create failed\n";
            return false;
        }

        if (mSceneRT->GetWidth() != (int)mScreenWidth || mSceneRT->GetHeight() != (int)mScreenHeight)
        {
            if (!mSceneRT->Create((int)mScreenWidth, (int)mScreenHeight))
            {
                std::cerr << "[VKRenderer] SceneRT resize failed\n";
                return false;
            }
        }
    }

    return true;
}

void VKRenderer::EndFrame()
{
    if (mDevice == VK_NULL_HANDLE || mSwapchain == VK_NULL_HANDLE || mFrames.empty())
    {
        return;
    }

    FrameSync& frame = mFrames[mFrameIndex];

    if (mImageIndex >= mRenderFinishedByImage.size())
    {
        std::cerr << "[VKRenderer] EndFrame: mImageIndex out of range for mRenderFinishedByImage\n";
        return;
    }
    VkSemaphore renderFinished = mRenderFinishedByImage[mImageIndex];

    //---------------------------------------------------------
    // ensure render pass closed
    //---------------------------------------------------------
    EndSwapchainRenderPassIfNeeded();

    //---------------------------------------------------------
    // end command buffer
    //---------------------------------------------------------
    VkResult er = vkEndCommandBuffer(frame.cmd);
    if (er != VK_SUCCESS)
    {
        std::cerr << "[VKRenderer] vkEndCommandBuffer failed\n";
        return;
    }

    //---------------------------------------------------------
    // submit
    //  signal側は「swapchain image単位」のセマフォを使う（frame単位だと
    //    presentがまだそのセマフォを使用中の状態で次のsubmitがsignalし直して
    //    しまう可能性があるため。frame数とimage数が異なる/acquireの順序が
    //    ラウンドロビンでない場合に発生し得る）。
    //---------------------------------------------------------
    VkPipelineStageFlags waitStage = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;

    VkSubmitInfo si{};
    si.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;

    si.waitSemaphoreCount = 1;
    si.pWaitSemaphores = &frame.imageAvailable;
    si.pWaitDstStageMask = &waitStage;

    si.commandBufferCount = 1;
    si.pCommandBuffers = &frame.cmd;

    si.signalSemaphoreCount = 1;
    si.pSignalSemaphores = &renderFinished;

    //---------------------------------------------------------
    // reset fence (直前にリセット: submit 直前が推奨パターン)
    //---------------------------------------------------------
    VkResult rr = vkResetFences(mDevice, 1, &frame.inFlight);
    if (rr != VK_SUCCESS)
    {
        std::cerr << "[VKRenderer] vkResetFences failed: " << rr << "\n";
        mDeviceLost = true;
        return;
    }

    VkResult sr = vkQueueSubmit(mQueueGraphics, 1, &si, frame.inFlight);

    if (sr != VK_SUCCESS)
    {
        // ここでfenceは既にreset済み(unsignaled)だが、submit失敗により
        //   GPUからsignalされることは無くなった。以前はここでmDeviceLostを
        //   立てていなかったため、次フレームのBeginFrame()がこのfenceを
        //   UINT64_MAXで待ち続け、エラーも出さずにアプリごとフリーズしていた。
        std::cerr << "[VKRenderer] vkQueueSubmit failed: " << sr
                   << " -- treating device as lost, halting VK rendering.\n";
        mDeviceLost = true;
        return;
    }

    //---------------------------------------------------------
    // present
    //---------------------------------------------------------
    VkPresentInfoKHR pi{};
    pi.sType = VK_STRUCTURE_TYPE_PRESENT_INFO_KHR;

    pi.waitSemaphoreCount = 1;
    pi.pWaitSemaphores = &renderFinished;

    pi.swapchainCount = 1;
    pi.pSwapchains = &mSwapchain;
    pi.pImageIndices = &mImageIndex;

    // MoltenVK(Vulkan on Metal)では画像取得(vkAcquireNextImageKHR)は
    //   ほぼ形式的で、実際のディスプレイ同期(Vsync待ち)はこの
    //   vkQueuePresentKHR呼び出し自体で発生する。BeginFrame()側の待ちと
    //   合算してmFrameWaitTimeMsに記録し、Application側でRenderTimeMsから
    //   除外できるようにする。
    Uint64 presentBegin = SDL_GetPerformanceCounter();

    VkResult pr = vkQueuePresentKHR(mQueuePresent, &pi);

    Uint64 presentEnd = SDL_GetPerformanceCounter();
    mFrameWaitTimeMs += static_cast<float>((presentEnd - presentBegin) * 1000.0
                        / static_cast<double>(SDL_GetPerformanceFrequency()));

    if (pr == VK_ERROR_OUT_OF_DATE_KHR || pr == VK_SUBOPTIMAL_KHR)
    {
        mNeedRecreateSwapchain = true;
    }
    else if (pr != VK_SUCCESS)
    {
        std::cerr << "[VKRenderer] vkQueuePresentKHR failed\n";
    }

    //---------------------------------------------------------
    // next frame
    //---------------------------------------------------------
    mFrameIndex = (mFrameIndex + 1) % static_cast<uint32_t>(mFrames.size());
}

//======================================================================
// Vulkan init steps
//======================================================================
bool VKRenderer::CreateCommandPoolAndBuffers()
{
    VkCommandPoolCreateInfo pci{};
    pci.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO;
    pci.queueFamilyIndex = mQueueFamilyGraphics;
    pci.flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT;

    VkResult vr = vkCreateCommandPool(mDevice, &pci, nullptr, &mCommandPool);
    if (vr != VK_SUCCESS)
    {
        std::cerr << "[VKRenderer] vkCreateCommandPool failed: " << vr << "\n";
        return false;
    }

    const uint32_t kFrames = 2;
    mFrames.resize(kFrames);

    std::vector<VkCommandBuffer> cmds(kFrames, VK_NULL_HANDLE);

    VkCommandBufferAllocateInfo ai{};
    ai.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;
    ai.commandPool = mCommandPool;
    ai.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
    ai.commandBufferCount = kFrames;

    vr = vkAllocateCommandBuffers(mDevice, &ai, cmds.data());
    if (vr != VK_SUCCESS)
    {
        std::cerr << "[VKRenderer] vkAllocateCommandBuffers failed: " << vr << "\n";
        return false;
    }

    for (uint32_t i = 0; i < kFrames; ++i)
    {
        mFrames[i].cmd = cmds[i];
    }

    return true;
}

bool VKRenderer::CreateSyncObjects()
{
    VkSemaphoreCreateInfo sci{};
    sci.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO;

    VkFenceCreateInfo fci{};
    fci.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO;
    fci.flags = VK_FENCE_CREATE_SIGNALED_BIT;

    for (auto& f : mFrames)
    {
        if (vkCreateSemaphore(mDevice, &sci, nullptr, &f.imageAvailable) != VK_SUCCESS ||
            vkCreateFence(mDevice, &fci, nullptr, &f.inFlight) != VK_SUCCESS)
        {
            std::cerr << "[VKRenderer] Create sync objects failed.\n";
            return false;
        }
    }

    return true;
}

//--------------------------------------------------------------
// RecreateSwapchain
//--------------------------------------------------------------
bool VKRenderer::RecreateSwapchain()
{
    if (mDevice == VK_NULL_HANDLE)
    {
        return false;
    }

    vkDeviceWaitIdle(mDevice);

    // swapchain dependent resources
    CleanupSwapchain();

    if (!CreateSwapchainAndViews())
    {
        return false;
    }

    // depth は swapchain に依存するので必ず作り直す
    if (!CreateDepthForSwapchain())
    {
        return false;
    }

    if (!CreateRenderPass())
    {
        return false;
    }

    if (!CreateFramebuffers())
    {
        return false;
    }

    // pipeline は renderpass/extent に依存
    if (!BuildDefaultPipelines())
    {
        return false;
    }

    // PostEffect の descriptor は pipeline layout に依存するので作り直す
    if (!CreatePostEffectDescriptorSets())
    {
        std::cerr << "[VKRenderer] RecreateSwapchain: CreatePostEffectDescriptorSets failed\n";
        return false;
    }

    // shadow resources は extent に依存
    DestroyShadowResources();
    if (!CreateShadowResources())
    {
        return false;
    }

    // ShadowMesh/ShadowSkinned は上の BuildDefaultPipelines() 時点の
    //   (これから破棄される) 古い mShadowRenderPass で作られてしまっているため、
    //   新しい render pass に対して作り直す。
    if (!BuildShadowPipelinesOnly())
    {
        return false;
    }

    ++mRenderPassGeneration;
    return true;
}

VKRenderer::OverlayDevice VKRenderer::GetOverlayDevice() const
{
    return {mInstance, mPhysicalDevice, mDevice, mQueueFamilyGraphics, mQueueGraphics,
            static_cast<uint32_t>(mSwapchainImages.size()), static_cast<uint32_t>(mFrames.size()),
            mRenderPass, mRenderPassGeneration};
}

VKRenderer::OverlayFrame VKRenderer::GetOverlayFrame() const
{
    if (!mIsInRenderPass || mRenderToSceneRTThisFrame || mIsDrawingCapture || mDeviceLost) return {};
    return {GetCurrentCommandBuffer(), mRenderPass, mRenderPassGeneration};
}

void VKRenderer::CleanupSwapchain()
{
    if (mDevice == VK_NULL_HANDLE)
    {
        return;
    }

    for (auto fb : mFramebuffers)
    {
        if (fb)
        {
            vkDestroyFramebuffer(mDevice, fb, nullptr);
        }
    }
    mFramebuffers.clear();

    if (mRenderPass)
    {
        vkDestroyRenderPass(mDevice, mRenderPass, nullptr);
        mRenderPass = VK_NULL_HANDLE;
    }

    DestroyDepthForSwapchain();

    for (auto v : mSwapchainImageViews)
    {
        if (v)
        {
            vkDestroyImageView(mDevice, v, nullptr);
        }
    }
    mSwapchainImageViews.clear();
    mSwapchainImages.clear();

    for (auto& s : mRenderFinishedByImage)
    {
        if (s != VK_NULL_HANDLE)
        {
            vkDestroySemaphore(mDevice, s, nullptr);
        }
    }
    mRenderFinishedByImage.clear();
    mImagesInFlight.clear();

    if (mSwapchain)
    {
        vkDestroySwapchainKHR(mDevice, mSwapchain, nullptr);
        mSwapchain = VK_NULL_HANDLE;
    }
}

//--------------------------------------------------------------
// One-time command helpers
//--------------------------------------------------------------
VkCommandBuffer VKRenderer::BeginOneTimeCommands()
{
    if (!mDevice || !mCommandPool)
    {
        return VK_NULL_HANDLE;
    }

    VkCommandBufferAllocateInfo ai{};
    ai.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;
    ai.commandPool = mCommandPool;
    ai.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
    ai.commandBufferCount = 1;

    VkCommandBuffer cmd = VK_NULL_HANDLE;
    if (vkAllocateCommandBuffers(mDevice, &ai, &cmd) != VK_SUCCESS)
    {
        return VK_NULL_HANDLE;
    }

    VkCommandBufferBeginInfo bi{};
    bi.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
    bi.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;

    vkBeginCommandBuffer(cmd, &bi);
    return cmd;
}

void VKRenderer::EndOneTimeCommands(VkCommandBuffer cmd)
{
    if (!cmd)
    {
        return;
    }

    vkEndCommandBuffer(cmd);

    VkFence fence = VK_NULL_HANDLE;
    VkFenceCreateInfo fci{};
    fci.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO;
    if (vkCreateFence(mDevice, &fci, nullptr, &fence) != VK_SUCCESS)
    {
        // フェンス生成失敗時は GPU 完了を vkQueueWaitIdle で保証してから解放
        std::cerr << "[VK] EndOneTimeCommands: vkCreateFence failed, falling back to vkQueueWaitIdle\n";
        VkSubmitInfo si{};
        si.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
        si.commandBufferCount = 1;
        si.pCommandBuffers = &cmd;
        vkQueueSubmit(mQueueGraphics, 1, &si, VK_NULL_HANDLE);
        vkQueueWaitIdle(mQueueGraphics);
        vkFreeCommandBuffers(mDevice, mCommandPool, 1, &cmd);
        return;
    }

    VkSubmitInfo si{};
    si.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
    si.commandBufferCount = 1;
    si.pCommandBuffers = &cmd;

    vkQueueSubmit(mQueueGraphics, 1, &si, fence);

    vkWaitForFences(mDevice, 1, &fence, VK_TRUE, UINT64_MAX);

    vkDestroyFence(mDevice, fence, nullptr);

    vkFreeCommandBuffers(mDevice, mCommandPool, 1, &cmd);
}

} // namespace toy
