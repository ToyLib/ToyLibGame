#pragma once

#include "Render/VK/Pipeline/VKPipeline.h"

namespace toy::vkutil
{
// The caller owns the handles and calls DestroyPipelineLayout even on partial failure.
bool CreatePipelineLayout(VkDevice device, const std::vector<VKDescriptorSetLayoutDesc>& sets,
                          std::optional<uint32_t> pushSet, const std::vector<VKPushConstantDesc>& constants,
                          VkPipelineLayout& layout, std::vector<VkDescriptorSetLayout>& handles);

void DestroyPipelineLayout(VkDevice device, VkPipelineLayout& layout,
                           std::vector<VkDescriptorSetLayout>& handles);
}
