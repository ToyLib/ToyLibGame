#pragma once

#include "Render/IRenderer.h"

namespace toy::render {

inline bool IsUI(const RenderItem& item)
{
    return item.pass == RenderPass::UI || item.layer == VisualLayer::UI;
}

// GL/Vulkan で同じ対象を同じ順番に描く。RT の設定と復元は各バックエンドが担当。
inline void ForEachCaptureItem(const FrameQueue& frame,
                               const SceneCaptureRequest& request, auto&& draw)
{
    const auto& buckets = frame.buckets;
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
    if (request.drawSky) frame.ForEachInBucket(buckets.sky, capture);
    if (!request.drawWorld) return;
    frame.ForEachInBucket(buckets.worldOpaque, capture);
    frame.ForEachInBucket(buckets.effectPre, capture);
    frame.ForEachInBucket(buckets.worldTransparent, capture);
    frame.ForEachInBucket(buckets.effectOverlay, capture);
}

} // namespace toy::render
