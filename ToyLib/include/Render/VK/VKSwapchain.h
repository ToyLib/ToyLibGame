#pragma once
#include "Render/VK/VKDeviceContext.h"
#include <vector>

namespace toy
{
// Owns the swapchain views, depth resources and presentation semaphores.
// Color images belong to Vulkan. Image fences are borrowed from the submitting slots.
class VKSwapchain
{
public:
    explicit VKSwapchain(const VKDeviceContext& context) : mContext(context) {}
    VKSwapchain(const VKSwapchain&) = delete;
    VKSwapchain& operator=(const VKSwapchain&) = delete;

    bool Create(SDL_Window* window, bool vsync);
    void Destroy();

    VkSwapchainKHR Handle() const { return mSwapchain; }
    VkExtent2D Extent() const { return mSwapchainExtent; }
    VkFormat ColorFormat() const { return mSwapchainFormat.format; }
    VkFormat DepthFormat() const { return mDepthFormat; }
    VkImage DepthImage() const { return mDepthImage; }
    VkImageView DepthView() const { return mDepthImageView; }
    uint32_t ImageCount() const { return static_cast<uint32_t>(mSwapchainImages.size()); }
    VkImage Image(uint32_t index) const { return mSwapchainImages.at(index); }
    VkImageView View(uint32_t index) const { return mSwapchainImageViews.at(index); }
    VkSemaphore RenderFinished(uint32_t index) const { return mRenderFinishedByImage.at(index); }
    VkFence& ImageFence(uint32_t index) { return mImagesInFlight.at(index); }
    void ForgetFence(VkFence fence);

private:
    bool CreateSwapchainAndViews(SDL_Window* window, bool vsync);
    bool CreateDepthForSwapchain();
    void DestroyDepthForSwapchain();

    const VKDeviceContext& mContext;
    VkSwapchainKHR mSwapchain { VK_NULL_HANDLE };
    VkSurfaceFormatKHR mSwapchainFormat{};
    VkExtent2D mSwapchainExtent{};

    std::vector<VkImage> mSwapchainImages;
    std::vector<VkImageView> mSwapchainImageViews;

    VkFormat mDepthFormat       { VK_FORMAT_UNDEFINED };
    VkImage mDepthImage         { VK_NULL_HANDLE };
    VkDeviceMemory mDepthMemory { VK_NULL_HANDLE };
    VkImageView mDepthImageView { VK_NULL_HANDLE };

    std::vector<VkFence> mImagesInFlight;

    // renderFinishedはpresent(スワップチェーンimage単位)が待つセマフォなので、
    //   frame-in-flight単位ではなくswapchain image単位で持つ必要がある。
    //   frame単位のまま使うと、frame数とimage数が一致しない/acquire順が
    //   ラウンドロビンにならないケースで「まだ使用中のセマフォを再signal」する
    //   VUID-vkQueueSubmit-pSignalSemaphores-00067違反になり得る
    //   （Validation Layerで実際に検出：AMD device lostの原因候補）。
    std::vector<VkSemaphore> mRenderFinishedByImage;
};
} // namespace toy
