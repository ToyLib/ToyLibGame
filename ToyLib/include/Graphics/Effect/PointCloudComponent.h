#pragma once

#include "Graphics/VisualComponent.h"
#include <cstddef>
#include <span>
#include <vector>

namespace toy {

// World position, diameter in logical screen pixels, linear RGB, opacity.
struct CloudPoint
{
    Vector3 position{};
    float size = 4.f;
    Vector3 color{1.f, 1.f, 1.f};
    float opacity = 1.f;
};
static_assert(sizeof(CloudPoint) == 32 && offsetof(CloudPoint, size) == 12 &&
              offsetof(CloudPoint, color) == 16 && offsetof(CloudPoint, opacity) == 28);

class PointCloudComponent final : public VisualComponent
{
public:
    PointCloudComponent(Actor* owner, std::size_t maxPoints);
    void SetPoints(std::span<const CloudPoint> points);
    std::size_t Count() const { return mVertices.size() / 8; }
    void GatherRenderItems(RenderQueue& queue) override;

private:
    std::size_t mLimit;
    std::vector<float> mVertices;
};

} // namespace toy
