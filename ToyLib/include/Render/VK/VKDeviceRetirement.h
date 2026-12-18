#pragma once

#include "Render/VK/VKRetirementQueue.h"
#include <vulkan/vulkan.h>

namespace toy
{
struct VKRetiredImage
{
    VkSampler sampler{};
    VkImageView view{};
    VkImage image{};
    VkDeviceMemory memory{};

    void Destroy(VkDevice device) const
    {
        if (sampler) vkDestroySampler(device, sampler, nullptr);
        if (view) vkDestroyImageView(device, view, nullptr);
        if (image) vkDestroyImage(device, image, nullptr);
        if (memory) vkFreeMemory(device, memory, nullptr);
    }
};

// VKRenderer owns this object. Resource wrappers hold a weak reference, never a renderer pointer.
class VKDeviceRetirement
{
public:
    explicit VKDeviceRetirement(VkDevice device) : mDevice(device) {}

    void RetireImage(VkSampler sampler, VkImageView view, VkImage image, VkDeviceMemory memory)
    {
        if (sampler || view || image || memory)
            mQueue.Retire(VKRetiredImage{sampler, view, image, memory});
    }

    void BeginRecording() { mQueue.BeginRecording(); }
    void DiscardRecording() { mQueue.DiscardRecording(); }
    uint64_t Submitted() { return mQueue.Submitted(); }
    void Completed(uint64_t serial)
    {
        mQueue.Completed(serial);
        Collect();
    }
    void DeviceIdle()
    {
        mQueue.DeviceIdle();
        Collect();
    }
    void Shutdown()
    {
        mQueue.DrainForShutdown([this](auto resource) { resource.Destroy(mDevice); });
        assert(mQueue.Pending() == 0 && mQueue.Registered() == mQueue.Released());
    }
    const auto& Stats() const { return mQueue; }

private:
    void Collect()
    {
        mQueue.Collect([this](auto resource) { resource.Destroy(mDevice); });
    }
    VkDevice mDevice;
    VKRetirementQueue<VKRetiredImage> mQueue;
};
} // namespace toy
