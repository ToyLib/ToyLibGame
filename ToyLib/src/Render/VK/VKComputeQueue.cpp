#include "Render/VK/VKComputeQueue.h"
#include "Render/VK/Pipeline/VKComputePipeline.h"

namespace toy
{
namespace
{
void SynchronizeOutput(VkCommandBuffer cmd, const VKComputeOutput& output, bool before)
{
    // Finish earlier reads before overwriting, then publish the result to consumers.
    VkBufferMemoryBarrier barrier{};
    barrier.sType = VK_STRUCTURE_TYPE_BUFFER_MEMORY_BARRIER;
    barrier.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    barrier.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    barrier.buffer = output.buffer;
    barrier.size = VK_WHOLE_SIZE;
    barrier.srcAccessMask = VK_ACCESS_SHADER_WRITE_BIT;
    barrier.dstAccessMask = before ? VK_ACCESS_SHADER_WRITE_BIT : output.nextAccess;
    constexpr auto compute = VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT;
    vkCmdPipelineBarrier(cmd, before ? VK_PIPELINE_STAGE_ALL_COMMANDS_BIT : compute,
                         before ? compute : output.nextStages,
                         0, 0, nullptr, 1, &barrier, 0, nullptr);
}
} // namespace

void RecordComputeDispatch(VkCommandBuffer cmd, const VKComputePipeline& pipeline,
                           VkDescriptorSet set, std::span<const std::byte> constants,
                           VkExtent3D groups, std::span<const VKComputeOutput> outputs)
{
    for (const auto& output : outputs)
        SynchronizeOutput(cmd, output, true);

    pipeline.Bind(cmd);
    const auto layout = pipeline.GetPipelineLayout();
    vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, layout, 0, 1, &set, 0, nullptr);
    if (!constants.empty())
        vkCmdPushConstants(cmd, layout, VK_SHADER_STAGE_COMPUTE_BIT, 0,
                           static_cast<uint32_t>(constants.size()), constants.data());
    vkCmdDispatch(cmd, groups.width, groups.height, groups.depth);

    for (const auto& output : outputs)
        SynchronizeOutput(cmd, output, false);
}
} // namespace toy
