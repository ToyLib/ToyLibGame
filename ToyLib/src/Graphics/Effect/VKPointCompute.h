#pragma once

#include "Graphics/Effect/PointCloudComponent.h"
#include "Render/VK/VKRenderer.h"
#include "Render/VK/Pipeline/VKComputePipeline.h"
#include "Graphics/Effect/VKSimulationBuffers.h"
#include <filesystem>

namespace toy {

// Internal storage for the fixed two-SSBO point shader contract.
class VKPointCompute final : public PointStream
{
public:
    VKPointCompute(VKRenderer& renderer, const std::filesystem::path& shader);
    ~VKPointCompute() override;
    VKPointCompute(const VKPointCompute&) = delete;
    VKPointCompute& operator=(const VKPointCompute&) = delete;

    void Reset(std::span<const CloudPoint> initial);
    void Dispatch(float deltaTime);
    uint32_t Count() const override { return mCount; }
    uint64_t InstanceBuffer() const override { return reinterpret_cast<uint64_t>(Current().buffer); }
    VKRenderer::ComputeBuffer Current() const { return {mBuffers.Current(), mBuffers.Memory()}; }

private:

    VKRenderer& mRenderer;
    std::unique_ptr<VKComputePipeline> mPipeline;
    VKSimulationBuffers mBuffers;
    uint32_t mCount{};
};
} // namespace toy
