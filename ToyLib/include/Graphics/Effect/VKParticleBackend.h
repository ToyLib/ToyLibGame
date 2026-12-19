#pragma once

#include "Graphics/Effect/IParticleBackend.h"
#include "Render/VK/Pipeline/VKComputePipeline.h"

#include "Render/VK/VKShaderTypes.h"
#include <vulkan/vulkan.h>
#include <memory>
#include <string>

namespace toy
{

class VisualComponent;
class RenderQueue;

// Vulkan のコンピュートシェーダーで粒子の状態を更新し、描画用のバッファを管理する。
class VKParticleBackend : public IParticleBackend
{
public:
    explicit VKParticleBackend(class Actor* owner);
    ~VKParticleBackend() override;

    void Initialize(const ParticleDesc& desc) override;

    void Update(const ParticleFrameParams& frame) override;

    void GatherRenderItems(RenderQueue& outQueue,
                           const VisualComponent& host) override;
    
private:
    void QueueParticleUpdate(class VKRenderer& renderer, float deltaTime);
    using ParticleGPU = VKParticleGPU;

private:
    void InitIfNeeded();
    void ReleaseVK();

    void InitParticleBuffers(bool warmStart);
    void UpdateParticlesCPU(float deltaTime);
    
    VkBuffer CurrentSrcBuffer() const;
    VkBuffer CurrentDstBuffer() const;
    VkDeviceMemory CurrentSrcMemory() const;
    VkDeviceMemory CurrentDstMemory() const;

    bool CreateUpdatePipeline();

private:
    ParticleDesc mDesc {};
    ParticleFrameParams mFrame {};
    bool  mInitialized { false };
    bool  mPingPong    { false };

    
    bool mUseComputeUpdate { false };
    bool mNeedsComputeDispatch { false };
    float mPendingComputeDeltaTime { 0.0f };

    std::string mRenderPipelineName { "Particle" };

    VkBuffer       mParticleBufferA { VK_NULL_HANDLE };
    VkDeviceMemory mParticleMemoryA { VK_NULL_HANDLE };
    VkBuffer       mParticleBufferB { VK_NULL_HANDLE };
    VkDeviceMemory mParticleMemoryB { VK_NULL_HANDLE };

    std::unique_ptr<VKComputePipeline> mUpdatePipeline;
};

} // namespace toy
