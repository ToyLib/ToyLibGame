#include "VKPointCompute.h"
#include "Render/VK/VKUtil.h"
#include <cmath>
#include <cstring>
#include <stdexcept>

namespace toy {
namespace {
constexpr uint32_t GroupSize = 64;
struct Step
{
    float deltaTime;
    uint32_t count;
};
static_assert(sizeof(Step) == 8);
}

VKPointCompute::VKPointCompute(VKRenderer& renderer, const std::filesystem::path& shader)
    : mRenderer(renderer), mPipeline(std::make_unique<VKComputePipeline>())
{
    VKComputePipelineDesc desc;
    desc.csPath = shader.string();
    VKDescriptorSetLayoutDesc layout;
    for (uint32_t binding : {0u, 1u})
        layout.bindings.push_back({binding, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1, VK_SHADER_STAGE_COMPUTE_BIT});
    desc.setLayouts.push_back(layout);
    desc.pushConstants.push_back({VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(Step)});
    if (!mPipeline->Create(renderer.GetVKDevice(), desc))
        throw std::runtime_error("Cannot create point compute pipeline: " + desc.csPath);
}

VKPointCompute::~VKPointCompute()
{
    ReleaseBuffers(true);
}

void VKPointCompute::ReleaseBuffers(bool releasePipeline)
{
    mRenderer.ComputeQueue().Cancel(this);
    if (releasePipeline || mBuffers[0].buffer || mBuffers[1].buffer)
        mRenderer.RetireComputeResources(releasePipeline ? std::move(mPipeline) : nullptr,
                                         {mBuffers[0], mBuffers[1]}, {mSets[0], mSets[1]});
    mBuffers = {};
    mSets = {};
    mRead = mCount = 0;
}

void VKPointCompute::Reset(std::span<const CloudPoint> initial)
{
    const auto device = mRenderer.GetVKDevice();
    const auto gpu = mRenderer.GetVKPhysicalDevice();
    VkPhysicalDeviceProperties props{};
    vkGetPhysicalDeviceProperties(gpu, &props);
    if (initial.size_bytes() > props.limits.maxStorageBufferRange ||
        initial.size() > uint64_t(GroupSize) * props.limits.maxComputeWorkGroupCount[0])
        throw std::length_error("Point count exceeds Vulkan storage or dispatch limits");

    ReleaseBuffers(false);
    if (initial.empty())
        return;

    const auto bytes = initial.size_bytes();
    for (auto& slot : mBuffers)
    {
        if (!vkutil::CreateBuffer_HostVisible(gpu, device, bytes,
                VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_VERTEX_BUFFER_BIT,
                slot.buffer, slot.memory))
            throw std::runtime_error("Cannot allocate point buffers");
    }

    void* mapped{};
    if (vkMapMemory(device, mBuffers[0].memory, 0, bytes, 0, &mapped) != VK_SUCCESS)
        throw std::runtime_error("Cannot upload initial points");
    std::memcpy(mapped, initial.data(), bytes);
    vkUnmapMemory(device, mBuffers[0].memory);

    const auto layout = mPipeline->GetSetLayout(0);
    const VkDescriptorSetLayout layouts[] = {layout, layout};
    VkDescriptorSetAllocateInfo allocate{};
    allocate.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO;
    allocate.descriptorPool = mRenderer.GetDescriptorPool();
    allocate.descriptorSetCount = 2;
    allocate.pSetLayouts = layouts;
    if (vkAllocateDescriptorSets(device, &allocate, mSets.data()) != VK_SUCCESS)
        throw std::runtime_error("Cannot allocate point descriptor sets");

    // Descriptors remain immutable until all frames that refer to them finish.
    for (unsigned read : {0u, 1u})
    {
        for (uint32_t binding : {0u, 1u})
        {
            VkDescriptorBufferInfo info{mBuffers[read ^ binding].buffer, 0, bytes};
            VkWriteDescriptorSet write{};
            write.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
            write.dstSet = mSets[read];
            write.dstBinding = binding;
            write.descriptorCount = 1;
            write.descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;
            write.pBufferInfo = &info;
            vkUpdateDescriptorSets(device, 1, &write, 0, nullptr);
        }
    }
    mCount = static_cast<uint32_t>(initial.size());
}

void VKPointCompute::Dispatch(float deltaTime)
{
    if (!std::isfinite(deltaTime) || deltaTime < 0)
        throw std::invalid_argument("Expected a finite, nonnegative time step");
    if (!mCount || deltaTime == 0)
        return;

    mRenderer.ComputeQueue().Enqueue(this, [this, step = Step{deltaTime, mCount}](VkCommandBuffer cmd) {
        const auto next = mRead ^ 1u;
        const VKComputeOutput output{
            mBuffers[next].buffer,
            VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT | VK_PIPELINE_STAGE_VERTEX_INPUT_BIT,
            VK_ACCESS_SHADER_READ_BIT | VK_ACCESS_VERTEX_ATTRIBUTE_READ_BIT
        };
        RecordComputeDispatch(cmd, *mPipeline, mSets[mRead], std::as_bytes(std::span{&step, 1}),
                              {(step.count + GroupSize - 1) / GroupSize, 1, 1}, std::span{&output, 1});
        mRead = next;
    });
}

} // namespace toy
