#include "Graphics/Effect/PointCloudComponent.h"
#include "Engine/Core/Actor.h"
#include "Engine/Core/Application.h"
#include "Render/IRenderer.h"
#include "Render/RenderQueue.h"
#include <algorithm>
#include <cstring>
#include <limits>
#include <type_traits>

namespace toy {

PointCloudComponent::PointCloudComponent(Actor* owner, std::size_t maxPoints)
    : VisualComponent(owner, 20, VisualLayer::Effect3D),
      mLimit(std::min<std::size_t>(maxPoints, std::numeric_limits<int>::max() / 2))
{
}

void PointCloudComponent::SetPoints(std::span<const CloudPoint> points)
{
    static_assert(std::is_trivially_copyable_v<CloudPoint>);
    const auto count = std::min(points.size(), mLimit);
    mVertices.resize(count * 8);
    if (count)
        std::memcpy(mVertices.data(), points.data(), count * sizeof(CloudPoint));
}

void PointCloudComponent::GatherRenderItems(RenderQueue& queue)
{
    if (!IsVisible() || mVertices.empty() || GetAlphaMultiplier() <= 0.f)
        return;
    auto* renderer = GetOwner()->GetApp()->GetRenderer();
    auto* geometry = renderer->UploadPointCloud(mVertices);
    if (!geometry)
        return;

    RenderItem item{};
    item.type = RenderItemType::PointCloud;
    item.dispatch = GetDispatch(item.type);
    item.layer = GetLayer();
    item.drawOrder = GetDrawOrder();
    item.geometry.ptr = geometry;
    item.instanceCount = static_cast<int>(Count());
    item.indexCount = 6;
    item.pipeline = renderer->GetPipelineHandle("PointCloud");
    item.blend = BlendMode::Additive;
    item.depthWrite = false;
    item.cull = CullMode::None;
    item.pointOpacity = GetAlphaMultiplier();
    queue.Push(item);
}

} // namespace toy
