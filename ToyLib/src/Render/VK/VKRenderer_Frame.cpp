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
        toy::LogError("[VKRenderer] vkWaitForFences failed/timeout: %d -- treating device as lost, halting VK rendering.",
                      static_cast<int>(wr));
        mDeviceLost = true;
        return false;
    }

    mRetirement->Completed(frame.submission);

    // フェンスを別の画像に再利用する前に、完了した送信との対応を解除する。
    for (auto& owner : mImagesInFlight)
    {
        if (owner == frame.inFlight)
            owner = VK_NULL_HANDLE;
    }

    // The normal frame fence covers these copies, including the last frame before pause.
    for (size_t i=0; i<frame.usedCounters; ++i)
    {
        const auto& counter = frame.counters[i];
        if (auto result = counter.result.lock())
        {
            void* data{};
            if (vkMapMemory(mDevice, counter.memory, 0, sizeof(uint32_t), 0, &data)==VK_SUCCESS)
            {
                *result = *static_cast<const uint32_t*>(data);
                vkUnmapMemory(mDevice, counter.memory);
            }
        }
    }
    frame.usedCounters = 0;
    frame.geometry.clear();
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
        toy::LogError("[VKRenderer] vkAcquireNextImageKHR failed: %d", static_cast<int>(ar));
        return false;
    }

    //---------------------------------------------------------
    // image in flight check
    //---------------------------------------------------------
    if (mImageIndex >= mImagesInFlight.size())
    {
        toy::LogError("[VKRenderer] Acquired image index out of range: %u", mImageIndex);
        mDeviceLost = true;
        return false;
    }
    auto& imageFence = mImagesInFlight[mImageIndex];
    if (imageFence != VK_NULL_HANDLE)
    {
        VkResult iwr = vkWaitForFences(mDevice, 1, &imageFence, VK_TRUE, kFenceTimeoutNs);

        if (iwr != VK_SUCCESS)
        {
            toy::LogError("[VKRenderer] image fence wait failed/timeout: %d -- treating device as lost, halting VK rendering.",
                          static_cast<int>(iwr));
            mDeviceLost = true;
            return false;
        }
        imageFence = VK_NULL_HANDLE;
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
        toy::LogError("[VKRenderer] vkResetCommandBuffer failed");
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
        toy::LogError("[VKRenderer] vkBeginCommandBuffer failed");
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
    BeginGeometryFrame(mFrameIndex);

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
    // Compute updates before rendering
    //---------------------------------------------------------
    mRetirement->BeginRecording();
    mComputeQueue.RecordAll(frame.cmd);

    //---------------------------------------------------------
    // compute -> graphics barrier
    //---------------------------------------------------------
    toy::vkutil::CmdMemoryBarrier(frame.cmd,
        VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT, VK_ACCESS_2_SHADER_WRITE_BIT,
        VK_PIPELINE_STAGE_2_VERTEX_ATTRIBUTE_INPUT_BIT | VK_PIPELINE_STAGE_2_VERTEX_SHADER_BIT |
            VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT,
        VK_ACCESS_2_SHADER_READ_BIT | VK_ACCESS_2_VERTEX_ATTRIBUTE_READ_BIT);

    return true;
}

void VKRenderer::EndFrame()
{
    if (mDevice == VK_NULL_HANDLE || mSwapchain == VK_NULL_HANDLE || mFrames.empty())
    {
        if (mRetirement) mRetirement->DiscardRecording();
        return;
    }

    FrameSync& frame = mFrames[mFrameIndex];

    if (mImageIndex >= mRenderFinishedByImage.size())
    {
        toy::LogError("[VKRenderer] EndFrame: mImageIndex out of range for mRenderFinishedByImage");
        mRetirement->DiscardRecording();
        return;
    }
    VkSemaphore renderFinished = mRenderFinishedByImage[mImageIndex];

    //---------------------------------------------------------
    // ensure render pass closed
    //---------------------------------------------------------
    EndColorRenderingIfNeeded();

    //---------------------------------------------------------
    // end command buffer
    //---------------------------------------------------------
    VkResult er = vkEndCommandBuffer(frame.cmd);
    if (er != VK_SUCCESS)
    {
        toy::LogError("[VKRenderer] vkEndCommandBuffer failed");
        mRetirement->DiscardRecording();
        return;
    }

    //---------------------------------------------------------
    // submit
    //  signal側は「swapchain image単位」のセマフォを使う（frame単位だと
    //    presentがまだそのセマフォを使用中の状態で次のsubmitがsignalし直して
    //    しまう可能性があるため。frame数とimage数が異なる/acquireの順序が
    //    ラウンドロビンでない場合に発生し得る）。
    //---------------------------------------------------------

    //---------------------------------------------------------
    // reset fence (直前にリセット: submit 直前が推奨パターン)
    //---------------------------------------------------------
    VkResult rr = vkResetFences(mDevice, 1, &frame.inFlight);
    if (rr != VK_SUCCESS)
    {
        toy::LogError("[VKRenderer] vkResetFences failed: %d", static_cast<int>(rr));
        mDeviceLost = true;
        mRetirement->DiscardRecording();
        return;
    }

    VkResult sr = vkutil::SubmitCommands(mQueueGraphics, frame.cmd, frame.inFlight, frame.imageAvailable, renderFinished);

    if (sr != VK_SUCCESS)
    {
        // ここでfenceは既にreset済み(unsignaled)だが、submit失敗により
        //   GPUからsignalされることは無くなった。以前はここでmDeviceLostを
        //   立てていなかったため、次フレームのBeginFrame()がこのfenceを
        //   UINT64_MAXで待ち続け、エラーも出さずにアプリごとフリーズしていた。
        toy::LogError("[VKRenderer] vkQueueSubmit2 failed: %d -- treating device as lost, halting VK rendering.",
                      static_cast<int>(sr));
        mDeviceLost = true;
        mRetirement->DiscardRecording();
        return;
    }

    //---------------------------------------------------------
    // 送信に成功した画像だけを追跡する。提示完了の同期は画像ごとのセマフォが担う。
    frame.submission = mRetirement->Submitted();
    mImagesInFlight[mImageIndex] = frame.inFlight;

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

    // Present 中にも待ちが発生し得るため、BeginFrame 側と合算して描画時間から除く。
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
        toy::LogError("[VKRenderer] vkQueuePresentKHR failed");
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
        toy::LogError("[VKRenderer] vkCreateCommandPool failed: %d", static_cast<int>(vr));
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
        toy::LogError("[VKRenderer] vkAllocateCommandBuffers failed: %d", static_cast<int>(vr));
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
            toy::LogError("[VKRenderer] Create sync objects failed.");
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

    if (vkDeviceWaitIdle(mDevice) != VK_SUCCESS)
    {
        mDeviceLost = true;
        return false;
    }
    mRetirement->DeviceIdle();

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

    // pipeline は format/extent に依存
    if (!BuildDefaultPipelines())
    {
        return false;
    }

    // shadow resources は extent に依存
    DestroyShadowResources();
    if (!CreateShadowResources())
    {
        return false;
    }

    if (!BuildShadowPipelinesOnly())
    {
        return false;
    }

    ++mSwapchainGeneration;
    return true;
}

VKRenderer::OverlayDevice VKRenderer::GetOverlayDevice() const
{
    return {mInstance, mPhysicalDevice, mDevice, mQueueFamilyGraphics, mQueueGraphics,
            static_cast<uint32_t>(mSwapchainImages.size()), static_cast<uint32_t>(mFrames.size()),
            mSwapchainFormat.format, mDepthFormat, mSwapchainGeneration};
}

VKRenderer::OverlayFrame VKRenderer::GetOverlayFrame() const
{
    if (!mActiveColorImage || mRenderToSceneRTThisFrame || mIsDrawingCapture || mDeviceLost) return {};
    return {GetCurrentCommandBuffer(), mSwapchainFormat.format, mDepthFormat, mSwapchainGeneration};
}

void VKRenderer::CleanupSwapchain()
{
    if (mDevice == VK_NULL_HANDLE)
    {
        return;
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

    if (vkBeginCommandBuffer(cmd, &bi) != VK_SUCCESS)
    {
        vkFreeCommandBuffers(mDevice, mCommandPool, 1, &cmd);
        return VK_NULL_HANDLE;
    }
    return cmd;
}

void VKRenderer::SampleCounter(VkCommandBuffer cmd, VkBuffer source, VkDeviceSize offset,
                               std::weak_ptr<uint32_t> result)
{
    if (result.expired()) return;
    auto& frame = mFrames.at(mFrameIndex);
    if (frame.usedCounters == frame.counters.size())
    {
        FrameSync::Counter slot{};
        if (!vkutil::CreateBuffer_HostVisible(mPhysicalDevice, mDevice, sizeof(uint32_t),
                VK_BUFFER_USAGE_TRANSFER_DST_BIT, slot.buffer, slot.memory))
            throw std::runtime_error("Cannot allocate compute counter");
        frame.counters.push_back(slot);
    }
    auto& slot = frame.counters[frame.usedCounters++];
    slot.result = result;
    toy::vkutil::CmdMemoryBarrier(cmd,
        VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT, VK_ACCESS_2_SHADER_WRITE_BIT,
        VK_PIPELINE_STAGE_2_TRANSFER_BIT, VK_ACCESS_2_TRANSFER_READ_BIT);
    VkBufferCopy copy{offset, 0, sizeof(uint32_t)};
    vkCmdCopyBuffer(cmd, source, slot.buffer, 1, &copy);
    toy::vkutil::CmdMemoryBarrier(cmd,
        VK_PIPELINE_STAGE_2_TRANSFER_BIT, VK_ACCESS_2_TRANSFER_WRITE_BIT,
        VK_PIPELINE_STAGE_2_HOST_BIT, VK_ACCESS_2_HOST_READ_BIT);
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
    if (!cmd) return false;
    VkResult result = vkEndCommandBuffer(cmd);
    VkFence fence = VK_NULL_HANDLE;
    if (result == VK_SUCCESS)
    {
        VkFenceCreateInfo info{};
        info.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO;
        if (vkCreateFence(mDevice, &info, nullptr, &fence) != VK_SUCCESS)
            fence = VK_NULL_HANDLE;

        result = vkutil::SubmitCommands(mQueueGraphics, cmd, fence);
        if (result == VK_SUCCESS)
        {
            // Synchronous submissions do not consume a frame serial.
            if (fence) result = vkWaitForFences(mDevice, 1, &fence, VK_TRUE, UINT64_MAX);
            if (!fence || (result != VK_SUCCESS && result != VK_ERROR_DEVICE_LOST))
                result = vkQueueWaitIdle(mQueueGraphics);
        }
    }
    if (result != VK_SUCCESS)
    {
        toy::LogError("[VKRenderer] One-time command failed: %d", static_cast<int>(result));
        mDeviceLost = true;
    }
    if (fence) vkDestroyFence(mDevice, fence, nullptr);
    vkFreeCommandBuffers(mDevice, mCommandPool, 1, &cmd);
    return result == VK_SUCCESS;
}

} // namespace toy
