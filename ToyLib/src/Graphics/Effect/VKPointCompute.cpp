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
    if (!mPipeline->CreateStorage(renderer.GetVKDevice(), shader.string(), 2, sizeof(Step), GroupSize))
        throw std::runtime_error("Cannot create point compute pipeline: " + shader.string());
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
                                         {mBuffers[0], mBuffers[1]});
    mBuffers = {};
    mQueuedRead = mRead = mCount = 0;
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

    mCount = static_cast<uint32_t>(initial.size());
}

void VKPointCompute::Dispatch(float deltaTime)
{
    if (!std::isfinite(deltaTime) || deltaTime < 0)
        throw std::invalid_argument("Expected a finite, nonnegative time step");
    if (!mCount || deltaTime == 0)
        return;

    const auto next = mQueuedRead ^ 1u;
    const auto src = mBuffers[mQueuedRead].buffer;
    const auto dst = mBuffers[next].buffer;
    mRenderer.ComputeQueue().Enqueue(this, [this, src, dst, next, step = Step{deltaTime, mCount}](VkCommandBuffer cmd) {
        const VkDescriptorBufferInfo bindings[] = {{src, 0, VK_WHOLE_SIZE}, {dst, 0, VK_WHOLE_SIZE}};
        const VKComputeOutput output{
            dst,
            VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT | VK_PIPELINE_STAGE_VERTEX_INPUT_BIT,
            VK_ACCESS_SHADER_READ_BIT | VK_ACCESS_VERTEX_ATTRIBUTE_READ_BIT
        };
        RecordComputeDispatch(cmd, *mPipeline, bindings, std::as_bytes(std::span{&step, 1}),
                              {(step.count + GroupSize - 1) / GroupSize, 1, 1}, std::span{&output, 1});
        mRead = next;
    });
    mQueuedRead = next;
}

} // namespace toy
