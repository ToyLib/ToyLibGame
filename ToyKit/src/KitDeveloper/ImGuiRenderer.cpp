#include "ImGuiRenderer.h"
#include "Render/GL/GLRenderer.h"
#include "Render/VK/VKRenderer.h"
#include <imgui.h>
#include <imgui_impl_opengl3.h>
#include <imgui_impl_vulkan.h>
#include <algorithm>

namespace toy {

static ImGui_ImplVulkan_PipelineInfo OverlayPipeline(const VkFormat& color, VkFormat depth)
{
    ImGui_ImplVulkan_PipelineInfo pipeline{};
    auto& rendering = pipeline.PipelineRenderingCreateInfo;
    rendering.sType = VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO;
    rendering.colorAttachmentCount = 1;
    rendering.pColorAttachmentFormats = &color;
    rendering.depthAttachmentFormat = depth;
    return pipeline;
}

bool ImGuiRenderer::Initialize(IRenderer& renderer)
{
    if (dynamic_cast<GLRenderer*>(&renderer))
        return ImGui_ImplOpenGL3_Init("#version 410 core");

    mVulkan = dynamic_cast<VKRenderer*>(&renderer);
    if (!mVulkan) return false;
    const auto gpu = mVulkan->GetOverlayDevice();
    if (!gpu.device || !gpu.colorFormat || !gpu.imageCount) return false;

    ImGui_ImplVulkan_InitInfo info{};
    info.ApiVersion = VK_API_VERSION_1_3;
    info.Instance = gpu.instance;
    info.PhysicalDevice = gpu.physicalDevice;
    info.Device = gpu.device;
    info.QueueFamily = gpu.queueFamily;
    info.Queue = gpu.queue;
    info.DescriptorPoolSize = IMGUI_IMPL_VULKAN_MINIMUM_SAMPLED_IMAGE_POOL_SIZE;
    info.MinImageCount = 2;
    // バッファは実際の画像番号ではなく描画ごとに循環する。再構築後も
    // 同時実行フレーム数は固定なので、この個数を維持できる。
    info.ImageCount = std::max({info.MinImageCount, gpu.framesInFlight, gpu.imageCount});
    info.UseDynamicRendering = true;
    info.PipelineInfoMain = OverlayPipeline(gpu.colorFormat, gpu.depthFormat);
    mGeneration = gpu.generation;
    return ImGui_ImplVulkan_Init(&info);
}

void ImGuiRenderer::BeginFrame()
{
    if (mVulkan) ImGui_ImplVulkan_NewFrame();
    else ImGui_ImplOpenGL3_NewFrame();
}

void ImGuiRenderer::Submit()
{
    if (!mVulkan)
    {
        ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
        return;
    }

    const auto frame = mVulkan->GetOverlayFrame();
    if (!frame.commands) return;
    if (mGeneration != frame.generation)
    {
        // Renderer は再構築前に GPU の完了を待っている。コンテキストとフォントは維持する。
        auto pipeline = OverlayPipeline(frame.colorFormat, frame.depthFormat);
        ImGui_ImplVulkan_CreateMainPipeline(&pipeline);
        mGeneration = frame.generation;
    }
    ImGui_ImplVulkan_RenderDrawData(ImGui::GetDrawData(), frame.commands);
}

void ImGuiRenderer::Shutdown()
{
    if (mVulkan)
    {
        mVulkan->WaitIdle();
        ImGui_ImplVulkan_Shutdown();
    }
    else ImGui_ImplOpenGL3_Shutdown();
}

} // namespace toy
