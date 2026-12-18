#pragma once

#include "Graphics/Effect/PointCloudComponent.h"
#include <filesystem>

namespace toy {

// Explicit simulation steps, independent of visibility and the number of render passes.
class PointComputeComponent final : public Component
{
public:
    PointComputeComponent(Actor* owner, const std::filesystem::path& shader,
                          std::span<const CloudPoint> initial);
    std::weak_ptr<const PointStream> Output() const;
    void Dispatch(float deltaTime);
    void Reset(std::span<const CloudPoint> initial);

private:
    std::shared_ptr<class VKPointCompute> mState;
};

} // namespace toy
