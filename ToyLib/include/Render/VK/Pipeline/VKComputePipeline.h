#pragma once

#include "Render/VK/Pipeline/VKPipeline.h" // VKDescriptorSetLayoutDesc / VKPushConstantDesc を流用

#include <vulkan/vulkan.h>
#include <string>
#include <vector>

namespace toy
{

// コンピュートシェーダーの SPIR-V と、実行時に使うリソースのレイアウトを指定する。
struct VKComputePipelineDesc
{
    // compute shader path (spv)
    std::string csPath;
    uint32_t localSizeX{}; // 0 when the caller supplies group counts directly

    std::optional<uint32_t> pushDescriptorSet;
    // pipeline layout
    std::vector<VKDescriptorSetLayoutDesc> setLayouts {};
    std::vector<VKPushConstantDesc>        pushConstants {};
};


class VKComputePipeline
{
public:
    VKComputePipeline() = default;
    ~VKComputePipeline();

    VKComputePipeline(const VKComputePipeline&) = delete;
    VKComputePipeline& operator=(const VKComputePipeline&) = delete;

    bool Create(VkDevice device, const VKComputePipelineDesc& desc);
    bool CreateStorage(VkDevice device, const std::string& path, uint32_t bindings, uint32_t bytes, uint32_t localSizeX = 0);
    void Destroy();

    bool IsValid() const { return mPipeline != VK_NULL_HANDLE; }

    VkPipeline       GetPipeline()       const { return mPipeline; }
    VkPipelineLayout GetPipelineLayout() const { return mLayout;   }

    void Bind(VkCommandBuffer cmd) const;

private:
    VkDevice         mDevice   { VK_NULL_HANDLE };
    VkPipeline       mPipeline { VK_NULL_HANDLE };
    VkPipelineLayout mLayout   { VK_NULL_HANDLE };

    std::vector<VkDescriptorSetLayout> mSetLayouts {};
};

} // namespace toy
