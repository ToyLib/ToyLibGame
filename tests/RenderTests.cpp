#include "TestSupport.h"
#include "../ToyLib/src/Render/BucketTraversal.h"

namespace tests {

void RunRenderTests()
{
    using namespace toy;
    RenderStats stats;
    stats.RecordQueue(true, 3);
    stats.AddDrawCall(true);
    stats.RecordQueue(true, 5);
    stats.AddDrawCall(true);
    stats.RecordQueue(false, 7);
    stats.AddDrawCall(false);
    CHECK(stats.captureCount == 2);
    CHECK(stats.capture.queuedItemCount == 8 && stats.capture.drawCallCount == 2);
    CHECK(stats.main.queuedItemCount == 7 && stats.main.drawCallCount == 1);
    stats = {};
    CHECK(stats.captureCount == 0 && stats.capture.queuedItemCount == 0);
    CHECK(stats.main.drawCallCount == 0 && stats.capture.drawCallCount == 0);

    RenderQueue queue;
    FrameBuckets buckets;
    auto add = [&](RenderItemType type, int id, RenderPass pass = RenderPass::World,
                   VisualLayer layer = VisualLayer::Object3D) {
        RenderItem item;
        item.type = type;
        item.drawOrder = id;
        item.pass = pass;
        item.layer = layer;
        return queue.Push(item);
    };
    buckets.sky = {add(RenderItemType::SkyDome, 1)};
    buckets.worldOpaque = {add(RenderItemType::Mesh, 3), UINT32_MAX, add(RenderItemType::SkinnedMesh, 2)};
    buckets.effectPre = {add(RenderItemType::Particle, 4)};
    buckets.worldTransparent = {add(RenderItemType::UnlitMesh, 5)};
    buckets.effectOverlay = {add(RenderItemType::UnlitQuad, 6)};
    // 別の分類に混入しても UI やキャプチャ自身の描画は除外する。
    buckets.worldOpaque.push_back(add(RenderItemType::Mesh, 7, RenderPass::UI));
    buckets.worldOpaque.push_back(add(RenderItemType::Mesh, 8, RenderPass::World, VisualLayer::UI));
    for (auto type : {RenderItemType::Surface, RenderItemType::Overlay, RenderItemType::Sprite, RenderItemType::Debug})
        buckets.worldOpaque.push_back(add(type, 9));

    SceneCaptureRequest request;
    auto capture = [&] {
        std::vector<int> order;
        render::ForEachCaptureItem(queue, buckets, request,
            [&](const RenderItem& item) { order.push_back(item.drawOrder); });
        return order;
    };
    CHECK(capture() == std::vector<int>({1, 3, 2, 4, 5, 6}));
    request.drawSky = false;
    CHECK(capture() == std::vector<int>({3, 2, 4, 5, 6}));
    request.drawWorld = false;
    CHECK(capture().empty());
    request.drawSky = true;
    CHECK(capture() == std::vector<int>{1});
}

} // namespace tests
