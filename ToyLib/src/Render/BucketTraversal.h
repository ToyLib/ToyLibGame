#pragma once

#include "Render/IRenderer.h"

namespace toy::render {

inline bool IsUI(const RenderItem& item)
{
    return item.pass == RenderPass::UI || item.layer == VisualLayer::UI;
}

// ソート済みの順序を保ち、キュー外のインデックスは読み飛ばす。
inline void ForEachInBucket(const RenderQueue& queue, const std::vector<uint32_t>& bucket, auto&& visit)
{
    const auto& items = queue.Items();
    for (auto index : bucket)
        if (index < items.size()) visit(items[index]);
}

// GL/Vulkan で同じ対象を同じ順番に描く。RT の設定と復元は各バックエンドが担当。
inline void ForEachCaptureItem(const RenderQueue& queue, const FrameBuckets& buckets,
                               const SceneCaptureRequest& request, auto&& draw)
{
    auto capture = [&](const RenderItem& item) {
        if (IsUI(item)) return;
        switch (item.type)
        {
        case RenderItemType::SkyDome:
        case RenderItemType::Mesh:
        case RenderItemType::SkinnedMesh:
        case RenderItemType::UnlitMesh:
        case RenderItemType::UnlitQuad:
        case RenderItemType::Particle:
            draw(item);
            break;
        default:
            // キャプチャを参照する Surface や画面用の描画は含めない。
            break;
        }
    };
    if (request.drawSky) ForEachInBucket(queue, buckets.sky, capture);
    if (!request.drawWorld) return;
    ForEachInBucket(queue, buckets.worldOpaque, capture);
    ForEachInBucket(queue, buckets.effectPre, capture);
    ForEachInBucket(queue, buckets.worldTransparent, capture);
    ForEachInBucket(queue, buckets.effectOverlay, capture);
}

} // namespace toy::render
