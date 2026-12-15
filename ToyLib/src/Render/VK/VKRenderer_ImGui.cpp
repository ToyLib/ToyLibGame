#include "Render/VK/VKRenderer.h"
#include <imgui.h>
#include <imgui_impl_vulkan.h>
#include <algorithm>

namespace toy {

bool VKRenderer::InitImGui()
{
    if (!mDevice || !mRenderPass || mSwapchainImages.empty())
    {
        return false;
    }

    ImGui_ImplVulkan_InitInfo info{};
    info.ApiVersion = VK_API_VERSION_1_2;
    info.Instance = mInstance;
    info.PhysicalDevice = mPhysicalDevice;
    info.Device = mDevice;
    info.QueueFamily = mQueueFamilyGraphics;
    info.Queue = mQueueGraphics;
    // フォント用の記述子はゲームのプールと分離し、ImGui 側で解放する。
    info.DescriptorPoolSize = IMGUI_IMPL_VULKAN_MINIMUM_SAMPLED_IMAGE_POOL_SIZE;
    info.MinImageCount = 2;
    // バックエンドの頂点・インデックスバッファを同時実行フレーム数以上確保する。
    info.ImageCount = static_cast<uint32_t>(std::max(mFrames.size(), mSwapchainImages.size()));
    info.PipelineInfoMain.RenderPass = mRenderPass;
    mImGuiPipelineDirty = false;
    return ImGui_ImplVulkan_Init(&info);
}

void VKRenderer::BeginImGuiFrame()
{
    ImGui_ImplVulkan_NewFrame();
}

void VKRenderer::DrawImGui()
{
    // ImGui は画面への描画パスで合成する。シーン用の中間画像には含めない。
    if (!mIsInRenderPass || mRenderToSceneRTThisFrame || mDeviceLost)
    {
        return;
    }
    if (mImGuiPipelineDirty)
    {
        // RecreateSwapchain で GPU 完了待ち済み。フォントや編集状態は維持する。
        ImGui_ImplVulkan_PipelineInfo pipeline{};
        pipeline.RenderPass = mRenderPass;
        ImGui_ImplVulkan_CreateMainPipeline(&pipeline);
        mImGuiPipelineDirty = false;
    }
    ImGui_ImplVulkan_RenderDrawData(ImGui::GetDrawData(), GetCurrentCommandBuffer());
}

void VKRenderer::ShutdownImGui()
{
    // 最後のパネルを閉じた直後は、前のフレームがまだ GPU 上で動いている。
    WaitIdle();
    ImGui_ImplVulkan_Shutdown();
}

} // namespace toy
